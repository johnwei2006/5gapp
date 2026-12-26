#pragma once
#include "src/interface/firmware_request.h"
bool platform_session_start(void);
bool platform_session_poll(uint64_t now_ms);
bool platform_session_online(void);
int platform_session_publish(const char *const *packets, size_t count, bool history, uint32_t *message_id);
void platform_session_receive(size_t subscription, const char *text);
void platform_session_report(const char *identifier, const char *version, uint8_t type,
                             firmware_status_t status, const uint8_t *node_id, double progress);
uint32_t platform_session_confirmed(void);
