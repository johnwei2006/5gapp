#pragma once
#include "src/interface/firmware_request.h"

typedef void (*firmware_report_t)(const char *identifier, const char *version, uint8_t type,
                                   firmware_status_t status, const uint8_t *node_id, double progress);
bool firmware_upgrade_initialize(firmware_report_t report);
bool firmware_upgrade_start(const firmware_request_t *request);
bool firmware_upgrade_receive_reply(uint8_t *payload, uint16_t length);
bool firmware_upgrade_busy(void);
