/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetCtxJsonHandler.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-2-29     XuHaiChun      the first version
 * 2021-4-26     XuZhenXing     Cleanup for codes
 * 2021-5-25     XuZhenXing     Update NetCtxJsonHandle_Init function
 * 2021-6-18     XuHaiChun      Add Otaa funciton
 * 2023-12-27    XuHaiChun      Add Heartbeat function
 * 2023-1-12     XuHaiChun      Modify Heartbeat send period
 */
#include "platform_message_codec.h"
#include "Util/json.h"
#include "parson.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define T_KEEPALIVE  "keepalive"
#define T_HISTORY_UPLINK  "hisuplink"
#define T_FAULT     "fault"
#define T_RESP      "resp"
#define T_CMD       "cmd"
#define T_MID       "mid"
#define T_ID        "id"
#define T_CODE      "code"
#define T_WILL      "will"
#define T_OTA       "otanotify"
#define T_OTA_P     "otaPost"
#define T_STATUS    "status"
#define T_TYPE      "type"
#define T_VER       "version"
#define T_NDID      "ndId"
#define T_PERCENT   "percent"
#define T_GRSSI     "grssi"
//LORA
#define T_TXPK      "txpk"
#define T_RXPK      "rxpk"

#define T_UPLINK "uplink"

static char topics[PLATFORM_TOPIC_COUNT][128];

bool platform_topics_initialize(const char *project, const char *gateway)
{
    static const unsigned codes[] = {
        [PLATFORM_ACKNOWLEDGEMENT] = 15, [PLATFORM_CONTROL] = 18, [PLATFORM_DOWNLINK] = 17,
        [PLATFORM_GATEWAY_UPGRADE] = 14, [PLATFORM_NODE_UPGRADE] = 13, [PLATFORM_REBOOT] = 21,
        [PLATFORM_HEARTBEAT_ACKNOWLEDGEMENT] = 22, [PLATFORM_UPLINK] = 67,
        [PLATFORM_HISTORY] = 70, [PLATFORM_RESPONSE] = 65, [PLATFORM_HEARTBEAT] = 72,
        [PLATFORM_STATUS] = 69, [PLATFORM_GATEWAY_PROGRESS] = 64, [PLATFORM_NODE_PROGRESS] = 63
    };
    for (size_t index = 0; index < PLATFORM_TOPIC_COUNT; ++index) {
        int length = snprintf(topics[index], sizeof(topics[index]), "kebai/v301/%s/%s/%s/%u",
                              index < PLATFORM_SUBSCRIPTION_COUNT ? "cp" : "uc",
                              project, gateway, codes[index]);
        if (length < 0 || (size_t)length >= sizeof(topics[index])) {
            return false;
        }
    }
    return true;
}

const char *platform_topic_name(platform_topic_t topic)
{
    return topics[topic];
}

static char *serialize(json_item_t *item)
{
    int length = item ? json_item_eval_parse_text_len(item) : 0;
    char *text = length > 0 ? malloc((size_t)length + 1) : NULL;
    if (text) {
        json_item_parse_to_text(item, text);
    }
    json_item_destroy(item);
    return text;
}

static json_item_t *envelope(const char *cmd, const char *mid)
{
    json_item_t *json = json_item_create(JSON_OBJECT, NULL);
    if (cmd) {
        json_item_add_subitem(json, J_CREATE_S(T_CMD, cmd));
    }
    json_item_add_subitem(json, J_CREATE_S(T_MID, mid));
    return json;
}

static json_item_t *numbered_message(const char *command, uint32_t message_id)
{
    char identifier[16];
    snprintf(identifier, sizeof(identifier), "%u", message_id);
    return envelope(command, identifier);
}

char *platform_encode_heartbeat(uint32_t message_id)
{
    return serialize(numbered_message(T_KEEPALIVE, message_id));
}

char *platform_encode_uplink(const char *const *packets, size_t count, bool history, uint32_t message_id)
{
    json_item_t *array = json_item_create(JSON_ARRAY, "rxpk");
    if (!array) {
        return NULL;
    }
    for (size_t index = 0; index < count; ++index) {
        json_item_t *packet = json_item_parse_from_text(packets[index]);
        if (!packet || packet->type != JSON_OBJECT) {
            json_item_destroy(packet);
            json_item_destroy(array);
            return NULL;
        }
        json_item_add_subitem(array, packet);
    }
    json_item_t *message = numbered_message(history ? T_HISTORY_UPLINK : T_UPLINK, message_id);
    json_item_add_subitem(message, array);
    return serialize(message);
}

char *platform_encode_response(const char *mid, bool reboot)
{
    json_item_t *json = envelope(reboot ? NULL : T_RESP, mid);
    if (reboot) {
        json_item_add_subitem(json, J_CREATE_S(T_STATUS, "1"));
        json_item_add_subitem(json, J_CREATE_S(T_GRSSI, "28"));
    }
    return serialize(json);
}

char *platform_encode_status(const char *status, const char *timestamp, const char *imei,
                             const char *iccid, unsigned group, const char *version)
{
    char buf[128] = {0};
    snprintf(buf, sizeof(buf), "%d", rand());
    json_item_t *json = json_item_create(JSON_OBJECT, NULL);
    json_item_add_subitem(json, J_CREATE_S(T_CMD, T_WILL));
    json_item_add_subitem(json, J_CREATE_S(T_MID, buf));
    json_item_add_subitem(json, J_CREATE_S("time", timestamp));
    if (*imei) {
        json_item_add_subitem(json, J_CREATE_S("imei", imei));
    }
    if (*iccid) {
        json_item_add_subitem(json, J_CREATE_S("iccid", iccid));
    }
    json_item_add_subitem(json, J_CREATE_S("kbp_v", "0.0.0.1"));
    json_item_add_subitem(json, J_CREATE_I("freqgroup", group));
    if (version[0]) {
        json_item_add_subitem(json, J_CREATE_S("version", version));
    }
    json_item_add_subitem(json, J_CREATE_S("status", status));
    return serialize(json);
}

char *platform_encode_progress(const char *identifier, const char *version, uint8_t type,
                               firmware_status_t status, const uint8_t *node_id, double progress)
{
    bool gateway = type == OTA_TYPE_GW_APP;
    const char *code;
    switch (status) {
    case OTA_STATUS_DOWNLOADING_FAILURE: code = DOWNLOAD_PKT_FAILURE; break;
    case OTA_STATUS_DOWNLOAD_SUCCESS: code = DOWNLOAD_PACKET_SUCCESS; break;
    case OTA_STATUS_UPGRADE_SUCCESS: code = DOWNLOAD_OTAA_UPDATE_SUCCESS; break;
    case OTA_STATUS_UPGRADE_BUSY: code = DOWNLOAD_OTAA_BUSY; break;
    default: code = DOWNLOAD_OTAA_UPDATE_FAILURE; break;
    }
    json_item_t *json = json_item_create(JSON_OBJECT, NULL);
    json_item_add_subitem(json, J_CREATE_S(T_CMD, T_OTA_P));
    json_item_add_subitem(json, J_CREATE_I(T_TYPE, type));
    json_item_add_subitem(json, J_CREATE_S(T_STATUS, code));
    json_item_add_subitem(json, J_CREATE_S(gateway ? T_MID : T_ID, identifier));
    json_item_add_subitem(json, J_CREATE_S(T_VER, version));
    if (node_id) {
        const uint8_t *id = node_id;
        char hex[9];
        snprintf(hex, sizeof(hex), "%02x%02x%02x%02x", id[0], id[1], id[2], id[3]);
        json_item_add_subitem(json, J_CREATE_S(T_NDID, hex));
    }
    if (node_id || status == OTA_STATUS_UPGRADE_SUCCESS) {
        char percent[16];
        progress = status == OTA_STATUS_UPGRADE_SUCCESS ? 100.0 : progress;
        snprintf(percent, sizeof(percent), "%.2f", progress);
        json_item_add_subitem(json, J_CREATE_S(T_PERCENT, percent));
    }
    return serialize(json);
}

static bool decode_upgrade(JSON_Object *obj, bool node, platform_event_t *event)
{
    firmware_request_t ota = {0};
    const char *version = json_object_get_string(obj, T_VER);
    const char *url = json_object_get_string(obj, "url");
    const char *id = json_object_get_string(obj, T_ID);
    const char *md5 = json_object_get_string(obj, "md5");
    const char *transport = json_object_get_string(obj, "sendtype");
    double type = json_object_get_number(obj, T_TYPE);
    if (!version || !*version || strlen(version) >= sizeof(ota.version) ||
        !url || !*url || !id || !*id || !md5 || strlen(md5) != 32 ||
        !transport || strcmp(transport, "http") ||
        json_value_get_type(json_object_get_value(obj, T_TYPE)) != JSONNumber ||
        (node ? !IS_UPDATE_NODE_TYPE(type) : type != OTA_TYPE_GW_APP)) {
        return false;
    }
    ota.type = (firmware_type_t)type;
    strcpy(ota.version, version);
    ota.firmware.md5 = md5;
    ota.firmware.url = url;
    ota.firmware.mid = id;

    if (node) {
        JSON_Array *ids = json_object_get_array(obj, "ndIds");
        size_t count = json_array_get_count(ids);
        if (!count || count > UINT8_MAX || strlen(version) != 12 ||
            strspn(version, "0123456789") != 12) {
            return false;
        }
        for (size_t i = 0; i < count; ++i) {
            ota.node_ids[i] = json_array_get_string(ids, i);
            const char *addr = json_array_get_string(ids, i);
            if (!addr || strlen(addr) != 8 || strspn(addr, "0123456789abcdefABCDEF") != 8) {
                return false;
            }
        }
        ota.node_count = count;
    }
    event->identifier = id;
    event->data.upgrade = ota;
    return true;
}

static void decode_object(platform_topic_t topic, JSON_Object *obj,
                          void (*handle)(const platform_event_t *))
{
    platform_event_t event = {.topic = topic};
    if (topic == PLATFORM_NODE_UPGRADE || topic == PLATFORM_GATEWAY_UPGRADE) {
        if (decode_upgrade(obj, topic == PLATFORM_NODE_UPGRADE, &event)) {
            handle(&event);
        }
        return;
    }
    const char *id = json_object_get_string(obj, T_MID);
    char numeric[16];
    if (json_value_get_type(json_object_get_value(obj, T_MID)) == JSONNumber) {
        double value = json_object_get_number(obj, T_MID);
        if (!(value >= 0 && value <= UINT32_MAX && value == trunc(value))) {
            return;
        }
        snprintf(numeric, sizeof(numeric), "%u", (uint32_t)value);
        id = numeric;
    }
    if (!id || !*id) {
        return;
    }
    event.identifier = id;
    char packet[1000];
    if (topic == PLATFORM_ACKNOWLEDGEMENT || topic == PLATFORM_HEARTBEAT_ACKNOWLEDGEMENT) {
        if (strlen(id) > 10 || id[strspn(id, "0123456789")] || strtoull(id, NULL, 10) > UINT32_MAX) {
            return;
        }
        event.data.message_id = (uint32_t)strtoull(id, NULL, 10);
    } else if (topic == PLATFORM_CONTROL || topic == PLATFORM_DOWNLINK) {
        JSON_Value *value = json_object_get_value(obj, T_TXPK);
        if (!json_value_get_object(value) ||
            json_serialize_to_buffer(value, packet, sizeof(packet)) != JSONSuccess) {
            return;
        }
        event.data.downlink = packet;
    }
    handle(&event);
}

void platform_decode_message(size_t subscription, const char *text,
                             void (*handle)(const platform_event_t *))
{
    if (subscription >= PLATFORM_SUBSCRIPTION_COUNT || !text || !handle) {
        return;
    }
    JSON_Value *root = json_parse_string(text);
    JSON_Object *object = json_value_get_object(root);
    if (object) {
        decode_object((platform_topic_t)subscription, object, handle);
    } else {
        fprintf(stderr, "Invalid platform message\n");
    }
    json_value_free(root);
}
