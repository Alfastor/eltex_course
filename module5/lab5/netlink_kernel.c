#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/module.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/netlink.h>
#include <linux/skbuff.h>
#include <linux/string.h>
#include <net/net_namespace.h>
#include <net/netlink.h>

#define NETLINK_USER 31
#define MAX_PAYLOAD 1024
#define REPLY_PREFIX "Kernel received: "

static struct sock *nl_sock;

static void netlink_recv_msg(struct sk_buff *skb)
{
    struct nlmsghdr *nlh;
    struct sk_buff *skb_out;
    const char *request;
    char *reply;
    size_t request_len;
    size_t reply_len;
    size_t prefix_len = sizeof(REPLY_PREFIX) - 1;
    u32 portid;
    u32 sequence;
    int ret;

    if (!skb) {
        pr_warn("received an empty socket buffer\n");
        return;
    }

    nlh = nlmsg_hdr(skb);

    if (!nlmsg_ok(nlh, skb->len)) {
        pr_warn("received an invalid Netlink message\n");
        return;
    }

    if (nlh->nlmsg_type != NLMSG_MIN_TYPE) {
        pr_warn("received an unsupported message type: %u\n", nlh->nlmsg_type);
        return;
    }

    request_len = nlmsg_len(nlh);
    
    if (request_len == 0 || request_len > MAX_PAYLOAD) {
        pr_warn("received an invalid payload size: %zu\n", request_len);
        return;
    }

    request = nlmsg_data(nlh);

    if (request[request_len - 1] == '\0')
        request_len--;

    if (request_len == 0 || memchr(request, '\0', request_len)) {
        pr_warn("received an empty or invalid text payload\n");
        return;
    }


    pr_info("received from userspace: %.*s\n", (int)request_len, request);
    portid = NETLINK_CB(skb).portid;

    if (portid == 0) {
        pr_warn("received a message without a userspace port ID\n");
        return;
    }

    sequence = nlh->nlmsg_seq;
    reply_len = prefix_len + request_len + 1;
    skb_out = nlmsg_new(reply_len, GFP_KERNEL);

    if (!skb_out) {
        pr_err("failed to allocate a reply message\n");
        return;
    }

    nlh = nlmsg_put(skb_out, 0, sequence, NLMSG_MIN_TYPE, reply_len, 0);

    if (!nlh) {
        nlmsg_free(skb_out);
        pr_err("failed to prepare a reply message\n");
        return;
    }

    reply = nlmsg_data(nlh);
    memcpy(reply, REPLY_PREFIX, prefix_len);
    memcpy(reply + prefix_len, request, request_len);
    reply[reply_len - 1] = '\0';

    ret = nlmsg_unicast(nl_sock, skb_out, portid);

    if (ret < 0)
        pr_warn("failed to send a reply to port %u: %d\n", portid, ret);
    else
        pr_info("sent a reply to port %u\n", portid);
}

static struct netlink_kernel_cfg nl_cfg = {
    .input = netlink_recv_msg,
};

static int __init netlink_init(void)
{
    nl_sock = netlink_kernel_create(&init_net, NETLINK_USER, &nl_cfg);

    if (!nl_sock) {
        pr_err("failed to create the Netlink kernel socket\n");
        return -ENOMEM;
    }

    pr_info("Netlink module loaded; protocol %d\n", NETLINK_USER);
    return 0;
}

static void __exit netlink_exit(void)
{
    if (nl_sock) {
        netlink_kernel_release(nl_sock);
        nl_sock = NULL;
    }

    pr_info("Netlink module unloaded\n");
}

module_init(netlink_init);
module_exit(netlink_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Alfastor");
MODULE_DESCRIPTION("Netlink communication between kernel space and userspace");
