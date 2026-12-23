#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <linux/netlink.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define NETLINK_USER 31
#define MAX_PAYLOAD 1024
#define MAX_REPLY (MAX_PAYLOAD + 64)

#define ERR_USAGE 2
#define ERR_MESSAGE_SIZE 3
#define ERR_INPUT 4
#define ERR_INPUT_TOO_LONG 5
#define ERR_EMPTY_MESSAGE 6
#define ERR_SOCKET 10
#define ERR_BIND 11
#define ERR_GETSOCKNAME 12
#define ERR_SEND 13
#define ERR_INCOMPLETE_SEND 14
#define ERR_RECEIVE 15
#define ERR_TRUNCATED 16
#define ERR_UNEXPECTED_PEER 17
#define ERR_INVALID_HEADER 18
#define ERR_UNSUPPORTED_TYPE 19
#define ERR_INVALID_PAYLOAD 20

int main(int argc, char** argv)
{
    int sock_fd;
    int result = EXIT_FAILURE;
    struct sockaddr_nl local_addr;
    struct sockaddr_nl kernel_addr;
    struct sockaddr_nl peer_addr;
    socklen_t local_addr_len;
    char payload[MAX_PAYLOAD];
    char send_buffer[NLMSG_SPACE(MAX_PAYLOAD)];
    char recv_buffer[NLMSG_SPACE(MAX_REPLY)];
    struct nlmsghdr* nlh;
    struct iovec iov;
    struct msghdr msg;
    size_t payload_len;
    ssize_t sent;
    ssize_t received;
    size_t reply_len;
    int remaining;
    char* reply;

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [message]\n", argv[0]);
        return ERR_USAGE;
    }

    if (argc == 2) {
        payload_len = strlen(argv[1]);

        if (payload_len == 0 || payload_len + 1 > sizeof(payload)) {
            fprintf(stderr, "Message must contain between 1 and %d bytes\n", MAX_PAYLOAD - 1);
            return ERR_MESSAGE_SIZE;
        }

        memcpy(payload, argv[1], payload_len + 1);
    } else {
        printf("Enter message: ");
        fflush(stdout);

        if (!fgets(payload, sizeof(payload), stdin)) {
            fprintf(stderr, "Failed to read the message\n");
            return ERR_INPUT;
        }

        if (!strchr(payload, '\n') && !feof(stdin)) {
            fprintf(stderr, "Message is too long\n");
            return ERR_INPUT_TOO_LONG;
        }

        payload[strcspn(payload, "\n")] = '\0';
        payload_len = strlen(payload);

        if (payload_len == 0) {
            fprintf(stderr, "Message must not be empty\n");
            return ERR_EMPTY_MESSAGE;
        }

        payload_len++;
    }

    sock_fd = socket(AF_NETLINK, SOCK_RAW, NETLINK_USER);

    if (sock_fd < 0) {
        perror("socket");
        return ERR_SOCKET;
    }

    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.nl_family = AF_NETLINK;
    local_addr.nl_pid = 0;

    if (bind(sock_fd, (struct sockaddr*)&local_addr, sizeof(local_addr)) < 0) {
        perror("bind");
        close(sock_fd);
        return ERR_BIND;
    }

    local_addr_len = sizeof(local_addr);

    if (getsockname(sock_fd, (struct sockaddr*)&local_addr, &local_addr_len) < 0) {
        perror("getsockname");
        close(sock_fd);
        return ERR_GETSOCKNAME;
    }

    memset(&kernel_addr, 0, sizeof(kernel_addr));
    kernel_addr.nl_family = AF_NETLINK;
    kernel_addr.nl_pid = 0;
    kernel_addr.nl_groups = 0;

    memset(send_buffer, 0, sizeof(send_buffer));
    nlh = (struct nlmsghdr*)send_buffer;
    nlh->nlmsg_len = NLMSG_LENGTH(payload_len);
    nlh->nlmsg_type = NLMSG_MIN_TYPE;
    nlh->nlmsg_flags = 0;
    nlh->nlmsg_seq = 1;
    nlh->nlmsg_pid = local_addr.nl_pid;
    memcpy(NLMSG_DATA(nlh), payload, payload_len);

    iov.iov_base = nlh;
    iov.iov_len = nlh->nlmsg_len;

    memset(&msg, 0, sizeof(msg));
    msg.msg_name = &kernel_addr;
    msg.msg_namelen = sizeof(kernel_addr);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    sent = sendmsg(sock_fd, &msg, 0);

    if (sent < 0) {
        perror("sendmsg");
        close(sock_fd);
        return ERR_SEND;
    }

    if ((size_t)sent != nlh->nlmsg_len) {
        fprintf(stderr, "Incomplete Netlink message sent\n");
        close(sock_fd);
        return ERR_INCOMPLETE_SEND;
    }

    printf("Sent to kernel: %s\n", payload);

    memset(recv_buffer, 0, sizeof(recv_buffer));
    memset(&peer_addr, 0, sizeof(peer_addr));
    iov.iov_base = recv_buffer;
    iov.iov_len = sizeof(recv_buffer);

    memset(&msg, 0, sizeof(msg));
    msg.msg_name = &peer_addr;
    msg.msg_namelen = sizeof(peer_addr);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    received = recvmsg(sock_fd, &msg, 0);

    if (received < 0) {
        perror("recvmsg");
        close(sock_fd);
        return ERR_RECEIVE;
    }

    if (msg.msg_flags & MSG_TRUNC) {
        fprintf(stderr, "Received Netlink message was truncated\n");
        close(sock_fd);
        return ERR_TRUNCATED;
    }

    if (peer_addr.nl_pid != 0) {
        fprintf(stderr, "Reply received from an unexpected Netlink port\n");
        close(sock_fd);
        return ERR_UNEXPECTED_PEER;
    }

    remaining = (int)received;
    nlh = (struct nlmsghdr*)recv_buffer;

    if (!NLMSG_OK(nlh, remaining)) {
        fprintf(stderr, "Received an invalid Netlink message\n");
        close(sock_fd);
        return ERR_INVALID_HEADER;
    }

    if (nlh->nlmsg_type != NLMSG_MIN_TYPE) {
        fprintf(stderr, "Received an unsupported Netlink message type\n");
        close(sock_fd);
        return ERR_UNSUPPORTED_TYPE;
    }

    reply_len = NLMSG_PAYLOAD(nlh, 0);
    reply = NLMSG_DATA(nlh);

    if (reply_len == 0 || reply[reply_len - 1] != '\0') {
        fprintf(stderr, "Received an invalid reply payload\n");
        close(sock_fd);
        return ERR_INVALID_PAYLOAD;
    }

    printf("Received from kernel: %s\n", reply);
    result = EXIT_SUCCESS;

    close(sock_fd);
    return result;
}