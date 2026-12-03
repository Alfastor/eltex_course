#include "protocol.h"

#include <string.h>

static const uint8_t MAGIC[4] = {'T', 'C', 'H', 'T'};
static const uint8_t VERSION = 1U;

static int valid_type(FrameType type)
{
    return type >= FRAME_JOIN && type <= FRAME_HEARTBEAT;
}

static int validate_frame(const ChatFrame *frame, size_t name_length)
{
    if (frame == NULL || !valid_type(frame->type) ||
        name_length > CHAT_NAME_MAX || frame->payload_length > CHAT_FRAME_PAYLOAD_MAX) {
        return -1;
    }

    switch (frame->type) {
        case FRAME_JOIN:
            return name_length > 0U && frame->payload_length == 0U ? 0 : -1;
        case FRAME_CHAT:
            return frame->payload_length > 0U &&
                   frame->payload_length <= CHAT_MESSAGE_MAX ? 0 : -1;
        case FRAME_FILE_BEGIN:
            return frame->payload_length >= 9U &&
                   frame->payload_length <= 8U + CHAT_FILE_NAME_MAX ? 0 : -1;
        case FRAME_FILE_DATA:
            return frame->payload_length > 0U ? 0 : -1;
        case FRAME_FILE_END:
            return frame->payload_length == 0U ? 0 : -1;
        case FRAME_LEAVE:
        case FRAME_USERS_REQUEST:
        case FRAME_HEARTBEAT:
            return name_length == 0U && frame->payload_length == 0U ? 0 : -1;
        case FRAME_SYSTEM:
        case FRAME_USERS_LIST:
            return name_length == 0U && frame->payload_length > 0U &&
                   frame->payload_length <= CHAT_MESSAGE_MAX ? 0 : -1;
        default:
            return -1;
    }
}

int protocol_encode(const ChatFrame *frame, uint8_t *buffer, size_t capacity, size_t *written)
{
    size_t name_length;
    size_t total_length;
    size_t i;

    if (frame == NULL || buffer == NULL || written == NULL) {
        return -1;
    }

    name_length = strnlen(frame->name, CHAT_NAME_MAX + 1U);
    if (validate_frame(frame, name_length) != 0) {
        return -1;
    }

    total_length = CHAT_FRAME_HEADER_SIZE + name_length + frame->payload_length;
    if (capacity < total_length) {
        return -1;
    }

    memcpy(buffer, MAGIC, sizeof(MAGIC));
    buffer[4] = VERSION;
    buffer[5] = (uint8_t)frame->type;
    buffer[6] = (uint8_t)name_length;
    buffer[7] = 0U;

    for (i = 0; i < 8U; ++i) {
        buffer[8U + i] = (uint8_t)(frame->client_id >> (56U - (unsigned int)(8U * i)));
    }

    buffer[16] = (uint8_t)(frame->payload_length >> 24U);
    buffer[17] = (uint8_t)(frame->payload_length >> 16U);
    buffer[18] = (uint8_t)(frame->payload_length >> 8U);
    buffer[19] = (uint8_t)frame->payload_length;

    if (name_length > 0U) {
        memcpy(buffer + CHAT_FRAME_HEADER_SIZE, frame->name, name_length);
    }
    if (frame->payload_length > 0U) {
        memcpy(buffer + CHAT_FRAME_HEADER_SIZE + name_length,
               frame->payload, frame->payload_length);
    }

    *written = total_length;
    return 0;
}

ProtocolResult protocol_decode(const uint8_t *buffer, size_t length,
                               ChatFrame *frame, size_t *consumed)
{
    size_t name_length;
    uint32_t payload_length;
    size_t total_length;
    size_t i;

    if (buffer == NULL || frame == NULL || consumed == NULL) {
        return PROTOCOL_ERROR;
    }
    if (length < CHAT_FRAME_HEADER_SIZE) {
        return PROTOCOL_INCOMPLETE;
    }
    if (memcmp(buffer, MAGIC, sizeof(MAGIC)) != 0 || buffer[4] != VERSION ||
        buffer[7] != 0U || !valid_type((FrameType)buffer[5])) {
        return PROTOCOL_ERROR;
    }

    name_length = buffer[6];
    payload_length = ((uint32_t)buffer[16] << 24U) |
                     ((uint32_t)buffer[17] << 16U) |
                     ((uint32_t)buffer[18] << 8U) |
                     (uint32_t)buffer[19];

    if (name_length > CHAT_NAME_MAX || payload_length > CHAT_FRAME_PAYLOAD_MAX) {
        return PROTOCOL_ERROR;
    }

    total_length = CHAT_FRAME_HEADER_SIZE + name_length + (size_t)payload_length;
    if (length < total_length) {
        return PROTOCOL_INCOMPLETE;
    }

    memset(frame, 0, sizeof(*frame));
    frame->type = (FrameType)buffer[5];
    for (i = 0; i < 8U; ++i) {
        frame->client_id = (frame->client_id << 8U) | buffer[8U + i];
    }
    if (name_length > 0U) {
        memcpy(frame->name, buffer + CHAT_FRAME_HEADER_SIZE, name_length);
    }
    frame->name[name_length] = '\0';
    frame->payload_length = payload_length;
    if (payload_length > 0U) {
        memcpy(frame->payload, buffer + CHAT_FRAME_HEADER_SIZE + name_length,
               payload_length);
    }

    if (validate_frame(frame, name_length) != 0) {
        return PROTOCOL_ERROR;
    }

    *consumed = total_length;
    return PROTOCOL_COMPLETE;
}
