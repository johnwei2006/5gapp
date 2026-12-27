#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* All calls are on the main loop. publish borrows the packets until it returns. */
typedef int (*publish_packets_t)(const char *const *packets, size_t count, bool history, uint32_t *message_id);
