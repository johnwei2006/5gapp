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
#include "NetCtxPri.h"
#include "NetCtxPublic.h"

#define WAIT_TIMEOUT_MS 8000
#define HEARTBEAT_FAILURE_LIMIT 3

/* MQTT callbacks and task polling share this list. Never call application
 * handlers or the MQTT client while holding the list mutex. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static const char *destination(const MqttState *m, uint8_t type)
{
    switch (type) {
    case WAIT_RESP_UPLINK: return m->topic_gw_msg_uplink;
    case WAIT_RESP_FAULT: return m->topic_gw_fault_uplink;
    case GW_UNCONFIRM_RESP: return m->topic_gw_msg_resp;
    case GW_ONLINE_MSG: return m->topic_gw_msg_will;
    case GW_UNCONFIRM_OTA_RESP: return m->topic_gw_msg_ota_resp;
    case GW_UNCONFIRM_NODE_OTA_RESP: return m->topic_gw_msg_node_ota_resp;
    case GW_UNCONFIRM_REBOOT_RESP: return m->topic_gw_msg_reboot_resp;
    case GW_UNCONFIRM_HISTORY_UPLINK: return m->topic_gw_msg_history_uplink;
    case GW_CONFIRM_HEARTBEAT_UPLINK: return m->topic_gw_msg_heartbeat_uplink;
    default: return NULL;
    }
}

int NetCtxJHSendJson(netCtx_t *ctx, json_item_t *item, uint8_t type,
                     uint8_t retained, uint8_t qos, bool freeJson)
{
    MqttState *mqtt = &ctx->pri->MqttItem_t;
    const char *topic = destination(mqtt, type);
    int length = item ? json_item_eval_parse_text_len(item) : 0;
    char *text = topic && length > 0 ? malloc((size_t)length + 1) : NULL;
    if (text) {
        json_item_parse_to_text(item, text);
    }
    if (freeJson) {
        json_item_destroy(item);
    }
    if (!text) {
        return -1;
    }

    MQTTAsync_message message = MQTTAsync_message_initializer;
    message.payload = text;
    message.payloadlen = length;
    message.qos = qos;
    message.retained = retained;
    int rc = MQTTAsync_sendMessage(mqtt->Client, topic, &message, NULL);
    free(text);
    if (rc != MQTTASYNC_SUCCESS) {
        LOGERR("MQTT publish failed: type=%u rc=%d", type, rc);
    }
    return rc;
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

static uint8_t take_pending(netCtxPri_t *pri, uint32_t mid)
{
    uint8_t type = WAIT_RESP_MSG_NONE;
    pthread_mutex_lock(&lock);
    WaitRespMsg_t *msg;
    CUListForeach(&pri->waitRespMsgList, msg) {
        if (msg->mid == mid) {
            type = msg->msgType;
            CUListDel(msg);
            free(msg);
            break;
        }
    }
    pthread_mutex_unlock(&lock);
    return type;
}

int NetCtxJsonSendUplink(netCtx_t *ctx, json_item_t *array, const char *cmd, uint32_t *out)
{
    netCtxPri_t *pri = ctx->pri;
    uint32_t mid = pri->mid++; /* Sole producer: main loop. */
    char id[16];
    snprintf(id, sizeof(id), "%u", mid);
    json_item_t *json = envelope(cmd, id);
    if (array) {
        json_item_add_subitem(json, array);
    }
    if (strcmp(cmd, T_HISTORY_UPLINK) == 0) {
        return NetCtxJHSendJson(ctx, json, GW_UNCONFIRM_HISTORY_UPLINK, 0, 1, true);
    }
    uint8_t type = WAIT_RESP_UPLINK;
    if (strcmp(cmd, T_KEEPALIVE) == 0) {
        type = GW_CONFIRM_HEARTBEAT_UPLINK;
    } else if (strcmp(cmd, T_FAULT) == 0) {
        type = WAIT_RESP_FAULT;
    }
    WaitRespMsg_t *pending = malloc(sizeof(*pending));
    if (!pending) {
        json_item_destroy(json);
        return -1;
    }
    pending->mid = mid;
    pending->msgType = type;
    pending->time = CUTickMS();
    pthread_mutex_lock(&lock);
    CUListAdd(&pri->waitRespMsgList, pending);
    pthread_mutex_unlock(&lock);

    int rc = NetCtxJHSendJson(ctx, json, type, 0, 0, true);
    if (rc != MQTTASYNC_SUCCESS) {
        take_pending(pri, mid);
    } else if (out) {
        *out = mid;
    }
    return rc;
}

int platform_publish_packets(netCtx_t *ctx, const char *const *packets, size_t count,
                             bool history, uint32_t *mid)
{
    json_item_t *array = json_item_create(JSON_ARRAY, "rxpk");
    if (!array) {
        return -1;
    }
    for (size_t index = 0; index < count; ++index) {
        json_item_t *packet = json_item_parse_from_text(packets[index]);
        if (!packet || packet->type != JSON_OBJECT) {
            json_item_destroy(packet);
            json_item_destroy(array);
            return -1;
        }
        json_item_add_subitem(array, packet);
    }
    return NetCtxJsonSendUplink(ctx, array, history ? T_HISTORY_UPLINK : T_UPLINK, mid);
}

static void response(netCtx_t *ctx, const char *id)
{
    if (!id || !*id || strlen(id) > 10 || id[strspn(id, "0123456789")]) {
        return;
    }
    unsigned long long n = strtoull(id, NULL, 10);
    if (n > UINT32_MAX) {
        return;
    }
    uint32_t mid = (uint32_t)n;
    uint8_t type = take_pending(ctx->pri, mid);
    if (type == WAIT_RESP_UPLINK && ctx->pri->eventHandler) {
        ctx->pri->eventHandler(ctx, EVENT_RECV_UPLINK_RESP, &mid);
    } else if (type == GW_CONFIRM_HEARTBEAT_UPLINK) {
        pthread_mutex_lock(&lock);
        ctx->pri->waitHbRespFailCount = 0;
        pthread_mutex_unlock(&lock);
    }
}

static void reply(netCtx_t *ctx, const char *mid, bool reboot)
{
    json_item_t *json = envelope(reboot ? NULL : T_RESP, mid);
    if (reboot) {
        json_item_add_subitem(json, J_CREATE_S(T_STATUS, "1"));
        json_item_add_subitem(json, J_CREATE_S(T_GRSSI, "28"));
    }
    NetCtxJHSendJson(ctx, json, GW_UNCONFIRM_RESP, 0, 1, true);
}

static void ota_notify(netCtx_t *ctx, JSON_Object *obj, bool node)
{
    if (NetOTABusy()) {
        LOGERR("OTA already in progress");
        return;
    }
    EventOTAUpgradeArg_t ota = {0};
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
        LOGERR("Invalid OTA notification");
        return;
    }
    ota.type = (OTA_TYPE_E)type;
    strcpy(ota.version, version);
    ota.firmware.md5 = md5;
    ota.firmware.url = url;
    ota.firmware.mid = id;

    if (node) {
        JSON_Array *ids = json_object_get_array(obj, "ndIds");
        size_t count = json_array_get_count(ids);
        if (!count || count > UINT8_MAX || strlen(version) != 12 ||
            strspn(version, "0123456789") != 12) {
            return;
        }
        for (size_t i = 0; i < count; ++i) {
            const char *addr = json_array_get_string(ids, i);
            if (!addr || strlen(addr) != 8 || strspn(addr, "0123456789abcdefABCDEF") != 8) {
                return;
            }
        }
        LORA_UpdateSetNodeVersion(ota.version, ctx);
        LORA_UpdateSetNodeType(ota.type);
        Node_ClearList();
        for (size_t i = 0; i < count; ++i) {
            if (!Node_Add2List(json_array_get_string(ids, i))) {
                Node_ClearList();
                return;
            }
        }
    }
    reply(ctx, id, false);
    ctx->pri->eventHandler(ctx, node ? EVENT_RECV_NODE_OTA_NOTIFY : EVENT_RECV_GW_OTA_NOTIFY, &ota);
}

static void dispatch(netCtx_t *ctx, const char *topic, JSON_Object *obj)
{
    MqttState *m = &ctx->pri->MqttItem_t;
    bool node = strcmp(topic, m->topic_ns_node_ota_nofify) == 0;
    if (node || strcmp(topic, m->topic_ns_ota_notify) == 0) {
        ota_notify(ctx, obj, node);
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
    if (!strcmp(topic, m->topic_ns_msg_resp) || !strcmp(topic, m->topic_ns_heartbeat_resp)) {
        response(ctx, id);
    } else if (!strcmp(topic, m->topic_ns_reboot_nodify)) {
        reply(ctx, id, true);
        ctx->pri->eventHandler(ctx, EVENT_RECV_GW_REBOOT_NODIFY, NULL);
    } else {
        bool opt = !strcmp(topic, m->topic_ns_opt_downlink);
        JSON_Value *tx = json_object_get_value(obj, T_TXPK);
        if ((!opt && strcmp(topic, m->topic_ns_msg_downlink)) || !json_value_get_object(tx)) {
            return;
        }
        char packet[DOWNLINK_FRAME_CAPACITY];
        if (json_serialize_to_buffer(tx, packet, sizeof(packet)) != JSONSuccess) {
            LOGERR("Cannot serialize downlink");
            return;
        }
        uint8_t event = opt ? EVENT_RECV_OPTCTRL_REQ : EVENT_RECV_DOWNLINK_RESP;
        if (ctx->pri->eventHandler(ctx, event, packet)) {
            reply(ctx, id, false);
        }
    }
}

void NetCtxJHhandeJsonText(netCtx_t *ctx, const char *topic, int length, void *payload)
{
    if (!ctx || !ctx->pri || !ctx->pri->eventHandler || !topic || !payload ||
        length <= 0 || memchr(payload, '\0', (size_t)length)) {
        return;
    }
    char *text = malloc((size_t)length + 1);
    if (!text) {
        LOGERR("Cannot copy MQTT payload");
        return;
    }
    memcpy(text, payload, (size_t)length);
    text[length] = '\0';
    JSON_Value *root = json_parse_string(text);
    free(text);
    JSON_Object *obj = json_value_get_object(root);
    if (obj) {
        dispatch(ctx, topic, obj);
    } else {
        LOGERR("Invalid MQTT JSON");
    }
    json_value_free(root);
}

void NetCtxJsonHandlerPoll(netCtx_t *ctx)
{
    netCtxPri_t *pri = ctx->pri;
    pthread_mutex_lock(&lock);
    uint64_t now = CUTickMS();
    WaitRespMsg_t *msg;
    CUListForeach(&pri->waitRespMsgList, msg) {
        if (now - msg->time < WAIT_TIMEOUT_MS) {
            break;
        }
        if (msg->msgType == GW_CONFIRM_HEARTBEAT_UPLINK) {
            ++pri->waitHbRespFailCount;
        }
        CUListDel(msg);
        free(msg);
    }
    int failures = pri->waitHbRespFailCount;
    pthread_mutex_unlock(&lock);
    if (failures > HEARTBEAT_FAILURE_LIMIT) {
        LOGERR("Heartbeat response timeout");
        exit(EXIT_FAILURE);
    }
}

void NetCtxJsonHandle_Init(netCtx_t *ctx)
{
    CUListInit(&ctx->pri->waitRespMsgList);
}
