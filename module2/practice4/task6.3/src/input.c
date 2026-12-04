#include "input.h"

#include <stdio.h>
#include <string.h>

int input_read_line(char *buffer, int size)
{
    size_t length;
    int ch;

    if (buffer == NULL || size <= 1 || fgets(buffer, size, stdin) == NULL) {
        return 0;
    }

    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[length - 1] = '\0';
    } else {
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }

    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\r') {
        buffer[length - 1] = '\0';
    }
    return 1;
}

int input_is_empty(const char *str)
{
    return str == NULL || str[0] == '\0';
}
