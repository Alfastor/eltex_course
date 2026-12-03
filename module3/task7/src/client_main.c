#include "client.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    const char *port = "45454";

    if (argc < 3 || argc > 4) {
        fprintf(stderr, "Использование: %s <имя> <IP/имя_сервера> [порт]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 4) {
        port = argv[3];
    }
    if (client_run(argv[1], argv[2], port) != 0) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
