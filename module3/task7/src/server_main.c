#include "server.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define DEFAULT_PORT 45454U

int main(int argc, char **argv)
{
    unsigned long value = DEFAULT_PORT;
    char *end = NULL;

    if (argc > 2) {
        fprintf(stderr, "Использование: %s [порт]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        errno = 0;
        value = strtoul(argv[1], &end, 10);
        if (errno != 0 || end == argv[1] || *end != '\0' ||
            value == 0UL || value > 65535UL) {
            fprintf(stderr, "Порт должен быть числом от 1 до 65535.\n");
            return EXIT_FAILURE;
        }
    }

    if (server_run((uint16_t)value) != 0) {
        perror("Не удалось запустить сервер");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
