#include "byte_queue.h"
#include "chat_rules.h"
#include "file_transfer.h"
#include "heartbeat.h"
#include "protocol.h"
#include "unity.h"

#include <stdint.h>
#include <string.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static size_t encode_frame(const ChatFrame *frame, uint8_t *buffer, size_t capacity)
{
    size_t written = 0;
    TEST_ASSERT_EQUAL_INT(0, protocol_encode(frame, buffer, capacity, &written));
    return written;
}

static ChatFrame make_chat(uint64_t id, const char *text)
{
    ChatFrame frame;
    size_t length = strlen(text);
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_CHAT;
    frame.client_id = id;
    frame.payload_length = (uint32_t)length;
    memcpy(frame.payload, text, length);
    return frame;
}

void test_chat_frame_round_trip(void)
{
    ChatFrame source = make_chat(UINT64_C(0x123456789ABCDEF0), "Привет");
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = encode_frame(&source, buffer, sizeof(buffer));
    size_t consumed = 0;

    TEST_ASSERT_EQUAL_INT(PROTOCOL_COMPLETE,
                          protocol_decode(buffer, written, &decoded, &consumed));
    TEST_ASSERT_EQUAL_UINT64(source.client_id, decoded.client_id);
    TEST_ASSERT_EQUAL_INT(FRAME_CHAT, decoded.type);
    TEST_ASSERT_EQUAL_UINT32(source.payload_length, decoded.payload_length);
    TEST_ASSERT_EQUAL_MEMORY(source.payload, decoded.payload, source.payload_length);
    TEST_ASSERT_EQUAL_size_t(written, consumed);
}


void test_heartbeat_frame_round_trip(void)
{
    ChatFrame source;
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = 0U;
    size_t consumed = 0U;

    memset(&source, 0, sizeof(source));
    source.type = FRAME_HEARTBEAT;
    source.client_id = UINT64_C(0x123456789ABCDEF0);

    TEST_ASSERT_EQUAL_INT(0, protocol_encode(&source, buffer, sizeof(buffer), &written));
    TEST_ASSERT_EQUAL_INT(PROTOCOL_COMPLETE,
                          protocol_decode(buffer, written, &decoded, &consumed));
    TEST_ASSERT_EQUAL_INT(FRAME_HEARTBEAT, decoded.type);
    TEST_ASSERT_EQUAL_UINT64(source.client_id, decoded.client_id);
    TEST_ASSERT_EQUAL_UINT32(0U, decoded.payload_length);
    TEST_ASSERT_EQUAL_size_t(written, consumed);
}

void test_heartbeat_rejects_payload(void)
{
    ChatFrame frame;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = 0U;

    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_HEARTBEAT;
    frame.client_id = 1U;
    frame.payload_length = 1U;
    frame.payload[0] = 1U;

    TEST_ASSERT_EQUAL_INT(-1, protocol_encode(&frame, buffer, sizeof(buffer), &written));
}

void test_join_frame_round_trip(void)
{
    ChatFrame source;
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written;
    size_t consumed = 0;

    memset(&source, 0, sizeof(source));
    source.type = FRAME_JOIN;
    source.client_id = 55U;
    strcpy(source.name, "Alice");
    written = encode_frame(&source, buffer, sizeof(buffer));

    TEST_ASSERT_EQUAL_INT(PROTOCOL_COMPLETE,
                          protocol_decode(buffer, written, &decoded, &consumed));
    TEST_ASSERT_EQUAL_STRING("Alice", decoded.name);
    TEST_ASSERT_EQUAL_UINT64(55U, decoded.client_id);
}

void test_file_end_with_sender_name_round_trip(void)
{
    ChatFrame source;
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = 0U;
    size_t consumed = 0U;

    memset(&source, 0, sizeof(source));
    source.type = FRAME_FILE_END;
    source.client_id = UINT64_C(0x123456789ABCDEF0);
    strcpy(source.name, "Alice");

    TEST_ASSERT_EQUAL_INT(0, protocol_encode(&source, buffer, sizeof(buffer), &written));
    TEST_ASSERT_EQUAL_INT(PROTOCOL_COMPLETE,
                          protocol_decode(buffer, written, &decoded, &consumed));
    TEST_ASSERT_EQUAL_INT(FRAME_FILE_END, decoded.type);
    TEST_ASSERT_EQUAL_STRING("Alice", decoded.name);
    TEST_ASSERT_EQUAL_UINT64(source.client_id, decoded.client_id);
    TEST_ASSERT_EQUAL_UINT32(0U, decoded.payload_length);
    TEST_ASSERT_EQUAL_size_t(written, consumed);
}

void test_file_end_rejects_payload(void)
{
    ChatFrame frame;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = 0U;

    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_FILE_END;
    frame.client_id = 1U;
    frame.payload_length = 1U;
    frame.payload[0] = 1U;

    TEST_ASSERT_EQUAL_INT(-1, protocol_encode(&frame, buffer, sizeof(buffer), &written));
}

void test_binary_file_chunk_round_trip(void)
{
    ChatFrame source;
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written;
    size_t consumed = 0;
    size_t i;

    memset(&source, 0, sizeof(source));
    source.type = FRAME_FILE_DATA;
    source.client_id = 88U;
    source.payload_length = 256U;
    for (i = 0; i < source.payload_length; ++i) {
        source.payload[i] = (uint8_t)i;
    }
    written = encode_frame(&source, buffer, sizeof(buffer));

    TEST_ASSERT_EQUAL_INT(PROTOCOL_COMPLETE,
                          protocol_decode(buffer, written, &decoded, &consumed));
    TEST_ASSERT_EQUAL_MEMORY(source.payload, decoded.payload, source.payload_length);
}

void test_decode_returns_incomplete_for_short_header(void)
{
    uint8_t buffer[CHAT_FRAME_HEADER_SIZE] = {0};
    ChatFrame decoded;
    size_t consumed = 0;
    TEST_ASSERT_EQUAL_INT(PROTOCOL_INCOMPLETE,
                          protocol_decode(buffer, CHAT_FRAME_HEADER_SIZE - 1U,
                                          &decoded, &consumed));
}

void test_decode_returns_incomplete_for_short_payload(void)
{
    ChatFrame source = make_chat(1U, "hello");
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = encode_frame(&source, buffer, sizeof(buffer));
    size_t consumed = 0;
    TEST_ASSERT_EQUAL_INT(PROTOCOL_INCOMPLETE,
                          protocol_decode(buffer, written - 1U, &decoded, &consumed));
}

void test_decode_rejects_invalid_magic(void)
{
    ChatFrame source = make_chat(1U, "hello");
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = encode_frame(&source, buffer, sizeof(buffer));
    size_t consumed = 0;
    buffer[0] = 'X';
    TEST_ASSERT_EQUAL_INT(PROTOCOL_ERROR,
                          protocol_decode(buffer, written, &decoded, &consumed));
}

void test_decode_rejects_invalid_version(void)
{
    ChatFrame source = make_chat(1U, "hello");
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = encode_frame(&source, buffer, sizeof(buffer));
    size_t consumed = 0;
    buffer[4] = 99U;
    TEST_ASSERT_EQUAL_INT(PROTOCOL_ERROR,
                          protocol_decode(buffer, written, &decoded, &consumed));
}

void test_decode_rejects_unknown_type(void)
{
    ChatFrame source = make_chat(1U, "hello");
    ChatFrame decoded;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = encode_frame(&source, buffer, sizeof(buffer));
    size_t consumed = 0;
    buffer[5] = 99U;
    TEST_ASSERT_EQUAL_INT(PROTOCOL_ERROR,
                          protocol_decode(buffer, written, &decoded, &consumed));
}

void test_encode_rejects_empty_join_name(void)
{
    ChatFrame frame;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = 0;
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_JOIN;
    frame.client_id = 1U;
    TEST_ASSERT_EQUAL_INT(-1, protocol_encode(&frame, buffer, sizeof(buffer), &written));
}

void test_encode_rejects_empty_chat(void)
{
    ChatFrame frame;
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = 0;
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_CHAT;
    frame.client_id = 1U;
    TEST_ASSERT_EQUAL_INT(-1, protocol_encode(&frame, buffer, sizeof(buffer), &written));
}

void test_encode_rejects_payload_over_limit(void)
{
    ChatFrame frame = make_chat(1U, "hello");
    uint8_t buffer[CHAT_FRAME_MAX_SIZE];
    size_t written = 0;
    frame.payload_length = CHAT_FRAME_PAYLOAD_MAX + 1U;
    TEST_ASSERT_EQUAL_INT(-1, protocol_encode(&frame, buffer, sizeof(buffer), &written));
}

void test_file_metadata_round_trip(void)
{
    uint8_t buffer[8U + CHAT_FILE_NAME_MAX];
    size_t written = 0;
    uint64_t size = 0;
    char name[CHAT_FILE_NAME_MAX + 1U];

    TEST_ASSERT_EQUAL_INT(0, file_meta_encode(UINT64_C(9876543210), "report.bin",
                                              buffer, sizeof(buffer), &written));
    TEST_ASSERT_EQUAL_INT(0, file_meta_decode(buffer, written, &size, name, sizeof(name)));
    TEST_ASSERT_EQUAL_UINT64(UINT64_C(9876543210), size);
    TEST_ASSERT_EQUAL_STRING("report.bin", name);
}

void test_file_metadata_supports_empty_file(void)
{
    uint8_t buffer[8U + CHAT_FILE_NAME_MAX];
    size_t written = 0;
    uint64_t size = 10U;
    char name[CHAT_FILE_NAME_MAX + 1U];

    TEST_ASSERT_EQUAL_INT(0, file_meta_encode(0U, "empty.txt", buffer, sizeof(buffer), &written));
    TEST_ASSERT_EQUAL_INT(0, file_meta_decode(buffer, written, &size, name, sizeof(name)));
    TEST_ASSERT_EQUAL_UINT64(0U, size);
}

void test_file_metadata_rejects_path_traversal(void)
{
    uint8_t buffer[8U + CHAT_FILE_NAME_MAX];
    size_t written = 0;
    TEST_ASSERT_EQUAL_INT(-1, file_meta_encode(10U, "../secret.txt",
                                               buffer, sizeof(buffer), &written));
}

void test_file_metadata_rejects_short_data(void)
{
    uint64_t size = 0;
    char name[CHAT_FILE_NAME_MAX + 1U];
    uint8_t buffer[8] = {0};
    TEST_ASSERT_EQUAL_INT(-1, file_meta_decode(buffer, sizeof(buffer),
                                               &size, name, sizeof(name)));
}

void test_safe_filename_accepts_regular_name(void)
{
    char output[CHAT_FILE_NAME_MAX + 1U];
    TEST_ASSERT_EQUAL_INT(0, file_safe_name("photo_2026.png", output, sizeof(output)));
    TEST_ASSERT_EQUAL_STRING("photo_2026.png", output);
}

void test_safe_filename_rejects_slashes(void)
{
    char output[CHAT_FILE_NAME_MAX + 1U];
    TEST_ASSERT_EQUAL_INT(-1, file_safe_name("../bad.txt", output, sizeof(output)));
}

void test_byte_queue_append_and_read(void)
{
    ByteQueue queue;
    const uint8_t input[] = {1U, 2U, 3U, 4U};
    byte_queue_init(&queue);
    TEST_ASSERT_EQUAL_INT(0, byte_queue_append(&queue, input, sizeof(input), 64U));
    TEST_ASSERT_EQUAL_size_t(sizeof(input), byte_queue_length(&queue));
    TEST_ASSERT_EQUAL_MEMORY(input, byte_queue_data(&queue), sizeof(input));
    byte_queue_clear(&queue);
}

void test_byte_queue_consume_preserves_remaining_data(void)
{
    ByteQueue queue;
    const uint8_t input[] = {10U, 20U, 30U, 40U};
    const uint8_t expected[] = {30U, 40U};
    byte_queue_init(&queue);
    TEST_ASSERT_EQUAL_INT(0, byte_queue_append(&queue, input, sizeof(input), 64U));
    byte_queue_consume(&queue, 2U);
    TEST_ASSERT_EQUAL_size_t(2U, byte_queue_length(&queue));
    TEST_ASSERT_EQUAL_MEMORY(expected, byte_queue_data(&queue), sizeof(expected));
    byte_queue_clear(&queue);
}

void test_byte_queue_obeys_size_limit(void)
{
    ByteQueue queue;
    const uint8_t input[] = {1U, 2U, 3U};
    byte_queue_init(&queue);
    TEST_ASSERT_EQUAL_INT(-1, byte_queue_append(&queue, input, sizeof(input), 2U));
    TEST_ASSERT_EQUAL_size_t(0U, byte_queue_length(&queue));
    byte_queue_clear(&queue);
}

void test_byte_queue_compacts_after_consumption(void)
{
    ByteQueue queue;
    uint8_t first[800];
    uint8_t second[800];
    memset(first, 0xA5, sizeof(first));
    memset(second, 0x5A, sizeof(second));
    byte_queue_init(&queue);
    TEST_ASSERT_EQUAL_INT(0, byte_queue_append(&queue, first, sizeof(first), 4096U));
    byte_queue_consume(&queue, 700U);
    TEST_ASSERT_EQUAL_INT(0, byte_queue_append(&queue, second, sizeof(second), 4096U));
    TEST_ASSERT_EQUAL_size_t(900U, byte_queue_length(&queue));
    TEST_ASSERT_EQUAL_MEMORY(first + 700U, byte_queue_data(&queue), 100U);
    TEST_ASSERT_EQUAL_MEMORY(second, byte_queue_data(&queue) + 100U, sizeof(second));
    byte_queue_clear(&queue);
}

void test_byte_queue_clear_resets_state(void)
{
    ByteQueue queue;
    const uint8_t input[] = {1U, 2U};
    byte_queue_init(&queue);
    TEST_ASSERT_EQUAL_INT(0, byte_queue_append(&queue, input, sizeof(input), 64U));
    byte_queue_clear(&queue);
    TEST_ASSERT_EQUAL_size_t(0U, byte_queue_length(&queue));
    TEST_ASSERT_NULL(byte_queue_data(&queue));
}

void test_join_is_allowed_before_registration(void)
{
    ChatFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_JOIN;
    frame.client_id = 5U;
    strcpy(frame.name, "Alice");
    TEST_ASSERT_TRUE(chat_rules_client_frame_allowed(&frame, 0, 0U, 0, 0U));
}

void test_join_is_not_allowed_after_registration(void)
{
    ChatFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_JOIN;
    frame.client_id = 5U;
    strcpy(frame.name, "Alice");
    TEST_ASSERT_FALSE(chat_rules_client_frame_allowed(&frame, 1, 5U, 0, 0U));
}

void test_chat_requires_matching_client_id(void)
{
    ChatFrame frame = make_chat(5U, "message");
    TEST_ASSERT_TRUE(chat_rules_client_frame_allowed(&frame, 1, 5U, 0, 0U));
    TEST_ASSERT_FALSE(chat_rules_client_frame_allowed(&frame, 1, 6U, 0, 0U));
}

void test_file_data_requires_active_transfer_and_remaining_size(void)
{
    ChatFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_FILE_DATA;
    frame.client_id = 5U;
    frame.payload_length = 10U;
    TEST_ASSERT_FALSE(chat_rules_client_frame_allowed(&frame, 1, 5U, 0, 20U));
    TEST_ASSERT_TRUE(chat_rules_client_frame_allowed(&frame, 1, 5U, 1, 20U));
    TEST_ASSERT_FALSE(chat_rules_client_frame_allowed(&frame, 1, 5U, 1, 5U));
}

void test_file_end_requires_zero_remaining_size(void)
{
    ChatFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_FILE_END;
    frame.client_id = 5U;
    TEST_ASSERT_FALSE(chat_rules_client_frame_allowed(&frame, 1, 5U, 1, 1U));
    TEST_ASSERT_TRUE(chat_rules_client_frame_allowed(&frame, 1, 5U, 1, 0U));
}


void test_heartbeat_requires_registered_client_and_matching_id(void)
{
    ChatFrame frame;

    memset(&frame, 0, sizeof(frame));
    frame.type = FRAME_HEARTBEAT;
    frame.client_id = 5U;

    TEST_ASSERT_FALSE(chat_rules_client_frame_allowed(&frame, 0, 0U, 0, 0U));
    TEST_ASSERT_TRUE(chat_rules_client_frame_allowed(&frame, 1, 5U, 0, 0U));
    TEST_ASSERT_FALSE(chat_rules_client_frame_allowed(&frame, 1, 6U, 0, 0U));
}

void test_heartbeat_is_not_forwarded_to_other_clients(void)
{
    TEST_ASSERT_FALSE(chat_rules_should_forward(FRAME_HEARTBEAT, 10U, 11U));
}


void test_heartbeat_schedule_is_not_due_early(void)
{
    TEST_ASSERT_FALSE(heartbeat_is_due(1999U, 2000U));
}

void test_heartbeat_schedule_is_due_at_deadline(void)
{
    TEST_ASSERT_TRUE(heartbeat_is_due(2000U, 2000U));
}

void test_heartbeat_timeout_is_not_expired_early(void)
{
    TEST_ASSERT_FALSE(heartbeat_is_expired(10999U, 1000U));
}

void test_heartbeat_timeout_expires_at_boundary(void)
{
    TEST_ASSERT_TRUE(heartbeat_is_expired(11000U, 1000U));
}

void test_heartbeat_timeout_rejects_time_before_last_activity(void)
{
    TEST_ASSERT_FALSE(heartbeat_is_expired(999U, 1000U));
}

void test_server_forwards_to_other_clients_only(void)
{
    TEST_ASSERT_FALSE(chat_rules_should_forward(FRAME_CHAT, 10U, 10U));
    TEST_ASSERT_TRUE(chat_rules_should_forward(FRAME_CHAT, 10U, 11U));
    TEST_ASSERT_TRUE(chat_rules_should_forward(FRAME_FILE_DATA, 10U, 12U));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_chat_frame_round_trip);
    RUN_TEST(test_heartbeat_frame_round_trip);
    RUN_TEST(test_heartbeat_rejects_payload);
    RUN_TEST(test_join_frame_round_trip);
    RUN_TEST(test_file_end_with_sender_name_round_trip);
    RUN_TEST(test_file_end_rejects_payload);
    RUN_TEST(test_binary_file_chunk_round_trip);
    RUN_TEST(test_decode_returns_incomplete_for_short_header);
    RUN_TEST(test_decode_returns_incomplete_for_short_payload);
    RUN_TEST(test_decode_rejects_invalid_magic);
    RUN_TEST(test_decode_rejects_invalid_version);
    RUN_TEST(test_decode_rejects_unknown_type);
    RUN_TEST(test_encode_rejects_empty_join_name);
    RUN_TEST(test_encode_rejects_empty_chat);
    RUN_TEST(test_encode_rejects_payload_over_limit);
    RUN_TEST(test_file_metadata_round_trip);
    RUN_TEST(test_file_metadata_supports_empty_file);
    RUN_TEST(test_file_metadata_rejects_path_traversal);
    RUN_TEST(test_file_metadata_rejects_short_data);
    RUN_TEST(test_safe_filename_accepts_regular_name);
    RUN_TEST(test_safe_filename_rejects_slashes);
    RUN_TEST(test_byte_queue_append_and_read);
    RUN_TEST(test_byte_queue_consume_preserves_remaining_data);
    RUN_TEST(test_byte_queue_obeys_size_limit);
    RUN_TEST(test_byte_queue_compacts_after_consumption);
    RUN_TEST(test_byte_queue_clear_resets_state);
    RUN_TEST(test_join_is_allowed_before_registration);
    RUN_TEST(test_join_is_not_allowed_after_registration);
    RUN_TEST(test_chat_requires_matching_client_id);
    RUN_TEST(test_file_data_requires_active_transfer_and_remaining_size);
    RUN_TEST(test_file_end_requires_zero_remaining_size);
    RUN_TEST(test_heartbeat_requires_registered_client_and_matching_id);
    RUN_TEST(test_heartbeat_is_not_forwarded_to_other_clients);
    RUN_TEST(test_heartbeat_schedule_is_not_due_early);
    RUN_TEST(test_heartbeat_schedule_is_due_at_deadline);
    RUN_TEST(test_heartbeat_timeout_is_not_expired_early);
    RUN_TEST(test_heartbeat_timeout_expires_at_boundary);
    RUN_TEST(test_heartbeat_timeout_rejects_time_before_last_activity);
    RUN_TEST(test_server_forwards_to_other_clients_only);
    return UNITY_END();
}
