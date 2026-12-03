#ifndef BYTE_QUEUE_H
#define BYTE_QUEUE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t offset;
    size_t length;
    size_t capacity;
} ByteQueue;

void byte_queue_init(ByteQueue *queue);
int byte_queue_append(ByteQueue *queue, const uint8_t *data, size_t length, size_t limit);
const uint8_t *byte_queue_data(const ByteQueue *queue);
size_t byte_queue_length(const ByteQueue *queue);
void byte_queue_consume(ByteQueue *queue, size_t length);
void byte_queue_clear(ByteQueue *queue);

#endif
