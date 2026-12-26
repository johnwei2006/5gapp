#pragma once
#include <stdbool.h>
#include <stdint.h>
bool downlink_service_enqueue(const char *packet);
bool downlink_service_enqueue_tracked(const char *packet, uint64_t *receipt);
