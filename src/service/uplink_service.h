#ifndef UPLINK_H
#define UPLINK_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define UPLINK_LIMIT 200
#define UPLINK_RETRY_MS 2000
#define UPLINK_ATTEMPTS 3

/* All calls are on the main loop. publish borrows the packets until it returns. */
typedef int (*publish_packets_t)(const char *const *packets, size_t count, bool history, uint32_t *mid);
void uplink_service_receive(const char *text, bool online);
bool uplink_service_poll(uint64_t now, publish_packets_t publish);
bool uplink_service_acknowledge(uint32_t mid);
unsigned uplink_service_pending(void);

#endif
