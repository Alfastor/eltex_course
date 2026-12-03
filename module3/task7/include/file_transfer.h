#ifndef FILE_TRANSFER_H
#define FILE_TRANSFER_H

#include <stddef.h>
#include <stdint.h>

#include "protocol.h"

int file_meta_encode(uint64_t file_size, const char *filename,
                     uint8_t *buffer, size_t capacity, size_t *written);
int file_meta_decode(const uint8_t *buffer, size_t length,
                     uint64_t *file_size, char *filename, size_t filename_capacity);
int file_safe_name(const char *input, char *output, size_t capacity);

#endif
