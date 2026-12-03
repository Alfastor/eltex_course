#include "file_transfer.h"

#include <ctype.h>
#include <string.h>

int file_meta_encode(uint64_t file_size, const char *filename,
                     uint8_t *buffer, size_t capacity, size_t *written)
{
    size_t name_length;
    size_t i;

    if (filename == NULL || buffer == NULL || written == NULL) {
        return -1;
    }
    name_length = strnlen(filename, CHAT_FILE_NAME_MAX + 1U);
    if (name_length == 0U || name_length > CHAT_FILE_NAME_MAX ||
        capacity < 8U + name_length) {
        return -1;
    }
    for (i = 0; i < name_length; ++i) {
        if (filename[i] == '/' || filename[i] == '\\' ||
            (unsigned char)filename[i] < 32U || filename[i] == ':') {
            return -1;
        }
    }
    if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0) {
        return -1;
    }

    for (i = 0; i < 8U; ++i) {
        buffer[i] = (uint8_t)(file_size >> (56U - (unsigned int)(8U * i)));
    }
    memcpy(buffer + 8U, filename, name_length);
    *written = 8U + name_length;
    return 0;
}

int file_meta_decode(const uint8_t *buffer, size_t length,
                     uint64_t *file_size, char *filename, size_t filename_capacity)
{
    size_t name_length;
    size_t i;
    uint64_t decoded_size = 0;

    if (buffer == NULL || file_size == NULL || filename == NULL || length < 9U) {
        return -1;
    }
    name_length = length - 8U;
    if (name_length > CHAT_FILE_NAME_MAX || filename_capacity <= name_length) {
        return -1;
    }
    for (i = 0; i < 8U; ++i) {
        decoded_size = (decoded_size << 8U) | buffer[i];
    }
    for (i = 0; i < name_length; ++i) {
        unsigned char ch = buffer[8U + i];
        if (ch == '/' || ch == '\\' || ch == ':' || ch < 32U || ch == 127U) {
            return -1;
        }
    }
    memcpy(filename, buffer + 8U, name_length);
    filename[name_length] = '\0';
    if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0) {
        return -1;
    }
    *file_size = decoded_size;
    return 0;
}

int file_safe_name(const char *input, char *output, size_t capacity)
{
    size_t i;
    size_t length;

    if (input == NULL || output == NULL || capacity < 2U) {
        return -1;
    }
    length = strnlen(input, CHAT_FILE_NAME_MAX + 1U);
    if (length == 0U || length > CHAT_FILE_NAME_MAX) {
        return -1;
    }
    for (i = 0; i < length && i + 1U < capacity; ++i) {
        unsigned char ch = (unsigned char)input[i];
        if (ch == '/' || ch == '\\' || ch == ':' || ch < 32U || ch == 127U) {
            return -1;
        }
        output[i] = (char)ch;
    }
    if (i != length) {
        return -1;
    }
    output[length] = '\0';
    if (strcmp(output, ".") == 0 || strcmp(output, "..") == 0) {
        return -1;
    }
    return 0;
}
