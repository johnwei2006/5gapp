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
#include "CSLora.h"
#include "base64.h"
#include "parson.h"
#include "userOptions.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ACTWAVE_PREAMBLE 8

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

bool CSLoraLPFAddTxpk(const char *str)
{
    return CSLoraEnqueueTracked(str, NULL);
}

uint64_t CSLoraLastReceipt(void)
{
    pthread_mutex_lock(&lock);
    uint64_t id = handed_off;
    pthread_mutex_unlock(&lock);
    return id;
}

bool CSLoraEnqueueTracked(const char *str, uint64_t *receipt)
{
    static const unsigned char prefix[] = {2, 0, 0, 3, '{', '"', 't', 'x', 'p', 'k', '"', ':'};
    if (!str) {
        return false;
    }
    size_t n = strnlen(str, CS_DOWNLINK_CAPACITY);
    size_t length = sizeof(prefix) + n + 1;
    if (length >= CS_DOWNLINK_CAPACITY) {
        return false;
    }

    JSON_Value *root = json_parse_string(str);
    JSON_Object *obj = json_value_get_object(root);
    if (!obj) {
        json_value_free(root);
        return false;
    }
    bool priority = EN_ACT_PRIORITY && json_object_get_number(obj, "prea") == ACTWAVE_PREAMBLE;
    json_value_free(root);

    Packet *pkt = malloc(sizeof(*pkt) + length + 1);
    if (!pkt) {
        return false;
    }
    pkt->length = length;
    pkt->next = NULL;
    memcpy(pkt->data, prefix, sizeof(prefix));
    memcpy(pkt->data + sizeof(prefix), str, n);
    pkt->data[length - 1] = '}';
    pkt->data[length] = '\0';

    pthread_mutex_lock(&lock);
    if (queued >= CS_DOWNLINK_LIMIT) {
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

int CSLoraLPFRecv(unsigned char *dst, int capacity)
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

uint32_t CSLoraDownCount(void)
{
    pthread_mutex_lock(&lock);
    uint32_t count = delivered;
    pthread_mutex_unlock(&lock);
    return count;
}

uint8_t CSLoraMessageType(const char *msg)
{
    JSON_Value *root = msg ? json_parse_string(msg) : NULL;
    const char *data = json_object_get_string(json_value_get_object(root), "data");
    uint8_t type = WAVE_MESSAGE_INVAILD;
    if (data) {
        uint8_t payload[256];
        size_t n = strlen(data);
        size_t body = strspn(data, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/");
        if (n <= 344 && (body == n || (n % 4 == 0 && n - body <= 2 &&
                                      strspn(data + body, "=") == n - body)) &&
            b64_to_bin(data, (int)n, payload, sizeof(payload)) >= 11 &&
            payload[0] == WAVE_MESSAGE_UNCONFIRM && !(payload[10] & 0x20)) {
            type = WAVE_MESSAGE_UNCONFIRM;
        }
    }
    json_value_free(root);
    return type;
}
