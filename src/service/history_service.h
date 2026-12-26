#pragma once
#include "Uplink.h"
bool history_service_start(void);
void history_service_poll(uint64_t now_ms, PublishPackets publish);
bool history_service_archive(const char *identifier, const char *message);
