#include "unity.h"
#include "message_generator.h"
#include "priority_queue.h"

#include <string.h>

static PriorityQueue queue;

void setUp(void)
{
    priority_queue_init(&queue);
}

void tearDown(void)
{
    priority_queue_clear(&queue);
}

void test_queue_initialization(void)
{
    TEST_ASSERT_TRUE(priority_queue_is_empty(&queue));
    TEST_ASSERT_EQUAL_UINT(0, priority_queue_size(&queue));
    TEST_ASSERT_TRUE(priority_queue_is_empty(NULL));
    TEST_ASSERT_EQUAL_UINT(0, priority_queue_size(NULL));
}

void test_enqueue_and_dequeue_single_message(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 100, "test"));
    TEST_ASSERT_EQUAL_UINT(1, priority_queue_size(&queue));
    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_UINT8(100, result.priority);
    TEST_ASSERT_EQUAL_STRING("test", result.text);
    TEST_ASSERT_TRUE(priority_queue_is_empty(&queue));
}

void test_higher_priority_is_extracted_first(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 10, "low"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 255, "highest"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 128, "middle"));

    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_UINT8(255, result.priority);
    TEST_ASSERT_EQUAL_STRING("highest", result.text);
}

void test_equal_priorities_preserve_insertion_order(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 50, "first"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 50, "second"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 50, "third"));

    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_STRING("first", result.text);
    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_STRING("second", result.text);
    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_STRING("third", result.text);
}

void test_extract_exact_priority_keeps_other_messages(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 220, "high"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 100, "target one"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 100, "target two"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 20, "low"));

    TEST_ASSERT_TRUE(priority_queue_dequeue_priority(&queue, 100, &result));
    TEST_ASSERT_EQUAL_STRING("target one", result.text);
    TEST_ASSERT_EQUAL_UINT(3, priority_queue_size(&queue));

    TEST_ASSERT_TRUE(priority_queue_dequeue_priority(&queue, 100, &result));
    TEST_ASSERT_EQUAL_STRING("target two", result.text);
}

void test_exact_priority_not_found_does_not_change_queue(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 200, "message"));
    TEST_ASSERT_FALSE(priority_queue_dequeue_priority(&queue, 100, &result));
    TEST_ASSERT_EQUAL_UINT(1, priority_queue_size(&queue));
}

void test_extract_at_least_returns_lowest_eligible_priority(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 80, "below threshold"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 180, "lowest eligible"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 220, "highest eligible"));

    TEST_ASSERT_TRUE(priority_queue_dequeue_at_least(&queue, 150, &result));
    TEST_ASSERT_EQUAL_UINT8(180, result.priority);
    TEST_ASSERT_EQUAL_STRING("lowest eligible", result.text);
    TEST_ASSERT_EQUAL_UINT(2, priority_queue_size(&queue));

    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_UINT8(220, result.priority);
    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_UINT8(80, result.priority);
}

void test_at_least_with_equal_lowest_priority_preserves_fifo(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 250, "higher"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 180, "first at threshold"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 180, "second at threshold"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 120, "below threshold"));

    TEST_ASSERT_TRUE(priority_queue_dequeue_at_least(&queue, 150, &result));
    TEST_ASSERT_EQUAL_UINT8(180, result.priority);
    TEST_ASSERT_EQUAL_STRING("first at threshold", result.text);

    TEST_ASSERT_TRUE(priority_queue_dequeue_at_least(&queue, 150, &result));
    TEST_ASSERT_EQUAL_UINT8(180, result.priority);
    TEST_ASSERT_EQUAL_STRING("second at threshold", result.text);
}

void test_at_least_failure_preserves_queue(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 100, "message"));
    TEST_ASSERT_FALSE(priority_queue_dequeue_at_least(&queue, 101, &result));
    TEST_ASSERT_EQUAL_UINT(1, priority_queue_size(&queue));
}

void test_priority_boundaries_zero_and_255(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 0, "zero"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 255, "maximum"));
    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_UINT8(255, result.priority);
    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_UINT8(0, result.priority);
}

void test_enqueue_rejects_invalid_arguments(void)
{
    char too_long[PQ_MESSAGE_MAX + 2];

    memset(too_long, 'x', sizeof(too_long) - 1);
    too_long[sizeof(too_long) - 1] = '\0';

    TEST_ASSERT_FALSE(priority_queue_enqueue(NULL, 10, "text"));
    TEST_ASSERT_FALSE(priority_queue_enqueue(&queue, -1, "text"));
    TEST_ASSERT_FALSE(priority_queue_enqueue(&queue, 256, "text"));
    TEST_ASSERT_FALSE(priority_queue_enqueue(&queue, 10, NULL));
    TEST_ASSERT_FALSE(priority_queue_enqueue(&queue, 10, too_long));
    TEST_ASSERT_EQUAL_UINT(0, priority_queue_size(&queue));
}

void test_dequeue_rejects_invalid_arguments(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_FALSE(priority_queue_dequeue(NULL, &result));
    TEST_ASSERT_FALSE(priority_queue_dequeue(&queue, NULL));
    TEST_ASSERT_FALSE(priority_queue_dequeue_priority(&queue, -1, &result));
    TEST_ASSERT_FALSE(priority_queue_dequeue_priority(&queue, 256, &result));
    TEST_ASSERT_FALSE(priority_queue_dequeue_at_least(&queue, -1, &result));
    TEST_ASSERT_FALSE(priority_queue_dequeue_at_least(&queue, 256, &result));
}

void test_dequeue_from_empty_queue(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_FALSE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_FALSE(priority_queue_dequeue_priority(&queue, 0, &result));
    TEST_ASSERT_FALSE(priority_queue_dequeue_at_least(&queue, 0, &result));
}

void test_get_at_returns_elements_in_priority_order(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 10, "low"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 255, "high"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 100, "middle"));

    TEST_ASSERT_TRUE(priority_queue_get_at(&queue, 0, &result));
    TEST_ASSERT_EQUAL_STRING("high", result.text);
    TEST_ASSERT_TRUE(priority_queue_get_at(&queue, 1, &result));
    TEST_ASSERT_EQUAL_STRING("middle", result.text);
    TEST_ASSERT_TRUE(priority_queue_get_at(&queue, 2, &result));
    TEST_ASSERT_EQUAL_STRING("low", result.text);
    TEST_ASSERT_FALSE(priority_queue_get_at(&queue, 3, &result));
    TEST_ASSERT_FALSE(priority_queue_get_at(&queue, 0, NULL));
}

void test_clear_removes_all_elements_and_queue_can_be_reused(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 10, "old"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 20, "old two"));
    priority_queue_clear(&queue);
    TEST_ASSERT_TRUE(priority_queue_is_empty(&queue));
    TEST_ASSERT_EQUAL_UINT(0, priority_queue_size(&queue));

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 200, "new"));
    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_STRING("new", result.text);
}

void test_generator_creates_requested_number_of_messages(void)
{
    TEST_ASSERT_TRUE(message_generator_generate(&queue, 25, 12345));
    TEST_ASSERT_EQUAL_UINT(25, priority_queue_size(&queue));
}

void test_generator_uses_only_valid_priorities_and_sorted_order(void)
{
    PriorityQueueMessage previous;
    PriorityQueueMessage current;
    size_t index;
    size_t count = 100;

    TEST_ASSERT_TRUE(message_generator_generate(&queue, count, 98765));
    TEST_ASSERT_EQUAL_UINT(count, priority_queue_size(&queue));
    TEST_ASSERT_TRUE(priority_queue_get_at(&queue, 0, &previous));
    TEST_ASSERT_TRUE(previous.priority <= PQ_MAX_PRIORITY);

    for (index = 1; index < count; index++) {
        TEST_ASSERT_TRUE(priority_queue_get_at(&queue, index, &current));
        TEST_ASSERT_TRUE(current.priority <= PQ_MAX_PRIORITY);
        TEST_ASSERT_TRUE(previous.priority >= current.priority);
        previous = current;
    }
}

void test_generator_is_reproducible_for_same_seed(void)
{
    PriorityQueue second_queue;
    PriorityQueueMessage first;
    PriorityQueueMessage second;
    size_t index;

    priority_queue_init(&second_queue);
    TEST_ASSERT_TRUE(message_generator_generate(&queue, 20, 424242));
    TEST_ASSERT_TRUE(message_generator_generate(&second_queue, 20, 424242));
    TEST_ASSERT_EQUAL_UINT(priority_queue_size(&queue),
                           priority_queue_size(&second_queue));

    for (index = 0; index < priority_queue_size(&queue); index++) {
        TEST_ASSERT_TRUE(priority_queue_get_at(&queue, index, &first));
        TEST_ASSERT_TRUE(priority_queue_get_at(&second_queue, index, &second));
        TEST_ASSERT_EQUAL_UINT8(first.priority, second.priority);
        TEST_ASSERT_EQUAL_STRING(first.text, second.text);
    }

    priority_queue_clear(&second_queue);
}

void test_generator_accepts_zero_messages_and_rejects_null_queue(void)
{
    TEST_ASSERT_TRUE(message_generator_generate(&queue, 0, 1));
    TEST_ASSERT_TRUE(priority_queue_is_empty(&queue));
    TEST_ASSERT_FALSE(message_generator_generate(NULL, 1, 1));
}

void test_all_three_extraction_operations_work_in_sequence(void)
{
    PriorityQueueMessage result;

    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 40, "routine"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 200, "network"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 128, "warning"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 255, "critical"));
    TEST_ASSERT_TRUE(priority_queue_enqueue(&queue, 180, "retry"));

    TEST_ASSERT_TRUE(priority_queue_dequeue(&queue, &result));
    TEST_ASSERT_EQUAL_STRING("critical", result.text);
    TEST_ASSERT_TRUE(priority_queue_dequeue_priority(&queue, 128, &result));
    TEST_ASSERT_EQUAL_STRING("warning", result.text);
    TEST_ASSERT_TRUE(priority_queue_dequeue_at_least(&queue, 170, &result));
    TEST_ASSERT_EQUAL_UINT8(180, result.priority);
    TEST_ASSERT_EQUAL_STRING("retry", result.text);
    TEST_ASSERT_EQUAL_UINT(2, priority_queue_size(&queue));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_queue_initialization);
    RUN_TEST(test_enqueue_and_dequeue_single_message);
    RUN_TEST(test_higher_priority_is_extracted_first);
    RUN_TEST(test_equal_priorities_preserve_insertion_order);
    RUN_TEST(test_extract_exact_priority_keeps_other_messages);
    RUN_TEST(test_exact_priority_not_found_does_not_change_queue);
    RUN_TEST(test_extract_at_least_returns_lowest_eligible_priority);
    RUN_TEST(test_at_least_with_equal_lowest_priority_preserves_fifo);
    RUN_TEST(test_at_least_failure_preserves_queue);
    RUN_TEST(test_priority_boundaries_zero_and_255);
    RUN_TEST(test_enqueue_rejects_invalid_arguments);
    RUN_TEST(test_dequeue_rejects_invalid_arguments);
    RUN_TEST(test_dequeue_from_empty_queue);
    RUN_TEST(test_get_at_returns_elements_in_priority_order);
    RUN_TEST(test_clear_removes_all_elements_and_queue_can_be_reused);
    RUN_TEST(test_generator_creates_requested_number_of_messages);
    RUN_TEST(test_generator_uses_only_valid_priorities_and_sorted_order);
    RUN_TEST(test_generator_is_reproducible_for_same_seed);
    RUN_TEST(test_generator_accepts_zero_messages_and_rejects_null_queue);
    RUN_TEST(test_all_three_extraction_operations_work_in_sequence);
    return UNITY_END();
}
