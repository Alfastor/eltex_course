#ifndef PRIORITY_QUEUE_H
#define PRIORITY_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PQ_MIN_PRIORITY 0
#define PQ_MAX_PRIORITY 255
#define PQ_MESSAGE_MAX 127

typedef struct {
    uint8_t priority;
    char text[PQ_MESSAGE_MAX + 1];
} PriorityQueueMessage;

typedef struct PriorityQueueNode PriorityQueueNode;

typedef struct {
    PriorityQueueNode *head;
    size_t size;
} PriorityQueue;

void priority_queue_init(PriorityQueue *queue);
void priority_queue_clear(PriorityQueue *queue);
bool priority_queue_is_empty(const PriorityQueue *queue);
size_t priority_queue_size(const PriorityQueue *queue);
bool priority_queue_get_at(const PriorityQueue *queue, size_t index,
                           PriorityQueueMessage *out);

bool priority_queue_enqueue(PriorityQueue *queue, int priority,
                            const char *text);
bool priority_queue_dequeue(PriorityQueue *queue, PriorityQueueMessage *out);
bool priority_queue_dequeue_priority(PriorityQueue *queue, int priority,
                                     PriorityQueueMessage *out);
bool priority_queue_dequeue_at_least(PriorityQueue *queue, int min_priority,
                                     PriorityQueueMessage *out);

#endif
