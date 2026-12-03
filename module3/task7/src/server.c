#define _POSIX_C_SOURCE 200809L

#include "byte_queue.h"
#include "chat_rules.h"
#include "file_transfer.h"
#include "heartbeat.h"
#include "protocol.h"

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define SERVER_MAX_CLIENTS 64
#define SERVER_BACKLOG 64
#define SERVER_RX_CAPACITY (CHAT_FRAME_MAX_SIZE * 2U)
#define SERVER_TX_LIMIT (4U * 1024U * 1024U)
#define SERVER_POLL_TIMEOUT_MS 500

static volatile sig_atomic_t server_stop = 0;

typedef struct {
    int fd;
    int joined;
    uint64_t client_id;
    uint64_t last_activity_ms;
    char name[CHAT_NAME_MAX + 1U];
    uint8_t rx[SERVER_RX_CAPACITY];
    size_t rx_length;
    ByteQueue tx;
    int file_active;
    uint64_t file_remaining;
} ServerClient;


static uint64_t monotonic_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0U;
    }
    return (uint64_t)now.tv_sec * 1000U + (uint64_t)now.tv_nsec / 1000000U;
}

static void handle_signal(int signal_number)
{
    (void)signal_number;
    server_stop = 1;
}

static int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        return -1;
    }
    return 0;
}

static int queue_frame(ByteQueue *queue, const ChatFrame *frame)
{
    uint8_t encoded[CHAT_FRAME_MAX_SIZE];
    size_t written = 0;

    if (protocol_encode(frame, encoded, sizeof(encoded), &written) != 0) {
        return -1;
    }
    return byte_queue_append(queue, encoded, written, SERVER_TX_LIMIT);
}

static int flush_queue(int fd, ByteQueue *queue)
{
    while (byte_queue_length(queue) > 0U) {
        ssize_t sent = send(fd, byte_queue_data(queue), byte_queue_length(queue), MSG_NOSIGNAL);
        if (sent > 0) {
            byte_queue_consume(queue, (size_t)sent);
            continue;
        }
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return 0;
        }
        return -1;
    }
    return 0;
}

static int broadcast_frame(ServerClient clients[], const ChatFrame *frame,
                           uint64_t sender_id, int include_sender)
{
    size_t i;
    int result = 0;

    for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
        if (clients[i].fd < 0 || !clients[i].joined) {
            continue;
        }
        if (!include_sender && !chat_rules_should_forward(frame->type, sender_id,
                                                           clients[i].client_id)) {
            continue;
        }
        if (queue_frame(&clients[i].tx, frame) != 0) {
            fprintf(stderr, "Не удалось добавить кадр в очередь отправки клиента %s; соединение будет закрыто.\n",
                    clients[i].name);
            shutdown(clients[i].fd, SHUT_RDWR);
            result = -1;
        }
    }
    return result;
}

static void broadcast_system(ServerClient clients[], uint64_t related_id,
                             const char *message, uint64_t exclude_id)
{
    ChatFrame frame;
    size_t length = strlen(message);

    if (length == 0U || length > CHAT_MESSAGE_MAX) {
        return;
    }
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_SYSTEM;
    frame.client_id = related_id;
    frame.payload_length = (uint32_t)length;
    memcpy(frame.payload, message, length);
    (void)broadcast_frame(clients, &frame, exclude_id, 0);
}

static void remove_client(ServerClient clients[], size_t index, int announce)
{
    ServerClient *client = &clients[index];
    char message[CHAT_NAME_MAX + CHAT_FILE_NAME_MAX + 48U];
    uint64_t client_id = client->client_id;

    if (client->fd < 0) {
        return;
    }
    if (announce && client->joined) {
        (void)snprintf(message, sizeof(message), "%s покинул чат.", client->name);
        client->joined = 0;
        broadcast_system(clients, client_id, message, client_id);
        printf("[Сервер] %s отключился.\n", client->name);
    }

    close(client->fd);
    byte_queue_clear(&client->tx);
    memset(client, 0, sizeof(*client));
    client->fd = -1;
}

static int handle_client_frame(ServerClient clients[], size_t index, ChatFrame *frame)
{
    ServerClient *client = &clients[index];
    char message[CHAT_NAME_MAX + CHAT_FILE_NAME_MAX + 48U];
    ChatFrame outgoing;

    if (!chat_rules_client_frame_allowed(frame, client->joined,
                                         client->client_id, client->file_active,
                                         client->file_remaining)) {
        return -1;
    }

    if (!client->joined) {
        size_t i;
        for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
            if (clients[i].fd >= 0 && clients[i].joined &&
                strcmp(clients[i].name, frame->name) == 0) {
                (void)snprintf(message, sizeof(message), "Имя '%s' уже используется.", frame->name);
                memset(&outgoing, 0, sizeof(outgoing));
                outgoing.type = FRAME_SYSTEM;
                outgoing.payload_length = (uint32_t)strlen(message);
                memcpy(outgoing.payload, message, outgoing.payload_length);
                (void)queue_frame(&client->tx, &outgoing);
                return -1;
            }
        }
        client->joined = 1;
        client->client_id = frame->client_id;
        memcpy(client->name, frame->name, strlen(frame->name) + 1U);
        (void)snprintf(message, sizeof(message), "%s подключился к чату.", client->name);
        broadcast_system(clients, client->client_id, message, client->client_id);
        printf("[Сервер] %s подключился.\n", client->name);
        return 0;
    }

    switch (frame->type) {
        case FRAME_CHAT:
            outgoing = *frame;
            memcpy(outgoing.name, client->name, strlen(client->name) + 1U);
            (void)broadcast_frame(clients, &outgoing, client->client_id, 0);
            break;

        case FRAME_FILE_BEGIN: {
            uint64_t file_size;
            char filename[CHAT_FILE_NAME_MAX + 1U];
            if (file_meta_decode(frame->payload, frame->payload_length,
                                 &file_size, filename, sizeof(filename)) != 0) {
                return -1;
            }
            client->file_active = 1;
            client->file_remaining = file_size;
            outgoing = *frame;
            memcpy(outgoing.name, client->name, strlen(client->name) + 1U);
            (void)broadcast_frame(clients, &outgoing, client->client_id, 0);
            (void)snprintf(message, sizeof(message), "%s отправляет файл %s.",
                           client->name, filename);
            printf("[Сервер] %s\n", message);
            break;
        }

        case FRAME_FILE_DATA:
            client->file_remaining -= frame->payload_length;
            outgoing = *frame;
            memcpy(outgoing.name, client->name, strlen(client->name) + 1U);
            (void)broadcast_frame(clients, &outgoing, client->client_id, 0);
            break;

        case FRAME_FILE_END:
            client->file_active = 0;
            client->file_remaining = 0U;
            outgoing = *frame;
            memcpy(outgoing.name, client->name, strlen(client->name) + 1U);
            (void)broadcast_frame(clients, &outgoing, client->client_id, 0);
            break;

        case FRAME_HEARTBEAT:
            if (queue_frame(&client->tx, frame) != 0) {
                return -1;
            }
            break;

        case FRAME_USERS_REQUEST: {
            size_t i;
            size_t used = 0;
            memset(&outgoing, 0, sizeof(outgoing));
            outgoing.type = FRAME_USERS_LIST;
            for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
                if (clients[i].fd >= 0 && clients[i].joined) {
                    int count = snprintf((char *)outgoing.payload + used,
                                         sizeof(outgoing.payload) - used,
                                         "%s%s", used == 0U ? "" : "\n", clients[i].name);
                    if (count < 0 || (size_t)count >= sizeof(outgoing.payload) - used) {
                        break;
                    }
                    used += (size_t)count;
                }
            }
            if (used == 0U) {
                memcpy(outgoing.payload, "Нет участников", sizeof("Нет участников") - 1U);
                used = sizeof("Нет участников") - 1U;
            }
            outgoing.payload_length = (uint32_t)used;
            (void)queue_frame(&client->tx, &outgoing);
            break;
        }

        case FRAME_LEAVE:
            remove_client(clients, index, 1);
            return 1;

        default:
            return -1;
    }
    return 0;
}

static int read_client(ServerClient clients[], size_t index)
{
    ServerClient *client = &clients[index];

    for (;;) {
        ssize_t received;
        size_t available = sizeof(client->rx) - client->rx_length;
        if (available == 0U) {
            return -1;
        }
        received = recv(client->fd, client->rx + client->rx_length, available, 0);
        if (received == 0) {
            return -1;
        }
        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            return -1;
        }

        client->rx_length += (size_t)received;
        for (;;) {
            ChatFrame frame;
            size_t consumed = 0;
            ProtocolResult result = protocol_decode(client->rx, client->rx_length,
                                                    &frame, &consumed);
            if (result == PROTOCOL_INCOMPLETE) {
                break;
            }
            if (result == PROTOCOL_ERROR) {
                return -1;
            }
            {
                int handled;
                client->last_activity_ms = monotonic_ms();
                handled = handle_client_frame(clients, index, &frame);
                if (handled != 0) {
                    return handled > 0 ? 1 : -1;
                }
            }
            client = &clients[index];
            client->rx_length -= consumed;
            if (client->rx_length > 0U) {
                memmove(client->rx, client->rx + consumed, client->rx_length);
            }
        }
    }
    return 0;
}

static int create_listener(uint16_t port)
{
    int fd;
    int reuse = 1;
    struct sockaddr_in address;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0) {
        close(fd);
        return -1;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) != 0 ||
        listen(fd, SERVER_BACKLOG) != 0 || set_nonblocking(fd) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void accept_clients(int listener, ServerClient clients[])
{
    for (;;) {
        int fd = accept(listener, NULL, NULL);
        size_t i;
        if (fd < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            }
            perror("accept");
            return;
        }
        if (set_nonblocking(fd) != 0) {
            close(fd);
            continue;
        }
        for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
            if (clients[i].fd < 0) {
                clients[i].fd = fd;
                clients[i].last_activity_ms = monotonic_ms();
                byte_queue_init(&clients[i].tx);
                printf("[Сервер] Новое TCP-соединение.\n");
                break;
            }
        }
        if (i == SERVER_MAX_CLIENTS) {
            static const char busy[] = "Сервер переполнен.";
            (void)send(fd, busy, sizeof(busy) - 1U, MSG_NOSIGNAL);
            close(fd);
        }
    }
}

static void expire_inactive_clients(ServerClient clients[])
{
    uint64_t now = monotonic_ms();
    size_t i;

    for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
        if (clients[i].fd >= 0 &&
            heartbeat_is_expired(now, clients[i].last_activity_ms)) {
            if (clients[i].joined) {
                fprintf(stderr, "Таймаут Heartbeat клиента %s; соединение закрывается.\n",
                        clients[i].name);
            }
            remove_client(clients, i, 1);
        }
    }
}

int server_run(uint16_t port)
{
    int listener;
    ServerClient clients[SERVER_MAX_CLIENTS];
    struct sigaction action;
    size_t i;

    for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
        memset(&clients[i], 0, sizeof(clients[i]));
        clients[i].fd = -1;
        byte_queue_init(&clients[i].tx);
    }

    memset(&action, 0, sizeof(action));
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) != 0 ||
        sigaction(SIGTERM, &action, NULL) != 0) {
        return -1;
    }

    listener = create_listener(port);
    if (listener < 0) {
        return -1;
    }

    printf("TCP-сервер запущен на порту %u. Ожидание клиентов...\n", (unsigned int)port);
    while (!server_stop) {
        struct pollfd descriptors[SERVER_MAX_CLIENTS + 1U];
        size_t map[SERVER_MAX_CLIENTS + 1U];
        nfds_t count = 1U;
        int ready;

        descriptors[0].fd = listener;
        descriptors[0].events = POLLIN;
        descriptors[0].revents = 0;
        map[0] = SERVER_MAX_CLIENTS;

        for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
            if (clients[i].fd >= 0) {
                descriptors[count].fd = clients[i].fd;
                descriptors[count].events = POLLIN;
                if (byte_queue_length(&clients[i].tx) > 0U) {
                    descriptors[count].events |= POLLOUT;
                }
                descriptors[count].revents = 0;
                map[count] = i;
                ++count;
            }
        }

        ready = poll(descriptors, count, SERVER_POLL_TIMEOUT_MS);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }
        if (ready == 0) {
            expire_inactive_clients(clients);
            continue;
        }

        if ((descriptors[0].revents & POLLIN) != 0) {
            accept_clients(listener, clients);
        }

        for (i = 1U; i < (size_t)count; ++i) {
            size_t index = map[i];
            short events = descriptors[i].revents;
            int failed = 0;

            if (clients[index].fd < 0) {
                continue;
            }
            if ((events & POLLIN) != 0) {
                int read_result = read_client(clients, index);
                if (read_result < 0) {
                    failed = 1;
                }
            }
            if (!failed && clients[index].fd >= 0 &&
                (events & POLLOUT) != 0 &&
                flush_queue(clients[index].fd, &clients[index].tx) != 0) {
                failed = 1;
            }
            if ((events & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
                failed = 1;
            }
            if (failed && clients[index].fd >= 0) {
                remove_client(clients, index, 1);
            }
        }
        expire_inactive_clients(clients);
    }

    for (i = 0; i < SERVER_MAX_CLIENTS; ++i) {
        if (clients[i].fd >= 0) {
            remove_client(clients, i, 0);
        }
    }
    close(listener);
    printf("TCP-сервер остановлен.\n");
    return 0;
}
