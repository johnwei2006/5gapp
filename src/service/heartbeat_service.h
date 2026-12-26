#pragma once
#include <stdbool.h>
#include <stdint.h>

void heartbeat_service_initialize(uint64_t now_ms, uint32_t interval_seconds);
bool heartbeat_service_poll(uint64_t now_ms, int (*send)(uint32_t *message_id));
bool heartbeat_service_acknowledge(uint32_t message_id);
