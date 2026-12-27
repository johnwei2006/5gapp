#pragma once
#include "src/interface/packet_batch.h"
bool history_service_start(void);
void history_service_poll(uint64_t now_ms, publish_packets_t publish);
bool history_service_archive(const char *identifier, const char *message);
