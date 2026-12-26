/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-3-3     XuHaiChun       the first version
 * 2021-4-23    XuZhenXing      Cleanup for codes
 * 2023-12-28   XuHaiChun       Modify downlink list and actwave control priority
 * 2024-01-08   XuHaiChun       Modify common list
 */
#include "downlink_queue.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

typedef struct downlink_frame_t {
    struct downlink_frame_t *next;
    size_t length;
    uint64_t receipt;
    unsigned char data[];
} downlink_frame_t;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static downlink_frame_t *first, *last;
static size_t queued;
static uint32_t delivered;
static uint64_t issued, handed_off;

uint64_t downlink_queue_last_receipt(void)
{
    pthread_mutex_lock(&lock);
    uint64_t id = handed_off;
    pthread_mutex_unlock(&lock);
    return id;
}

bool downlink_queue_push(const unsigned char *frame, size_t length, bool priority, uint64_t *receipt)
{
    if (!frame || !length || length >= DOWNLINK_FRAME_CAPACITY) {
        return false;
    }
    downlink_frame_t *packet = malloc(sizeof(*packet) + length + 1);
    if (!packet) {
        return false;
    }
    packet->length = length;
    packet->next = NULL;
    memcpy(packet->data, frame, length);
    packet->data[length] = '\0';

    pthread_mutex_lock(&lock);
    if (queued >= DOWNLINK_QUEUE_LIMIT) {
        pthread_mutex_unlock(&lock);
        free(packet);
        return false;
    }
    packet->receipt = 0;
    if (receipt) {
        *receipt = packet->receipt = ++issued;
    }
    /* Preserve legacy ordering: newest control first, normal packets FIFO. */
    if (!first) {
        first = last = packet;
    } else if (priority) {
        packet->next = first;
        first = packet;
    } else {
        last->next = packet;
        last = packet;
    }
    ++queued;
    pthread_mutex_unlock(&lock);
    return true;
}

int downlink_queue_pop(unsigned char *destination, int capacity)
{
    if (!destination || capacity <= 0) {
        return -1;
    }
    pthread_mutex_lock(&lock);
    downlink_frame_t *packet = first;
    if (!packet || packet->length >= (size_t)capacity) {
        pthread_mutex_unlock(&lock);
        return -1;
    }
    first = packet->next;
    if (!first) {
        last = NULL;
    }
    --queued;
    ++delivered;
    if (packet->receipt) {
        handed_off = packet->receipt;
    }
    pthread_mutex_unlock(&lock);

    int n = (int)packet->length;
    memcpy(destination, packet->data, packet->length + 1);
    free(packet);
    return n;
}

uint32_t downlink_queue_delivered(void)
{
    pthread_mutex_lock(&lock);
    uint32_t count = delivered;
    pthread_mutex_unlock(&lock);
    return count;
}
