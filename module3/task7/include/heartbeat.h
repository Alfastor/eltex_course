#ifndef CHAT_HEARTBEAT_H
#define CHAT_HEARTBEAT_H

#include <stdint.h>

#define CHAT_HEARTBEAT_INTERVAL_MS UINT64_C(2000)
#define CHAT_HEARTBEAT_TIMEOUT_MS UINT64_C(10000)

int heartbeat_is_due(uint64_t now_ms, uint64_t deadline_ms);
int heartbeat_is_expired(uint64_t now_ms, uint64_t last_activity_ms);

#endif
