#include "priority_queue.h"

#include <stdlib.h>
#include <string.h>

struct PriorityQueueNode {
    PriorityQueueMessage message;
    struct PriorityQueueNode *next;
};

void priority_queue_init(PriorityQueue *queue)
{
    if (queue == NULL) {
        return;
    }

    queue->head = NULL;
    queue->size = 0;
}

void priority_queue_clear(PriorityQueue *queue)
{
    PriorityQueueNode *current;

    if (queue == NULL) {
        return;
    }

    current = queue->head;
    while (current != NULL) {
        PriorityQueueNode *next = current->next;
        free(current);
        current = next;
    }

    queue->head = NULL;
    queue->size = 0;
}

bool priority_queue_is_empty(const PriorityQueue *queue)
{
    return queue == NULL || queue->size == 0;
}

size_t priority_queue_size(const PriorityQueue *queue)
{
    return queue == NULL ? 0 : queue->size;
}

bool priority_queue_get_at(const PriorityQueue *queue, size_t index,
                           PriorityQueueMessage *out)
{
    PriorityQueueNode *current;
    size_t current_index = 0;

    if (queue == NULL || out == NULL || index >= queue->size) {
        return false;
    }

    current = queue->head;
    while (current != NULL && current_index < index) {
        current = current->next;
        current_index++;
    }

    if (current == NULL) {
        return false;
    }

    *out = current->message;
    return true;
}

bool priority_queue_enqueue(PriorityQueue *queue, int priority,
                            const char *text)
{
    PriorityQueueNode *node;
    PriorityQueueNode *current;
    size_t text_length;

    if (queue == NULL || text == NULL ||
        priority < PQ_MIN_PRIORITY || priority > PQ_MAX_PRIORITY) {
        return false;
    }

    text_length = strlen(text);
    if (text_length > PQ_MESSAGE_MAX) {
        return false;
    }

    node = malloc(sizeof(*node));
    if (node == NULL) {
        return false;
    }

    node->message.priority = (uint8_t)priority;
    memcpy(node->message.text, text, text_length + 1);
    node->next = NULL;

    if (queue->head == NULL || priority > queue->head->message.priority) {
        node->next = queue->head;
        queue->head = node;
    } else {
        current = queue->head;
        while (current->next != NULL &&
               current->next->message.priority >= priority) {
            current = current->next;
        }

        node->next = current->next;
        current->next = node;
    }

    queue->size++;
    return true;
}

static bool remove_node(PriorityQueue *queue, PriorityQueueNode *previous,
                        PriorityQueueNode *node, PriorityQueueMessage *out)
{
    if (queue == NULL || node == NULL || out == NULL) {
        return false;
    }

    if (previous == NULL) {
        queue->head = node->next;
    } else {
        previous->next = node->next;
    }

    *out = node->message;
    free(node);
    queue->size--;
    return true;
}

bool priority_queue_dequeue(PriorityQueue *queue, PriorityQueueMessage *out)
{
    if (queue == NULL || queue->head == NULL || out == NULL) {
        return false;
    }

    return remove_node(queue, NULL, queue->head, out);
}

bool priority_queue_dequeue_priority(PriorityQueue *queue, int priority,
                                     PriorityQueueMessage *out)
{
    PriorityQueueNode *current;
    PriorityQueueNode *previous = NULL;

    if (queue == NULL || out == NULL ||
        priority < PQ_MIN_PRIORITY || priority > PQ_MAX_PRIORITY) {
        return false;
    }

    current = queue->head;
    while (current != NULL && current->message.priority > priority) {
        previous = current;
        current = current->next;
    }

    if (current == NULL || current->message.priority != priority) {
        return false;
    }

    return remove_node(queue, previous, current, out);
}

bool priority_queue_dequeue_at_least(PriorityQueue *queue, int min_priority,
                                     PriorityQueueMessage *out)
{
    PriorityQueueNode *current;
    PriorityQueueNode *previous = NULL;
    PriorityQueueNode *candidate = NULL;
    PriorityQueueNode *candidate_previous = NULL;

    if (queue == NULL || out == NULL ||
        min_priority < PQ_MIN_PRIORITY || min_priority > PQ_MAX_PRIORITY) {
        return false;
    }

    current = queue->head;
    while (current != NULL &&
           current->message.priority >= min_priority) {
        if (candidate == NULL ||
            current->message.priority < candidate->message.priority) {
            candidate = current;
            candidate_previous = previous;
        }

        previous = current;
        current = current->next;
    }

    if (candidate == NULL) {
        return false;
    }

    return remove_node(queue, candidate_previous, candidate, out);
}
