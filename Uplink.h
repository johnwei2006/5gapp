#ifndef UPLINK_H
#define UPLINK_H

#include <stdbool.h>
#include <stdint.h>
#include "Util/json.h"

#define UPLINK_LIMIT 200
#define UPLINK_RETRY_MS 2000
#define UPLINK_ATTEMPTS 3

/* All calls are on the main loop. publish owns the array even on failure. */
typedef int (*PublishPackets)(json_item_t *array, bool history, uint32_t *mid);
void UplinkInsert(const char *text, bool online);
bool UplinkPoll(uint64_t now, PublishPackets publish);
bool UplinkAcknowledge(uint32_t mid);
unsigned UplinkPending(void);

#endif
