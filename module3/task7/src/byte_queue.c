#include "byte_queue.h"

#include <stdlib.h>
#include <string.h>

void byte_queue_init(ByteQueue *queue)
{
    if (queue != NULL) {
        memset(queue, 0, sizeof(*queue));
    }
}

int byte_queue_append(ByteQueue *queue, const uint8_t *data, size_t length, size_t limit)
{
    size_t required;
    size_t capacity;
    uint8_t *resized;

    if (queue == NULL || (data == NULL && length != 0U) ||
        length > limit || queue->length > limit - length) {
        return -1;
    }
    if (length == 0U) {
        return 0;
    }

    if (queue->offset > 0U &&
        (queue->capacity - queue->offset < queue->length + length)) {
        memmove(queue->data, queue->data + queue->offset, queue->length);
        queue->offset = 0U;
    }

    required = queue->offset + queue->length + length;
    if (required > queue->capacity) {
        capacity = queue->capacity == 0U ? 1024U : queue->capacity;
        while (capacity < required) {
            if (capacity > limit / 2U) {
                capacity = limit;
                break;
            }
            capacity *= 2U;
        }
        if (capacity < required) {
            return -1;
        }
        resized = realloc(queue->data, capacity);
        if (resized == NULL) {
            return -1;
        }
        queue->data = resized;
        queue->capacity = capacity;
    }

    memcpy(queue->data + queue->offset + queue->length, data, length);
    queue->length += length;
    return 0;
}

const uint8_t *byte_queue_data(const ByteQueue *queue)
{
    if (queue == NULL || queue->length == 0U) {
        return NULL;
    }
    return queue->data + queue->offset;
}

size_t byte_queue_length(const ByteQueue *queue)
{
    return queue == NULL ? 0U : queue->length;
}

void byte_queue_consume(ByteQueue *queue, size_t length)
{
    if (queue == NULL) {
        return;
    }
    if (length >= queue->length) {
        queue->offset = 0U;
        queue->length = 0U;
        return;
    }
    queue->offset += length;
    queue->length -= length;
}

void byte_queue_clear(ByteQueue *queue)
{
    if (queue != NULL) {
        free(queue->data);
        memset(queue, 0, sizeof(*queue));
    }
}
