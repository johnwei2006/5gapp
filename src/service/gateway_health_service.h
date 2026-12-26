#pragma once
#include <stdbool.h>
#include <stdint.h>

void gateway_health_radio_activity(void);
void gateway_health_poll(uint64_t now_ms, bool online, uint32_t sent, uint32_t confirmed);
void gateway_health_request_reboot(void);
