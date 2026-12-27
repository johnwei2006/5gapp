#pragma once
#include "src/interface/packet_batch.h"

#define UPLINK_LIMIT 200
#define UPLINK_RETRY_MS 2000
#define UPLINK_ATTEMPTS 3

void uplink_service_receive(const char *text, bool online);
bool uplink_service_poll(uint64_t now, publish_packets_t publish);
bool uplink_service_acknowledge(uint32_t message_id);
unsigned uplink_service_pending(void);
