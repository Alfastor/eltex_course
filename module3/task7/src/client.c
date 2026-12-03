#define _POSIX_C_SOURCE 200809L

#include "byte_queue.h"
#include "file_transfer.h"
#include "heartbeat.h"
#include "protocol.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define DEFAULT_PORT "45454"
#define CLIENT_RX_CAPACITY (CHAT_FRAME_MAX_SIZE * 2U)
#define CLIENT_TX_LIMIT (4U * 1024U * 1024U)
#define CLIENT_TX_HIGH_WATER (128U * 1024U)
#define CLIENT_INPUT_CAPACITY 4096U
#define MAX_INCOMING_FILES 64U

typedef struct {
    int active;
    uint64_t sender_id;
    uint64_t remaining;
    char sender[CHAT_NAME_MAX + 1U];
    char path[512];
    FILE *stream;
} IncomingFile;

typedef struct {
    FILE *stream;
    uint64_t remaining;
    char filename[CHAT_FILE_NAME_MAX + 1U];
    int active;
} OutgoingFile;

static volatile sig_atomic_t stop_requested = 0;

static void handle_signal(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        return -1;
    }
    return 0;
}

static uint64_t create_client_id(void)
{
    uint64_t id = 0;
    ssize_t received = getrandom(&id, sizeof(id), 0);

    if (received == (ssize_t)sizeof(id) && id != 0U) {
        return id;
    }
    {
        int fd = open("/dev/urandom", O_RDONLY);
        if (fd >= 0) {
            received = read(fd, &id, sizeof(id));
            close(fd);
            if (received == (ssize_t)sizeof(id) && id != 0U) {
                return id;
            }
        }
    }
    id = (uint64_t)time(NULL) ^ ((uint64_t)getpid() << 32U) ^ (uint64_t)(uintptr_t)&id;
    return id == 0U ? 1U : id;
}

static uint64_t monotonic_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0U;
    }
    return (uint64_t)now.tv_sec * 1000U + (uint64_t)now.tv_nsec / 1000000U;
}

static int valid_name(const char *name)
{
    size_t length;
    size_t i;

    if (name == NULL) {
        return 0;
    }
    length = strlen(name);
    if (length == 0U || length > CHAT_NAME_MAX) {
        return 0;
    }
    for (i = 0; i < length; ++i) {
        unsigned char ch = (unsigned char)name[i];
        if (ch < 32U || ch == 127U || ch == '/' || ch == '\\') {
            return 0;
        }
    }
    return 1;
}

static int connect_server(const char *host, const char *port)
{
    struct addrinfo hints;
    struct addrinfo *result = NULL;
    struct addrinfo *item;
    int fd = -1;
    int status;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    status = getaddrinfo(host, port, &hints, &result);
    if (status != 0) {
        fprintf(stderr, "Не удалось определить адрес сервера: %s\n", gai_strerror(status));
        return -1;
    }

    for (item = result; item != NULL; item = item->ai_next) {
        fd = socket(item->ai_family, item->ai_socktype, item->ai_protocol);
        if (fd < 0) {
            continue;
        }
        if (connect(fd, item->ai_addr, item->ai_addrlen) == 0) {
            break;
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(result);

    if (fd >= FD_SETSIZE) {
        close(fd);
        errno = EMFILE;
        return -1;
    }
    if (fd >= 0 && set_nonblocking(fd) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static int queue_frame(ByteQueue *queue, const ChatFrame *frame)
{
    uint8_t encoded[CHAT_FRAME_MAX_SIZE];
    size_t written = 0;

    if (protocol_encode(frame, encoded, sizeof(encoded), &written) != 0) {
        return -1;
    }
    return byte_queue_append(queue, encoded, written, CLIENT_TX_LIMIT);
}

static int queue_heartbeat(ByteQueue *queue, uint64_t client_id)
{
    ChatFrame frame;

    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_HEARTBEAT;
    frame.client_id = client_id;
    return queue_frame(queue, &frame);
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

static void close_incoming(IncomingFile *file, int remove_partial)
{
    if (file->stream != NULL) {
        fclose(file->stream);
        file->stream = NULL;
    }
    if (remove_partial && file->path[0] != '\0') {
        (void)unlink(file->path);
    }
    memset(file, 0, sizeof(*file));
}

static void close_all_incoming(IncomingFile files[])
{
    size_t i;
    for (i = 0; i < MAX_INCOMING_FILES; ++i) {
        if (files[i].active) {
            close_incoming(&files[i], 1);
        }
    }
}

static int create_received_file(IncomingFile *file, const ChatFrame *frame,
                                uint64_t file_size, const char *filename)
{
    char safe_sender[CHAT_NAME_MAX + 1U];
    char safe_filename[CHAT_FILE_NAME_MAX + 1U];
    unsigned int suffix;

    if (file_safe_name(frame->name, safe_sender, sizeof(safe_sender)) != 0 ||
        file_safe_name(filename, safe_filename, sizeof(safe_filename)) != 0) {
        return -1;
    }
    for (suffix = 0; suffix < 1000U; ++suffix) {
        int fd;
        if (suffix == 0U) {
            (void)snprintf(file->path, sizeof(file->path), "received_%s_%s",
                           safe_sender, safe_filename);
        } else {
            (void)snprintf(file->path, sizeof(file->path), "received_%s_%s_%u",
                           safe_sender, safe_filename, suffix);
        }
        fd = open(file->path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd >= 0) {
            file->stream = fdopen(fd, "wb");
            if (file->stream == NULL) {
                close(fd);
                (void)unlink(file->path);
                return -1;
            }
            file->active = 1;
            file->sender_id = frame->client_id;
            file->remaining = file_size;
            memcpy(file->sender, frame->name, strlen(frame->name) + 1U);
            return 0;
        }
        if (errno != EEXIST) {
            return -1;
        }
    }
    return -1;
}

static IncomingFile *find_incoming(IncomingFile files[], uint64_t sender_id)
{
    size_t i;
    for (i = 0; i < MAX_INCOMING_FILES; ++i) {
        if (files[i].active && files[i].sender_id == sender_id) {
            return &files[i];
        }
    }
    return NULL;
}

static IncomingFile *empty_incoming(IncomingFile files[])
{
    size_t i;
    for (i = 0; i < MAX_INCOMING_FILES; ++i) {
        if (!files[i].active) {
            return &files[i];
        }
    }
    return NULL;
}

static void handle_server_frame(const ChatFrame *frame, uint64_t own_id,
                                IncomingFile files[])
{
    if (frame->type == FRAME_HEARTBEAT) {
        return;
    }

    if (frame->type == FRAME_SYSTEM) {
        char message[CHAT_MESSAGE_MAX + 1U];
        size_t i;
        memcpy(message, frame->payload, frame->payload_length);
        message[frame->payload_length] = '\0';
        printf("[Система] %s\n", message);
        if (strstr(message, "покинул чат") != NULL) {
            IncomingFile *file = find_incoming(files, frame->client_id);
            if (file != NULL) {
                close_incoming(file, 1);
            }
        }
        for (i = 0; i < MAX_INCOMING_FILES; ++i) {
            if (files[i].active && frame->client_id != 0U &&
                files[i].sender_id == frame->client_id &&
                strstr(message, "покинул чат") != NULL) {
                close_incoming(&files[i], 1);
            }
        }
        return;
    }

    if (frame->type == FRAME_CHAT) {
        printf("[%s] %.*s\n", frame->name, (int)frame->payload_length,
               (const char *)frame->payload);
        fflush(stdout);
        return;
    }

    if (frame->type == FRAME_USERS_LIST) {
        printf("Участники чата:\n%.*s\n", (int)frame->payload_length,
               (const char *)frame->payload);
        fflush(stdout);
        return;
    }

    if (frame->type == FRAME_FILE_BEGIN) {
        uint64_t file_size;
        char filename[CHAT_FILE_NAME_MAX + 1U];
        IncomingFile *slot;

        if (frame->client_id == own_id ||
            file_meta_decode(frame->payload, frame->payload_length, &file_size,
                             filename, sizeof(filename)) != 0) {
            return;
        }
        slot = find_incoming(files, frame->client_id);
        if (slot != NULL) {
            close_incoming(slot, 1);
        }
        slot = empty_incoming(files);
        if (slot == NULL || create_received_file(slot, frame, file_size, filename) != 0) {
            fprintf(stderr, "Не удалось создать файл для приёма: %s\n", filename);
            return;
        }
        printf("[Файл] Принимается '%s' от %s (%llu байт). Сохранение: %s\n",
               filename, frame->name, (unsigned long long)file_size, slot->path);
        fflush(stdout);
        return;
    }

    if (frame->type == FRAME_FILE_DATA) {
        IncomingFile *file = find_incoming(files, frame->client_id);
        if (file == NULL || frame->payload_length > file->remaining) {
            if (file != NULL) {
                close_incoming(file, 1);
            }
            return;
        }
        if (fwrite(frame->payload, 1U, frame->payload_length, file->stream) !=
            frame->payload_length) {
            fprintf(stderr, "Ошибка записи принятого файла.\n");
            close_incoming(file, 1);
            return;
        }
        file->remaining -= frame->payload_length;
        return;
    }

    if (frame->type == FRAME_FILE_END) {
        IncomingFile *file = find_incoming(files, frame->client_id);
        if (file == NULL) {
            return;
        }
        if (file->remaining == 0U) {
            char saved_path[sizeof(file->path)];
            memcpy(saved_path, file->path, sizeof(saved_path));
            (void)fclose(file->stream);
            file->stream = NULL;
            printf("[Файл] Файл сохранён: %s\n", saved_path);
            memset(file, 0, sizeof(*file));
        } else {
            fprintf(stderr, "Получен неполный файл от %s; удаляю частичный файл.\n",
                    file->sender);
            close_incoming(file, 1);
        }
        fflush(stdout);
    }
}

static int send_chat(ByteQueue *queue, uint64_t client_id, const char *text)
{
    ChatFrame frame;
    size_t length = strlen(text);

    if (length == 0U || length > CHAT_MESSAGE_MAX) {
        fprintf(stderr, "Сообщение должно содержать от 1 до %u байт.\n", CHAT_MESSAGE_MAX);
        return -1;
    }
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_CHAT;
    frame.client_id = client_id;
    frame.payload_length = (uint32_t)length;
    memcpy(frame.payload, text, length);
    return queue_frame(queue, &frame);
}

static int start_file_send(OutgoingFile *file, ByteQueue *queue,
                           uint64_t client_id, const char *path)
{
    struct stat info;
    const char *base;
    uint8_t metadata[8U + CHAT_FILE_NAME_MAX];
    size_t metadata_length = 0;
    ChatFrame frame;
    FILE *stream;

    if (file->active) {
        fprintf(stderr, "Сначала дождитесь завершения предыдущей отправки файла.\n");
        return -1;
    }
    stream = fopen(path, "rb");
    if (stream == NULL) {
        perror("Не удалось открыть файл");
        return -1;
    }
    if (fstat(fileno(stream), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0) {
        fprintf(stderr, "Можно отправлять только обычные файлы.\n");
        fclose(stream);
        return -1;
    }
    base = strrchr(path, '/');
    base = base == NULL ? path : base + 1;
    if (file_meta_encode((uint64_t)info.st_size, base, metadata,
                         sizeof(metadata), &metadata_length) != 0) {
        fprintf(stderr, "Недопустимое имя файла или слишком длинный путь.\n");
        fclose(stream);
        return -1;
    }

    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_FILE_BEGIN;
    frame.client_id = client_id;
    frame.payload_length = (uint32_t)metadata_length;
    memcpy(frame.payload, metadata, metadata_length);
    if (queue_frame(queue, &frame) != 0) {
        fclose(stream);
        return -1;
    }

    file->stream = stream;
    file->remaining = (uint64_t)info.st_size;
    memcpy(file->filename, base, strlen(base) + 1U);
    file->active = 1;
    printf("[Файл] Начата отправка '%s' (%llu байт).\n",
           file->filename, (unsigned long long)file->remaining);
    return 0;
}

static int pump_file(OutgoingFile *file, ByteQueue *queue, uint64_t client_id)
{
    while (file->active && byte_queue_length(queue) < CLIENT_TX_HIGH_WATER) {
        ChatFrame frame;
        uint8_t chunk[CHAT_FILE_CHUNK_MAX];
        size_t wanted;
        size_t received;

        if (file->remaining == 0U) {
            memset(&frame, 0, sizeof(frame));
            frame.type = FRAME_FILE_END;
            frame.client_id = client_id;
            if (queue_frame(queue, &frame) != 0) {
                return -1;
            }
            fclose(file->stream);
            memset(file, 0, sizeof(*file));
            printf("[Файл] Отправка завершена.\n");
            return 0;
        }

        wanted = file->remaining > sizeof(chunk) ? sizeof(chunk) : (size_t)file->remaining;
        received = fread(chunk, 1U, wanted, file->stream);
        if (received != wanted) {
            fprintf(stderr, "Ошибка чтения файла во время отправки.\n");
            return -1;
        }

        memset(&frame, 0, sizeof(frame));
        frame.type = FRAME_FILE_DATA;
        frame.client_id = client_id;
        frame.payload_length = (uint32_t)received;
        memcpy(frame.payload, chunk, received);
        if (queue_frame(queue, &frame) != 0) {
            return -1;
        }
        file->remaining -= received;
    }
    return 0;
}

static void print_help(void)
{
    puts("Команды:");
    puts("  /users        — показать участников чата");
    puts("  /file <путь>  — отправить файл всем остальным участникам");
    puts("  /help         — показать помощь");
    puts("  /quit         — отключиться от сервера");
}

static int process_line(char *line, ByteQueue *queue, uint64_t client_id,
                        OutgoingFile *outgoing, int *quit_requested)
{
    size_t length = strlen(line);
    ChatFrame frame;

    while (length > 0U && (line[length - 1U] == '\r' || line[length - 1U] == '\n')) {
        line[--length] = '\0';
    }
    if (length == 0U) {
        return 0;
    }
    if (strcmp(line, "/quit") == 0 || strcmp(line, "/exit") == 0) {
        if (outgoing->active) {
            puts("Дождитесь окончания отправки файла перед выходом.");
            return 0;
        }
        memset(&frame, 0, sizeof(frame));
        frame.type = FRAME_LEAVE;
        frame.client_id = client_id;
        if (queue_frame(queue, &frame) != 0) {
            return -1;
        }
        *quit_requested = 1;
        return 0;
    }
    if (strcmp(line, "/help") == 0) {
        print_help();
        return 0;
    }
    if (strcmp(line, "/users") == 0) {
        memset(&frame, 0, sizeof(frame));
        frame.type = FRAME_USERS_REQUEST;
        frame.client_id = client_id;
        return queue_frame(queue, &frame);
    }
    if (strncmp(line, "/file ", 6U) == 0) {
        char *path = line + 6U;
        while (*path == ' ') {
            ++path;
        }
        if (*path == '\0') {
            puts("Использование: /file <путь>");
            return 0;
        }
        return start_file_send(outgoing, queue, client_id, path);
    }
    if (line[0] == '/') {
        puts("Неизвестная команда. Введите /help.");
        return 0;
    }

    if (send_chat(queue, client_id, line) != 0) {
        fprintf(stderr, "Не удалось поместить сообщение в очередь отправки.\n");
        return -1;
    }
    printf("[Вы] %s\n", line);
    fflush(stdout);
    return 0;
}

static int receive_from_server(int socket_fd, uint8_t buffer[], size_t *used,
                               uint64_t own_id, IncomingFile files[],
                               uint64_t *last_server_activity_ms)
{
    for (;;) {
        ssize_t received;
        size_t available = CLIENT_RX_CAPACITY - *used;
        if (available == 0U) {
            return -1;
        }
        received = recv(socket_fd, buffer + *used, available, 0);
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

        *used += (size_t)received;
        for (;;) {
            ChatFrame frame;
            size_t consumed = 0;
            ProtocolResult result = protocol_decode(buffer, *used, &frame, &consumed);
            if (result == PROTOCOL_INCOMPLETE) {
                break;
            }
            if (result == PROTOCOL_ERROR) {
                return -1;
            }
            *last_server_activity_ms = monotonic_ms();
            handle_server_frame(&frame, own_id, files);
            *used -= consumed;
            if (*used > 0U) {
                memmove(buffer, buffer + consumed, *used);
            }
        }
    }
    return 0;
}

int client_run(const char *name, const char *host, const char *port)
{
    int socket_fd;
    uint64_t client_id = create_client_id();
    ByteQueue outgoing_queue;
    OutgoingFile outgoing_file;
    IncomingFile incoming_files[MAX_INCOMING_FILES];
    uint8_t receive_buffer[CLIENT_RX_CAPACITY];
    size_t receive_used = 0;
    uint64_t last_server_activity_ms;
    uint64_t next_heartbeat_ms;
    char input[CLIENT_INPUT_CAPACITY];
    size_t input_used = 0;
    int input_open = 1;
    int quit_requested = 0;
    int is_terminal = isatty(STDIN_FILENO);
    struct sigaction action;

    if (!valid_name(name)) {
        fprintf(stderr, "Имя должно содержать от 1 до %u байт без управляющих символов.\n",
                CHAT_NAME_MAX);
        return -1;
    }
    socket_fd = connect_server(host, port);
    if (socket_fd < 0) {
        perror("Не удалось подключиться к серверу");
        return -1;
    }

    memset(&action, 0, sizeof(action));
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) != 0 ||
        sigaction(SIGTERM, &action, NULL) != 0) {
        close(socket_fd);
        return -1;
    }

    byte_queue_init(&outgoing_queue);
    memset(&outgoing_file, 0, sizeof(outgoing_file));
    memset(incoming_files, 0, sizeof(incoming_files));

    {
        ChatFrame join;
        memset(&join, 0, sizeof(join));
        join.type = FRAME_JOIN;
        join.client_id = client_id;
        memcpy(join.name, name, strlen(name) + 1U);
        if (queue_frame(&outgoing_queue, &join) != 0) {
            close(socket_fd);
            byte_queue_clear(&outgoing_queue);
            return -1;
        }
    }

    last_server_activity_ms = monotonic_ms();
    next_heartbeat_ms = last_server_activity_ms + CHAT_HEARTBEAT_INTERVAL_MS;

    printf("Подключено к %s:%s под именем %s.\n", host, port, name);
    print_help();
    if (is_terminal) {
        printf("> ");
        fflush(stdout);
    }

    while (!stop_requested) {
        fd_set read_set;
        fd_set write_set;
        struct timeval timeout;
        int max_fd = socket_fd;
        int ready;
        uint64_t now_ms = monotonic_ms();

        if (heartbeat_is_expired(now_ms, last_server_activity_ms)) {
            fprintf(stderr, "Сервер не отвечает: истёк таймаут Heartbeat.\n");
            break;
        }
        if (!quit_requested && heartbeat_is_due(now_ms, next_heartbeat_ms)) {
            if (queue_heartbeat(&outgoing_queue, client_id) != 0) {
                fprintf(stderr, "Не удалось сформировать Heartbeat.\n");
                break;
            }
            next_heartbeat_ms = now_ms + CHAT_HEARTBEAT_INTERVAL_MS;
        }

        if (outgoing_file.active && pump_file(&outgoing_file, &outgoing_queue, client_id) != 0) {
            break;
        }
        if (quit_requested && byte_queue_length(&outgoing_queue) == 0U) {
            break;
        }

        FD_ZERO(&read_set);
        FD_ZERO(&write_set);
        FD_SET(socket_fd, &read_set);
        if (byte_queue_length(&outgoing_queue) > 0U) {
            FD_SET(socket_fd, &write_set);
        }
        if (input_open && !quit_requested) {
            FD_SET(STDIN_FILENO, &read_set);
            if (STDIN_FILENO > max_fd) {
                max_fd = STDIN_FILENO;
            }
        }
        timeout.tv_sec = 0;
        timeout.tv_usec = 200000;
        ready = select(max_fd + 1, &read_set, &write_set, NULL, &timeout);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("select");
            break;
        }

        if (FD_ISSET(socket_fd, &write_set) &&
            flush_queue(socket_fd, &outgoing_queue) != 0) {
            fprintf(stderr, "Соединение с сервером потеряно при отправке.\n");
            break;
        }
        if (FD_ISSET(socket_fd, &read_set) &&
            receive_from_server(socket_fd, receive_buffer, &receive_used,
                                client_id, incoming_files,
                                &last_server_activity_ms) != 0) {
            puts("Соединение с сервером закрыто.");
            break;
        }

        if (input_open && !quit_requested && FD_ISSET(STDIN_FILENO, &read_set)) {
            char chunk[512];
            ssize_t amount = read(STDIN_FILENO, chunk, sizeof(chunk));
            ssize_t i;
            if (amount == 0) {
                input_open = 0;
                (void)process_line("/quit", &outgoing_queue, client_id,
                                   &outgoing_file, &quit_requested);
            } else if (amount < 0 && errno != EINTR && errno != EAGAIN) {
                perror("read stdin");
                break;
            } else if (amount > 0) {
                for (i = 0; i < amount; ++i) {
                    if (chunk[i] == '\n') {
                        input[input_used] = '\0';
                        if (process_line(input, &outgoing_queue, client_id,
                                         &outgoing_file, &quit_requested) != 0) {
                            quit_requested = 1;
                        }
                        input_used = 0U;
                        if (is_terminal && !quit_requested) {
                            printf("> ");
                            fflush(stdout);
                        }
                    } else if (input_used + 1U < sizeof(input)) {
                        input[input_used++] = chunk[i];
                    } else {
                        input_used = 0U;
                        puts("Ввод слишком длинный и был отброшен.");
                    }
                }
            }
        }
    }

    if (outgoing_file.stream != NULL) {
        fclose(outgoing_file.stream);
    }
    close_all_incoming(incoming_files);
    byte_queue_clear(&outgoing_queue);
    close(socket_fd);
    puts("Клиент завершил работу.");
    return 0;
}
