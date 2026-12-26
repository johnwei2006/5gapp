/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: OTAService.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-5-27    XuHaiChun      the first version
 * 2021-6-22    XuHaiChun      Modify startHttp
 * 2021-12-14   XuHaiChun      Create Node OTAA Func
 * 2021-12-23   Xuhaichun      Update File
 */
#include "NetCtxPri.h"
#include "NetOTAService.h"
#include "NetHttpMethod.h"
#include "NetCtxJsonHandler.h"

#include "OtaFile.h"
#include "../CoreService.h"

/* The MQTT thread owns download setup. After scheduling execOTASh, all
 * transfer state belongs to the main loop until it releases the busy flag. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static bool pending;
static netCtx_t *network;
static unsigned attempts;
static uint64_t next_send;
static uint64_t crc_receipt;

static void set_busy(bool value)
{
    pthread_mutex_lock(&lock);
    pending = value;
    pthread_mutex_unlock(&lock);
}

bool NetOTABusy(void)
{
    pthread_mutex_lock(&lock);
    bool busy = pending;
    pthread_mutex_unlock(&lock);
    return busy;
}

static void execOTASh(void *arg);

void NetStartOTADownload(netCtx_t *ctx, const EventOTAUpgradeArg_t *ota)
{
    /* Called synchronously by the MQTT consumer. Only copy fields used after
     * the callback returns; the request URL and checksum belong to its JSON. */
    char *id = CUStringDup(ota->firmware.mid);
    if (!id) {
        LOGERR("Cannot allocate OTA id");
        return;
    }
    free(ctx->pri->OTA.id);
    ctx->pri->OTA.id = id;
    EventOTAUpgradeArg_t *active = &ctx->pri->OTA.tOtaUpdateArg;
    active->type = ota->type;
    memcpy(active->version, ota->version, sizeof(active->version));
    if (ota->type == OTA_TYPE_GW_APP && !strcmp(ota->version, ConfigGetInfo()->version)) {
        NetOTAUpdateStatus(ctx, ota->type, OTA_STATUS_UPGRAD_FAILURE);
        return;
    }

    HTTPParam_T *http = http_get(ota->firmware.url, NULL, DOWNLOAD_OTAA_TIMEOUT);
    bool ok = http && http->len > 0 &&
              OtaStore(OtaPath(ota->type), http->savebuf, (size_t)http->len, ota->firmware.md5) == 0;
    HttpRequest_Destory(http);
    if (!ok) {
        LOGERR("OTA download, write or checksum failed");
        NetOTAUpdateStatus(ctx, ota->type, OTA_STATUS_DOWNLOADING_FAILURE);
        return;
    }
    NetOTAUpdateStatus(ctx, ota->type, OTA_STATUS_DOWNLOADING_SUCESS);
    set_busy(true);
    CUTaskDelayDo(execOTASh, 5000, ctx);
}

void NetOTAUpdateStatus(void *arg, uint8_t type, OTA_STATUS status)
{
    netCtx_t *ctx = arg;
    EventOTAUpgradeArg_t *active = &ctx->pri->OTA.tOtaUpdateArg;
    bool gateway = type == OTA_TYPE_GW_APP;
    const char *code;
    switch (status) {
    case OTA_STATUS_DOWNLOADING_FAILURE: code = DOWNLOAD_PKT_FAILURE; break;
    case OTA_STATUS_DOWNLOADING_SUCESS: code = DOWNLOAD_PKT_SUCESS; break;
    case OTA_STATUS_UPGRAD_SUCESS: code = DOWNLOAD_OTAA_UPDATE_SUCESS; break;
    case OTA_STATUS_UPGRAD_BUSY: code = DOWNLOAD_OTAA_BUSY; break;
    default: code = DOWNLOAD_OTAA_UPDATE_FAILURE; break;
    }
    json_item_t *json = json_item_create(JSON_OBJECT, NULL);
    json_item_add_subitem(json, J_CREATE_S(T_CMD, T_OTA_P));
    json_item_add_subitem(json, J_CREATE_I(T_TYPE, type));
    json_item_add_subitem(json, J_CREATE_S(T_STATUS, code));
    json_item_add_subitem(json, J_CREATE_S(gateway ? T_MID : T_ID, ctx->pri->OTA.id));
    json_item_add_subitem(json, J_CREATE_S(T_VER, active->version));
    lora_node_t node = gateway ? NULL : LORA_UpdateGerNowNode();
    if (node) {
        const uint8_t *id = node->nodeID;
        char hex[9];
        snprintf(hex, sizeof(hex), "%02x%02x%02x%02x", id[0], id[1], id[2], id[3]);
        json_item_add_subitem(json, J_CREATE_S(T_NDID, hex));
    }
    if (node || status == OTA_STATUS_UPGRAD_SUCESS) {
        char percent[16];
        double progress = status == OTA_STATUS_UPGRAD_SUCESS ? 100.0 : node->progress;
        snprintf(percent, sizeof(percent), "%.2f", progress);
        json_item_add_subitem(json, J_CREATE_S(T_PERCENT, percent));
    }
    NetCtxJHSendJson(ctx, json, gateway ? GW_UNCONFIRM_OTA_RESP : GW_UNCONFIRM_NODE_OTA_RESP,
                     0, 0, true);
}

static void finish_node(OTA_STATUS result)
{
    NetOTAUpdateStatus(network, LORA_UpdateGetNodeType(), result);
    attempts = 0;
    crc_receipt = 0;
    if (LORA_UpdateSetNextNode()) {
        LORA_UpdatePutSendEvent();
    } else {
        LORA_FirmwareClose();
        set_busy(false);
    }
}

typedef struct {
    uint64_t handoff;
    uint8_t length;
    uint8_t payload[];
} NodeReply;

static void process_reply(void *arg)
{
    NodeReply *reply = arg;
    lora_node_t node = LORA_UpdateGerNowNode();
    uint16_t previous = node ? node->nowPkt : 0;
    int state = LORA_UpdateResp(reply->payload, reply->length);
    bool crc_pulled = crc_receipt && reply->handoff == crc_receipt;
    free(reply);
    if (!node || state < 0) {
        return;
    }
    CSRadioActivity();
    if (state == LORA_NODE_RESP_STATE_LAST_VERSION ||
        (state == LORA_NODE_RESP_STATE_SAVE_OK && node->nowPkt == 0 && crc_pulled)) {
        finish_node(OTA_STATUS_UPGRAD_SUCESS);
    } else if (state == LORA_NODE_RESP_STATE_SAVE_OK) {
        /* Packet zero requests the CRC frame; it isn't itself a success ACK. */
        if (!node->nowPkt && crc_receipt) {
            return; /* Duplicate request before the forwarder pulled our CRC. */
        }
        if (node->nowPkt != 0) {
            crc_receipt = 0;
            NetOTAUpdateStatus(network, LORA_UpdateGetNodeType(), OTA_STATUS_UPGRAD_BUSY);
        }
        if (node->nowPkt != previous) {
            attempts = 0;
        }
        LORA_UpdatePutSendEvent();
    } else if (state == LORA_NODE_RESP_STATE_REPEAT) {
        LORA_UpdatePutSendEvent();
    }
}

bool NetOTAReceive(uint8_t *payload, uint16_t length)
{
    if (!payload || length < 30 || length > UINT8_MAX || payload[0] != 0x50 ||
        payload[18] != 0x8f || !NetOTABusy()) {
        return false;
    }
    NodeReply *reply = malloc(sizeof(*reply) + length);
    if (!reply) {
        LOGERR("Cannot allocate OTA response");
        return false;
    }
    /* Capture at receive time, not later when the main loop runs. */
    reply->handoff = downlink_queue_last_receipt();
    reply->length = (uint8_t)length;
    memcpy(reply->payload, payload, length);
    CUTaskDelayDo(process_reply, 0, reply);
    return true;
}

static void poll_node(void *unused)
{
    (void)unused;
    lora_node_t node = LORA_UpdateGerNowNode();
    if (!node || (LORA_UpdateGetSendEvent() != LORA_UPDATE_EVENT_HAPPENED &&
                  CUTickMS() < next_send)) {
        return;
    }
    uint8_t payload[256] = {0};
    uint8_t size = LORA_UpdateCreatPushPkt(payload);
    char data[345], packet[DOWNLINK_FRAME_CAPACITY];
    if (++attempts > LORA_UPDATE_SEND_REPEAT || !size ||
        bin_to_b64(payload, size, data, sizeof(data)) < 0) {
        finish_node(OTA_STATUS_UPGRAD_FAILURE);
        return;
    }
    int preamble = LORA_UpdateGetNodeType() == LORA_NODE_TYPE_ACT ? 8 : 314;
    int n = snprintf(packet, sizeof(packet),
        "{\"powe\":27,\"imme\":true,\"chan\":0,\"rfch\":0,\"freq\":%.6f,"
        "\"codr\":\"4/8\",\"datr\":\"SF10BW125\",\"prea\":%d,\"size\":%u,\"data\":\"%s\"}",
        GetInfoCtrChannelFreq() / 1e6, preamble, size, data);
    if (n < 0 || (size_t)n >= sizeof(packet) ||
        !downlink_service_enqueue_tracked(packet, node->nowPkt ? NULL : &crc_receipt)) {
        LOGERR("Cannot enqueue OTA packet");
    }
    next_send = CUTickMS() + LORA_UPDATE_SEND_SECOND;
}

static void execOTASh(void *arg)
{
    netCtx_t *ctx = arg;
    OTA_TYPE_E type = ctx->pri->OTA.tOtaUpdateArg.type;
    if (type == OTA_TYPE_GW_APP) {
        int rc = system("/home/shell/do_ota.sh " OTA_TMP_FILE);
        NetOTAUpdateStatus(ctx, type, rc == 0 ? OTA_STATUS_UPGRAD_SUCESS : OTA_STATUS_UPGRAD_FAILURE);
    } else if (LORA_FirmwareOpen(OtaPath(type)) && LORA_UpdateSetFirstNode()) {
        attempts = 0;
        crc_receipt = 0;
        return;
    } else {
        LORA_FirmwareClose();
        NetOTAUpdateStatus(ctx, type, OTA_STATUS_UPGRAD_FAILURE);
    }
    set_busy(false);
}

void NetOTAServiceInit(void *ctx)
{
    network = ctx;
    crc8_table_init();
    crc16_table_init();
    CUTask_t *task = CUTaskCreate(poll_node, 5, 1, NULL, CU_PRIORITYLOW);
    if (!task) {
        LOGERR("Cannot create node OTA task");
        exit(EXIT_FAILURE);
    }
    CUTaskSchdule(task);
}
