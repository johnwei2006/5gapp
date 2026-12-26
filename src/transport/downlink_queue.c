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

typedef struct Packet {
    struct Packet *next;
    size_t length;
    uint64_t receipt;
    unsigned char data[];
} Packet;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Packet *first, *last;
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
    Packet *pkt = malloc(sizeof(*pkt) + length + 1);
    if (!pkt) {
        return false;
    }
    pkt->length = length;
    pkt->next = NULL;
    memcpy(pkt->data, frame, length);
    pkt->data[length] = '\0';

    pthread_mutex_lock(&lock);
    if (queued >= DOWNLINK_QUEUE_LIMIT) {
        pthread_mutex_unlock(&lock);
        free(pkt);
        return false;
    }
    pkt->receipt = 0;
    if (receipt) {
        *receipt = pkt->receipt = ++issued;
    }
    /* Preserve legacy ordering: newest control first, normal packets FIFO. */
    if (!first) {
        first = last = pkt;
    } else if (priority) {
        pkt->next = first;
        first = pkt;
    } else {
        last->next = pkt;
        last = pkt;
    }
    ++queued;
    pthread_mutex_unlock(&lock);
    return true;
}

int downlink_queue_pop(unsigned char *dst, int capacity)
{
    if (!dst || capacity <= 0) {
        return -1;
    }
    pthread_mutex_lock(&lock);
    Packet *pkt = first;
    if (!pkt || pkt->length >= (size_t)capacity) {
        pthread_mutex_unlock(&lock);
        return -1;
    }
    first = pkt->next;
    if (!first) {
        last = NULL;
    }
    --queued;
    ++delivered;
    if (pkt->receipt) {
        handed_off = pkt->receipt;
    }
    pthread_mutex_unlock(&lock);

    int n = (int)pkt->length;
    memcpy(dst, pkt->data, pkt->length + 1);
    free(pkt);
    return n;
}

uint32_t downlink_queue_delivered(void)
{
    pthread_mutex_lock(&lock);
    uint32_t count = delivered;
    pthread_mutex_unlock(&lock);
    return count;
}
