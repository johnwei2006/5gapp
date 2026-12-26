#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define DOWNLINK_FRAME_CAPACITY   1000 /* Includes binary header and trailing NUL. */
#define DOWNLINK_QUEUE_LIMIT      200

bool downlink_queue_push(const unsigned char *frame, size_t length, bool priority, uint64_t *receipt);
uint64_t downlink_queue_last_receipt(void);
/* Returns wire length excluding NUL. On -1 neither dst nor the queue changes. */
int downlink_queue_pop(unsigned char *dst, int capacity);
uint32_t downlink_queue_delivered(void);
