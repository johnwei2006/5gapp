/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: 
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-25     XuHaiChun      the first version
 * 2021-4-26     XuZhenXing     Update print messages
 * 2021-6-12     XuHaiChun      Add OTAA Base funciton 
 * 2021-12-2     XuHaiChun      Add Node OTAA base function
 * 2023-12-22    XuHaiChun      Add Lora Running And Fault Monito 
 * 2023-1-18     XuhaiChun      Add History Message Refactor the Code 
 * 2024-11-14    XuhaiChun      Add Heartbeat Uplink Default time Use For fault-tolerant
 */
#include "Common.h"
#include "Config.h"
#include "CoreService.h"
#include "src/transport/downlink_queue.h"
#include "src/transport/lora_forwarder_adapter.h"
#include "src/service/downlink_service.h"
#include "MonitoSoftService.h"
#include "src/service/uplink_service.h"
#include "netService/NetCtxPublic.h"

#define LOG_STATUS_MS 20000
#define RADIO_TIMEOUT_MS (30 * 60 * 1000)
#define MIN_INTERVAL_SEC 60

/* Network callbacks enqueue acknowledgements. Only the main loop mutates
 * uplinks, counters and the radio activity timestamp. */
static netCtx_t *network;
static uint32_t sent, confirmed;
static uint64_t last_radio;
static void *observer;

void CSRadioActivity(void)
{
    last_radio = CUTickMS();
}

static void receive_radio(void *arg)
{
    CSRadioActivity();
    uplink_service_receive(arg, NetCtxServiceIsOnline(network));
    free(arg);
}

static void acknowledge(void *arg)
{
    if (uplink_service_acknowledge(*(uint32_t *)arg)) {
        ++confirmed;
    }
    free(arg);
}

static int publish(const char *const *packets, size_t count, bool history, uint32_t *mid)
{
    return platform_publish_packets(network, packets, count, history, mid);
}

static void log_status(uint64_t now)
{
    static uint64_t last;
    if (now - last < LOG_STATUS_MS) {
        return;
    }
    last = now;
    int rx, ok, tx, bad, no_crc;
    lora_forwarder_get_counters(&rx, &ok, &tx, &bad, &no_crc);
    LOG("online=%d rx=%d ok=%d bad=%d no_crc=%d tx=%d down=%u "
        "sent=%u confirmed=%u pending=%u radio_idle=%llus",
        NetCtxServiceIsOnline(network), rx, ok, bad, no_crc, tx, downlink_queue_delivered(),
        sent, confirmed, uplink_service_pending(), (unsigned long long)((now - last_radio) / 1000));
}

static void taskHandle(void *unused)
{
    (void)unused;
    static uint64_t last;
    uint64_t now = CUTickMS();
    NetSysTimePass(last ? (mtime_t)(now - last) : 0);
    last = now;
    NetCtxServiceHandlePoll(network);
    NetCtxServiceBackPoll(network);
    if (NetCtxServiceIsOnline(network) && uplink_service_poll(now, publish)) {
        ++sent;
    }
    if (now - last_radio > RADIO_TIMEOUT_MS) {
        LOGERR("No radio traffic for 30 minutes");
        last_radio = now;
        system("reboot");
    }
    log_status(now);
    MSFeedSoftWtdInform(observer);
}

static void reboot_gateway(void *unused)
{
    (void)unused;
    system("reboot");
}

static bool eventHandler(netCtx_t *ctx, uint8_t event, void *arg)
{
    switch (event) {
    case EVENT_RECV_UPLINK_RESP: {
        uint32_t *mid = malloc(sizeof(*mid));
        if (!mid) {
            LOGERR("Cannot allocate uplink acknowledgement");
            return false;
        }
        *mid = *(uint32_t *)arg;
        CUTaskDelayDo(acknowledge, 0, mid);
        break;
    }
    case EVENT_RECV_DOWNLINK_RESP:
    case EVENT_RECV_OPTCTRL_REQ:
        if (!downlink_service_enqueue(arg)) {
            LOGERR("Invalid downlink or queue full");
            return false;
        }
        break;
    case EVENT_RECV_GW_OTA_NOTIFY:
    case EVENT_RECV_NODE_OTA_NOTIFY:
        NetStartOTADownload(ctx, arg);
        break;
    case EVENT_RECV_GW_REBOOT_NODIFY:
        CUTaskDelayDo(reboot_gateway, 5000, ctx);
        break;
    }
    return true;
}

void CSStart(void)
{
    const ConfigInfo_t *cfg = ConfigGetInfo();
    netCtxPlatformCfg_t platform = {
        .serverUrl = cfg->serverAddress,
        .clientid = cfg->clientid,
        .projectid = cfg->projectid,
        .gatewayid = cfg->gatewayid_str,
        .keepAliveInterval = cfg->keepaliveInterval < MIN_INTERVAL_SEC ?
                             MIN_INTERVAL_SEC : cfg->keepaliveInterval,
        .heartbeatInterval = cfg->heartbeatInterval < MIN_INTERVAL_SEC ?
                             MIN_INTERVAL_SEC : cfg->heartbeatInterval,
    };

    lora_forwarder_register(receive_radio, NetOTAReceive);
    network = NetCtxServiceCreate();
    if (!network || NetCtxSetPlatformCfg(network, &platform) != MQTTASYNC_SUCCESS) {
        LOGERR("Cannot initialize MQTT client");
        exit(EXIT_FAILURE);
    }
    NetCtxSetEventHandler(network, eventHandler);
    NetServiceInitialize(network);
    NetOTAServiceInit(network);
    observer = MSServiceRegister("cs_taskObserver", THREAD_MAX_COUNT);
    CUTask_t *task = CUTaskCreate(taskHandle, 0, 1, NULL, CU_PRIORITYLOW);
    if (!task || !observer) {
        LOGERR("Cannot initialize core task");
        exit(EXIT_FAILURE);
    }
    last_radio = CUTickMS();
    CUTaskSchdule(task);
    NetCtxConnectionManagerStart(network);
}
