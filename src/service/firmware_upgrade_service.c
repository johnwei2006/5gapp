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
#include "firmware_upgrade_service.h"
#include "gateway_health_service.h"
#include "downlink_service.h"
#include "src/transport/downlink_queue.h"
#include "src/infrastructure/firmware_download.h"
#include "src/protocol/lora_packet_codec.h"
#include "src/infrastructure/network_options.h"
#include "src/infrastructure/firmware_file.h"
#include "src/infrastructure/gateway_system.h"
#include <stdlib.h>
#include <string.h>
#include "Util/CULog.h"
#include "Util/CUTask.h"
#include "src/infrastructure/gateway_config.h"
#include "Util/crclib/crc16.h"
#include "Util/crclib/crc8.h"
#include "lora/lora_update.h"
#include "lora/lora_firmware.h"

/* Main loop owns the state machine. The forwarder only reads pending under lock. */
static firmware_report_t send_status;
static char *active_identifier;
static char active_version[FIRMWARE_VERSION_LENGTH_MAX];
static firmware_type_t active_type;
static bool transferring;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static bool pending;
static unsigned attempts;
static uint64_t next_send;
static uint64_t crc_receipt;

static void set_busy(bool value)
{
    pthread_mutex_lock(&lock);
    pending = value;
    pthread_mutex_unlock(&lock);
}

bool firmware_upgrade_busy(void)
{
    pthread_mutex_lock(&lock);
    bool busy = pending;
    pthread_mutex_unlock(&lock);
    return busy;
}

static void apply_firmware(void *argument);

static void report_status(firmware_status_t status)
{
    lora_node_t node = transferring ? LORA_UpdateGerNowNode() : NULL;
    send_status(active_identifier, active_version, active_type, status,
                node ? node->nodeID : NULL, node ? node->progress : 0);
}

static void download_complete(bool success)
{
    if (!success) {
        CULog("OTA download, write or checksum failed");
        report_status(FIRMWARE_STATUS_DOWNLOADING_FAILURE);
        set_busy(false);
        return;
    }
    report_status(FIRMWARE_STATUS_DOWNLOAD_SUCCESS);
    CUTaskDelayDo(apply_firmware, 5000, NULL);
}

/* Always acknowledge an accepted command before reporting its outcome. */
static void reject_version(void *unused)
{
    (void)unused;
    report_status(FIRMWARE_STATUS_UPGRADE_FAILURE);
    set_busy(false);
}

static void reject_download(void *unused)
{
    (void)unused;
    download_complete(false);
}

bool firmware_upgrade_start(const firmware_request_t *request)
{
    if (firmware_upgrade_busy()) {
        CULog("OTA already in progress");
        return false;
    }
    char *identifier = CUStringDup(request->firmware.message_id);
    if (!identifier) {
        return false;
    }
    if (request->type != FIRMWARE_TYPE_GATEWAY_APP) {
        Node_ClearList();
        for (size_t index = 0; index < request->node_count; ++index) {
            if (!Node_Add2List(request->node_ids[index])) {
                Node_ClearList();
                free(identifier);
                return false;
            }
        }
    }
    free(active_identifier);
    active_identifier = identifier;
    active_type = request->type;
    memcpy(active_version, request->version, sizeof(active_version));
    if (active_type != FIRMWARE_TYPE_GATEWAY_APP) {
        LORA_UpdateSetNodeVersion(active_version, NULL);
        LORA_UpdateSetNodeType(active_type);
    }
    set_busy(true);
    if (active_type == FIRMWARE_TYPE_GATEWAY_APP && !strcmp(active_version, gateway_config_get()->version)) {
        CUTaskDelayDo(reject_version, 0, NULL);
    } else if (!firmware_download_start(request, download_complete)) {
        CUTaskDelayDo(reject_download, 0, NULL);
    }
    return true;
}

static void finish_node(firmware_status_t result)
{
    report_status(result);
    attempts = 0;
    crc_receipt = 0;
    if (LORA_UpdateSetNextNode()) {
        LORA_UpdatePutSendEvent();
    } else {
        transferring = false;
        LORA_FirmwareClose();
        set_busy(false);
    }
}

typedef struct {
    uint64_t handoff;
    uint8_t length;
    uint8_t payload[];
} node_reply_t;

static void process_reply(void *argument)
{
    node_reply_t *reply = argument;
    if (!transferring) {
        free(reply);
        return;
    }
    lora_node_t node = LORA_UpdateGerNowNode();
    uint16_t previous = node ? node->nowPkt : 0;
    int state = LORA_UpdateResp(reply->payload, reply->length);
    bool crc_pulled = crc_receipt && reply->handoff == crc_receipt;
    free(reply);
    if (!node || state < 0) {
        return;
    }
    gateway_health_radio_activity();
    if (state == LORA_NODE_RESP_STATE_LAST_VERSION ||
        (state == LORA_NODE_RESP_STATE_SAVE_OK && node->nowPkt == 0 && crc_pulled)) {
        finish_node(FIRMWARE_STATUS_UPGRADE_SUCCESS);
    } else if (state == LORA_NODE_RESP_STATE_SAVE_OK) {
        /* downlink_frame_t zero requests the CRC frame; it isn't itself a success ACK. */
        if (!node->nowPkt && crc_receipt) {
            return; /* Duplicate request before the forwarder pulled our CRC. */
        }
        if (node->nowPkt != 0) {
            crc_receipt = 0;
            report_status(FIRMWARE_STATUS_UPGRADE_BUSY);
        }
        if (node->nowPkt != previous) {
            attempts = 0;
        }
        LORA_UpdatePutSendEvent();
    } else if (state == LORA_NODE_RESP_STATE_REPEAT) {
        LORA_UpdatePutSendEvent();
    }
}

bool firmware_upgrade_receive_reply(uint8_t *payload, uint16_t length)
{
    if (!payload || length < 30 || length > UINT8_MAX || payload[0] != 0x50 ||
        payload[18] != 0x8f || !firmware_upgrade_busy()) {
        return false;
    }
    node_reply_t *reply = malloc(sizeof(*reply) + length);
    if (!reply) {
        CULog("Cannot allocate OTA response");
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
    if (!transferring || !node || (LORA_UpdateGetSendEvent() != LORA_UPDATE_EVENT_HAPPENED &&
                  CUTickMS() < next_send)) {
        return;
    }
    uint8_t payload[256] = {0};
    uint8_t size = LORA_UpdateCreatPushPkt(payload);
    char packet[DOWNLINK_FRAME_CAPACITY];
    int preamble = LORA_UpdateGetNodeType() == LORA_NODE_TYPE_ACT ? 8 : 314;
    if (++attempts > LORA_UPDATE_SEND_REPEAT || !size ||
        !lora_packet_encode_upgrade(packet, sizeof(packet), payload, size,
                                    gateway_config_control_frequency_hz(), preamble)) {
        finish_node(FIRMWARE_STATUS_UPGRADE_FAILURE);
        return;
    }
    if (!downlink_service_enqueue_tracked(packet, node->nowPkt ? NULL : &crc_receipt)) {
        CULog("Cannot enqueue OTA packet");
    }
    next_send = CUTickMS() + LORA_UPDATE_SEND_SECOND;
}

static void apply_firmware(void *argument)
{
    (void)argument;
    firmware_type_t type = active_type;
    if (type == FIRMWARE_TYPE_GATEWAY_APP) {
        report_status(gateway_system_apply_firmware() ?
                      FIRMWARE_STATUS_UPGRADE_SUCCESS : FIRMWARE_STATUS_UPGRADE_FAILURE);
    } else if (LORA_FirmwareOpen(firmware_file_path(type)) && LORA_UpdateSetFirstNode()) {
        transferring = true;
        attempts = 0;
        crc_receipt = 0;
        return;
    } else {
        transferring = false;
        LORA_FirmwareClose();
        report_status(FIRMWARE_STATUS_UPGRADE_FAILURE);
    }
    set_busy(false);
}

bool firmware_upgrade_initialize(firmware_report_t report)
{
    send_status = report;
    crc8_table_init();
    crc16_table_init();
    CUTask_t *task = CUTaskCreate(poll_node, 5, 1, NULL, CU_PRIORITYLOW);
    if (!task) {
        CULog("Cannot create node OTA task");
        return false;
    }
    CUTaskSchdule(task);
    return true;
}
