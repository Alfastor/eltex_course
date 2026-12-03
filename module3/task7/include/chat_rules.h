#ifndef CHAT_RULES_H
#define CHAT_RULES_H

#include "protocol.h"

int chat_rules_client_frame_allowed(const ChatFrame *frame, int joined,
                                    uint64_t client_id, int file_active,
                                    uint64_t file_remaining);
int chat_rules_should_forward(FrameType type, uint64_t sender_id,
                              uint64_t recipient_id);

#endif
