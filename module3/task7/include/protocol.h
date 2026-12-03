#ifndef CHAT_PROTOCOL_H
#define CHAT_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define CHAT_NAME_MAX 31U
#define CHAT_MESSAGE_MAX 2048U
#define CHAT_FILE_NAME_MAX 127U
#define CHAT_FILE_CHUNK_MAX 32768U
#define CHAT_FRAME_HEADER_SIZE 20U
#define CHAT_FRAME_PAYLOAD_MAX CHAT_FILE_CHUNK_MAX
#define CHAT_FRAME_MAX_SIZE (CHAT_FRAME_HEADER_SIZE + CHAT_NAME_MAX + CHAT_FRAME_PAYLOAD_MAX)

typedef enum {
    FRAME_JOIN = 1,
    FRAME_CHAT = 2,
    FRAME_FILE_BEGIN = 3,
    FRAME_FILE_DATA = 4,
    FRAME_FILE_END = 5,
    FRAME_SYSTEM = 6,
    FRAME_LEAVE = 7,
    FRAME_USERS_REQUEST = 8,
    FRAME_USERS_LIST = 9,
    FRAME_HEARTBEAT = 10
} FrameType;

typedef struct {
    FrameType type;
    uint64_t client_id;
    char name[CHAT_NAME_MAX + 1U];
    uint32_t payload_length;
    uint8_t payload[CHAT_FRAME_PAYLOAD_MAX];
} ChatFrame;

typedef enum {
    PROTOCOL_ERROR = -1,
    PROTOCOL_INCOMPLETE = 0,
    PROTOCOL_COMPLETE = 1
} ProtocolResult;

int protocol_encode(const ChatFrame *frame, uint8_t *buffer, size_t capacity, size_t *written);
ProtocolResult protocol_decode(const uint8_t *buffer, size_t length,
                               ChatFrame *frame, size_t *consumed);

#endif
