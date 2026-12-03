#include "heartbeat.h"

int heartbeat_is_due(uint64_t now_ms, uint64_t deadline_ms)
{
    return now_ms >= deadline_ms;
}

int heartbeat_is_expired(uint64_t now_ms, uint64_t last_activity_ms)
{
    return now_ms >= last_activity_ms &&
           now_ms - last_activity_ms >= CHAT_HEARTBEAT_TIMEOUT_MS;
}
