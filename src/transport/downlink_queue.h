#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "src/interface/radio_frame.h"
#define DOWNLINK_QUEUE_LIMIT      200

bool downlink_queue_push(const unsigned char *frame, size_t length, bool priority, uint64_t *receipt);
uint64_t downlink_queue_last_receipt(void);
/* Returns wire length excluding NUL. On -1 neither destination nor the queue changes. */
int downlink_queue_pop(unsigned char *destination, int capacity);
uint32_t downlink_queue_delivered(void);
