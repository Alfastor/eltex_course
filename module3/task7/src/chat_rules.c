#include "chat_rules.h"

#include <string.h>

int chat_rules_client_frame_allowed(const ChatFrame *frame, int joined,
                                    uint64_t client_id, int file_active,
                                    uint64_t file_remaining)
{
    if (frame == NULL) {
        return 0;
    }

    if (!joined) {
        return frame->type == FRAME_JOIN && frame->client_id != 0U &&
               frame->name[0] != '\0' && frame->payload_length == 0U;
    }

    if (frame->client_id != client_id || frame->name[0] != '\0') {
        return 0;
    }

    switch (frame->type) {
        case FRAME_CHAT:
        case FRAME_USERS_REQUEST:
        case FRAME_LEAVE:
            return frame->payload_length <= CHAT_MESSAGE_MAX;
        case FRAME_HEARTBEAT:
            return frame->payload_length == 0U;
        case FRAME_FILE_BEGIN:
            return !file_active && frame->payload_length >= 9U;
        case FRAME_FILE_DATA:
            return file_active && frame->payload_length > 0U &&
                   (uint64_t)frame->payload_length <= file_remaining;
        case FRAME_FILE_END:
            return file_active && file_remaining == 0U &&
                   frame->payload_length == 0U;
        default:
            return 0;
    }
}

int chat_rules_should_forward(FrameType type, uint64_t sender_id,
                              uint64_t recipient_id)
{
    if (type == FRAME_HEARTBEAT) {
        return 0;
    }
    return sender_id != recipient_id;
}
