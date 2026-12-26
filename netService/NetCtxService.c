/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetCtxService.c 
 * License-Identifier: KebaiGateway_1.0
 * Change Logs: 
 * Date          Author         Notes
 * 2021-1-25     XuHaiChun      the first version
 * 2021-5-25     XuZhenXing     Update NetServiceInitialize function
 * 2023-12-21    XuHaiChun      Add  heartbeat keepalive function
 */
#include  "NetCtxPri.h"
#include  "NetCtxJsonHandler.h"
#include  "NetCtxService.h"
#include  "NetCtxConnectManager.h"
#include  "NetNtpService.h" 

#define RECONNECT_MS 5000
#define RECONNECT_LIMIT 48

static MQTTAsync_connectOptions			s_tMqttconnectInfo =    MQTTAsync_connectOptions_initializer;
static MQTTAsync_disconnectOptions	    s_tMqttdisconnet_opts = MQTTAsync_disconnectOptions_initializer;
netCtx_t *NetCtxServiceCreate(void)
{
    netCtx_t *ctx = malloc(sizeof(*ctx));
    if (!ctx) {
        return NULL;
    }
    ctx->pri = malloc(sizeof(*ctx->pri));
    if (!ctx->pri) {
        free(ctx);
        return NULL;
    }
    memset(ctx->pri, 0, sizeof(*ctx->pri));
    if (pthread_mutex_init(&ctx->pri->connectionLock, NULL)) {
        free(ctx->pri);
        free(ctx);
        return NULL;
    }
    return ctx;
}

void NetCtxServiceDestory(netCtx_t *ctx)
{
    if (ctx) {
        pthread_mutex_destroy(&ctx->pri->connectionLock);
        free(ctx->pri->OTA.id);
        free(ctx->pri);
        free(ctx);
    }
}

int NetCtxSetPlatformCfg(netCtx_t *ctx, netCtxPlatformCfg_t *cfg)
{
    if (!ctx || !ctx->pri || !cfg || !cfg->projectid || !cfg->gatewayid ||
        !cfg->serverUrl || !cfg->clientid || ctx->pri->MqttItem_t.Client) {
        return -1;
    }

    MqttState *mqtt = &ctx->pri->MqttItem_t;
    const struct {
        char *target;
        const char *direction;
        unsigned code;
    } topics[] = {
        {mqtt->topic_gw_fault_uplink, "uc", 66},
        {mqtt->topic_gw_msg_uplink, "uc", 67},
        {mqtt->topic_gw_msg_resp, "uc", 65},
        {mqtt->topic_gw_msg_ota_resp, "uc", 64},
        {mqtt->topic_gw_msg_node_ota_resp, "uc", 63},
        {mqtt->topic_gw_msg_will, "uc", 69},
        {mqtt->topic_gw_msg_history_uplink, "uc", 70},
        {mqtt->topic_gw_msg_reboot_resp, "uc", 71},
        {mqtt->topic_gw_msg_heartbeat_uplink, "uc", 72},
        {mqtt->topic_ns_msg_resp, "cp", 15},
        {mqtt->topic_ns_msg_downlink, "cp", 17},
        {mqtt->topic_ns_opt_downlink, "cp", 18},
        {mqtt->topic_ns_ota_notify, "cp", 14},
        {mqtt->topic_ns_node_ota_nofify, "cp", 13},
        {mqtt->topic_ns_reboot_nodify, "cp", 21},
        {mqtt->topic_ns_heartbeat_resp, "cp", 22},
    };

    for (size_t i = 0; i < sizeof(topics) / sizeof(topics[0]); ++i) {
        int n = snprintf(topics[i].target, TOPIC_CAPACITY, "kebai/v301/%s/%s/%s/%u",
                         topics[i].direction, cfg->projectid, cfg->gatewayid, topics[i].code);
        if (n < 0 || n >= TOPIC_CAPACITY) {
            return -1;
        }
    }

    ctx->platformCfg = *cfg;
    memcpy(&mqtt->conopts, &s_tMqttconnectInfo, sizeof(mqtt->conopts));
    memcpy(&mqtt->disc_opts, &s_tMqttdisconnet_opts, sizeof(mqtt->disc_opts));
    mqtt->conopts.keepAliveInterval = cfg->keepAliveInterval;
    return MQTTAsync_create(&mqtt->Client, cfg->serverUrl, cfg->clientid,
                            MQTTCLIENT_PERSISTENCE_NONE, NULL);
}

void NetCtxSetEventHandler(netCtx_t *ctx, EventHandler_t handler)
{
    ctx->pri->eventHandler = handler;
}

void NetCtxServiceBackPoll(netCtx_t *ctx)
{
    netCtxPri_t *pri = ctx->pri;
    uint64_t now = CUTickMS();
    pthread_mutex_lock(&pri->connectionLock);
    bool offline = pri->connStatus == NETDEF_SERVER_STATUS_CS_UNCONNECTE ||
                   pri->connStatus == NETDEF_SERVER_STATUS_OUTLINE;
    if (!offline || now < pri->reconnTime) {
        pthread_mutex_unlock(&pri->connectionLock);
        return;
    }
    pri->reconnTime = now + RECONNECT_MS;
    unsigned attempts = ++pri->reconnCount;
    pthread_mutex_unlock(&pri->connectionLock);

    if (attempts > RECONNECT_LIMIT) {
        system("reboot");
    }
    NetCtxConnectionManagerStart(ctx);
    CULog("MQTT reconnect attempt %u", attempts);
}

void NetCtxServiceHandlePoll(netCtx_t *ctx)
{
    NetCtxJsonHandlerPoll(ctx);
}

static void heartbeat(void *arg)
{
    CUTask_t *task = arg;
    NetCtxJsonSendUplink(task->userdata2, NULL, T_KEEPALIVE, NULL);
}

void NetServiceInitialize(netCtx_t *ctx)
{
    NetCtxJsonHandle_Init(ctx);
    NetNtpServiceInitialize(ctx);
#if GW_HEARTBEAT_ENABLE
    uint32_t period = ctx->platformCfg.heartbeatInterval * 1000u;
    CUTask_t *task = CUTaskCreate(heartbeat, period, 1, ctx, CU_PRIORITYLOW);
    if (!task) {
        LOGERR("Cannot create heartbeat task");
        exit(EXIT_FAILURE);
    }
    CUTaskSchdule(task);
#endif
}
