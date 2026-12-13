#define _POSIX_C_SOURCE 200809L

#include "capture.h"

#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define FRAME_BUFFER_SIZE 65536U
#define OUTPUT_BUFFER_SIZE 4096U
#define DEFAULT_OUTPUT_FILE "capture_results.txt"

static volatile sig_atomic_t stop_requested = 0;

static void handle_signal(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static uint64_t monotonic_ms(void)
{
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) {
        return 0;
    }
    return (uint64_t)value.tv_sec * 1000ULL + (uint64_t)value.tv_nsec / 1000000ULL;
}

static int read_line(const char *prompt, char *buffer, size_t capacity)
{
    size_t length;

    fputs(prompt, stdout);
    fflush(stdout);
    if (fgets(buffer, (int)capacity, stdin) == NULL) {
        return -1;
    }

    length = strlen(buffer);
    if (length > 0U && buffer[length - 1U] == '\n') {
        buffer[length - 1U] = '\0';
    } else if (!feof(stdin)) {
        int character;
        while ((character = getchar()) != '\n' && character != EOF) {
        }
        return -1;
    }

    return 0;
}

static void list_ethernet_interfaces(void)
{
    struct if_nameindex *interfaces = if_nameindex();
    struct if_nameindex *current;
    unsigned int number = 0;

    if (interfaces == NULL) {
        perror("if_nameindex");
        return;
    }

    printf("Доступные Ethernet-интерфейсы:\n");
    for (current = interfaces; current->if_index != 0U && current->if_name != NULL; ++current) {
        if (capture_interface_is_ethernet(current->if_name)) {
            printf("  %u. %s\n", ++number, current->if_name);
        }
    }
    if (number == 0U) {
        printf("  Ethernet-интерфейсы не найдены.\n");
    }

    if_freenameindex(interfaces);
}

static int select_interface(char *interface_name, size_t capacity, const char *argument)
{
    char input[128];

    if (argument != NULL) {
        if (strlen(argument) >= capacity || !capture_interface_is_ethernet(argument)) {
            fprintf(stderr, "Интерфейс '%s' не найден или не поддерживает Ethernet-кадры.\n", argument);
            return -1;
        }
        (void)snprintf(interface_name, capacity, "%s", argument);
        return 0;
    }

    list_ethernet_interfaces();
    if (read_line("Введите имя интерфейса (например, eth0 или enp3s0): ", input, sizeof(input)) != 0) {
        return -1;
    }
    if (strlen(input) >= capacity || !capture_interface_is_ethernet(input)) {
        fprintf(stderr, "Некорректный Ethernet-интерфейс.\n");
        return -1;
    }
    (void)snprintf(interface_name, capacity, "%s", input);
    return 0;
}

static int select_filter(CaptureFilter *filter)
{
    char input[32];
    char *end = NULL;
    long choice;

    printf("\nВыберите фильтр:\n");
    printf("  1. UDP-чат задания 6 (сигнатура UDCH)\n");
    printf("  2. DNS через UDP (порт 53)\n");
    if (read_line("Ваш выбор: ", input, sizeof(input)) != 0) {
        return -1;
    }

    errno = 0;
    choice = strtol(input, &end, 10);
    if (errno != 0 || end == input || *end != '\0') {
        return -1;
    }
    if (choice == 1) {
        *filter = CAPTURE_FILTER_TASK6;
        return 0;
    }
    if (choice == 2) {
        *filter = CAPTURE_FILTER_DNS;
        return 0;
    }
    return -1;
}

static int capture_session(int socket_fd, const char *interface_name,
                           const char *output_path, CaptureFilter filter)
{
    uint8_t frame[FRAME_BUFFER_SIZE];
    char output_line[OUTPUT_BUFFER_SIZE];
    FILE *output_file;
    struct pollfd descriptors[2];
    uint64_t started_at = monotonic_ms();
    uint64_t captured_count = 0;

    output_file = fopen(output_path, "w");
    if (output_file == NULL) {
        perror("Не удалось создать файл результатов");
        return -1;
    }

    fprintf(output_file, "Захват UDP-сегментов\nИнтерфейс: %s\nФильтр: %s\n\n",
            interface_name, capture_filter_name(filter));
    printf("\nЗахват запущен. Фильтр: %s.\n", capture_filter_name(filter));
    printf("Результаты сохраняются в '%s'. Для завершения нажмите Enter.\n\n", output_path);

    descriptors[0].fd = socket_fd;
    descriptors[0].events = POLLIN;
    descriptors[0].revents = 0;
    descriptors[1].fd = STDIN_FILENO;
    descriptors[1].events = POLLIN;
    descriptors[1].revents = 0;

    while (!stop_requested) {
        int ready = poll(descriptors, 2, 250);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            fclose(output_file);
            return -1;
        }
        if (ready == 0) {
            continue;
        }

        if ((descriptors[1].revents & (POLLIN | POLLHUP)) != 0) {
            char discard[128];
            if (fgets(discard, sizeof(discard), stdin) == NULL ||
                strchr(discard, '\n') != NULL || feof(stdin)) {
                break;
            }
            printf("Для завершения нажмите Enter.\n");
        }

        if ((descriptors[0].revents & POLLIN) != 0) {
            ssize_t received = recvfrom(socket_fd, frame, sizeof(frame), 0, NULL, NULL);
            if (received < 0) {
                if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                    continue;
                }
                perror("recvfrom");
                break;
            }

            {
                UdpPacketInfo packet;
                if (capture_parse_ethernet_ipv4_udp(frame, (size_t)received, &packet) == 0 &&
                    capture_matches_filter(&packet, filter)) {
                    int line_length;
                    uint64_t elapsed = monotonic_ms() - started_at;
                    line_length = capture_format_packet(output_line, sizeof(output_line),
                                                        elapsed, &packet, filter);
                    if (line_length >= 0) {
                        printf("%s\n", output_line);
                        fprintf(output_file, "%s\n", output_line);
                        fflush(output_file);
                        ++captured_count;
                    }
                }
            }
        }
    }

    fprintf(output_file, "\nЗахват завершён. Всего найдено UDP-сегментов: %llu\n",
            (unsigned long long)captured_count);
    fclose(output_file);
    printf("\nЗахват завершён. Найдено сегментов: %llu.\n",
           (unsigned long long)captured_count);
    printf("Результаты сохранены в '%s'.\n", output_path);
    return 0;
}

int main(int argc, char **argv)
{
    char interface_name[IF_NAMESIZE];
    char output_path[512];
    CaptureFilter filter;
    int socket_fd;
    struct sigaction action;
    const char *provided_interface = NULL;
    const char *provided_output = NULL;
    int result;

    if (argc > 3) {
        fprintf(stderr, "Использование: sudo %s [интерфейс] [файл_результатов]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc >= 2) {
        provided_interface = argv[1];
    }
    if (argc == 3) {
        provided_output = argv[2];
    }

    if (select_interface(interface_name, sizeof(interface_name), provided_interface) != 0) {
        fprintf(stderr, "Не удалось выбрать сетевой интерфейс.\n");
        return EXIT_FAILURE;
    }
    if (select_filter(&filter) != 0) {
        fprintf(stderr, "Не удалось выбрать фильтр.\n");
        return EXIT_FAILURE;
    }

    if (provided_output != NULL) {
        if (strlen(provided_output) >= sizeof(output_path)) {
            fprintf(stderr, "Слишком длинный путь к файлу.\n");
            return EXIT_FAILURE;
        }
        (void)snprintf(output_path, sizeof(output_path), "%s", provided_output);
    } else {
        if (read_line("Файл результатов [capture_results.txt]: ", output_path,
                      sizeof(output_path)) != 0) {
            fprintf(stderr, "Некорректный путь к файлу.\n");
            return EXIT_FAILURE;
        }
        if (output_path[0] == '\0') {
            (void)snprintf(output_path, sizeof(output_path), "%s", DEFAULT_OUTPUT_FILE);
        }
    }

    socket_fd = capture_open_interface(interface_name);
    if (socket_fd < 0) {
        if (errno == EPERM || errno == EACCES) {
            fprintf(stderr, "Недостаточно прав для RAW-сокета. Запустите программу через sudo.\n");
        } else {
            perror("Не удалось открыть RAW-сокет");
        }
        return EXIT_FAILURE;
    }

    memset(&action, 0, sizeof(action));
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) != 0 ||
        sigaction(SIGTERM, &action, NULL) != 0) {
        perror("sigaction");
        close(socket_fd);
        return EXIT_FAILURE;
    }

    result = capture_session(socket_fd, interface_name, output_path, filter);
    close(socket_fd);
    return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
