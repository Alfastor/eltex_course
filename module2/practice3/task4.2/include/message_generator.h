#ifndef MESSAGE_GENERATOR_H
#define MESSAGE_GENERATOR_H

#include "priority_queue.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool message_generator_generate(PriorityQueue *queue, size_t count,
                                uint32_t seed);

#endif
