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

#define      DEFAULT_SECOND_UNIT          (1000)
#define		 DEFAULT_KEEPALIVE_PERIOD     (5 * DEFAULT_SECOND_UNIT) /*5s*/
#define      DEFAULT_RECONNNECT_TIME      (5 * DEFAULT_SECOND_UNIT) /*5s*/
#define		 DEFAULT_RETRIES_MAXCOUNT      3
#define	     DEFAULT_BUFFER_SIZE		   32
#define      DEFAULT_RECONNECT_MAX         48 //(5 * 48= 240s)

typedef struct NetHeartbeatItem_st {
	uint32_t mid;
	uint64_t sendTime;
	char jsonStr[DEFAULT_BUFFER_SIZE];
	CULIST_ENTRY(struct NetHeartbeatItem_st);
} NetHeartbeatItem_t;

static MQTTAsync_connectOptions			s_tMqttconnectInfo =    MQTTAsync_connectOptions_initializer;
static MQTTAsync_disconnectOptions	    s_tMqttdisconnet_opts = MQTTAsync_disconnectOptions_initializer;
static NetHeartbeatItem_t			    s_tUplinkHeartbeatList;
static netCtx_t                         *s_net_context;

netCtx_t *NetCtxServiceCreate(void) {
	
	netCtx_t* ctx = NULL;

	ctx = malloc(sizeof(netCtx_t));
	
	if (ctx) {
		
		ctx->pri = malloc(sizeof(netCtxPri_t));

		if (ctx->pri) {
			memset(ctx->pri, 0, sizeof(netCtxPri_t));
			return ctx;
		}
		else {
			
			free(ctx);
			ctx = NULL;
		}
	}

	return NULL;
}

void NetCtxServiceDestory(netCtx_t *ctx) {

	if (ctx) {
		
		if (ctx->pri) {
			
			free(ctx->pri);
			ctx->pri = NULL;
		}

		free(ctx);
		ctx = NULL;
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

void NetCtxSetEventHandler(netCtx_t* ctx, EventHandler_t eventHandleFunc) {

	ctx->pri->eventHandler = eventHandleFunc;
}

	
void NetCtxServiceBackPoll(netCtx_t* ctx) {
	if (ctx && ctx->pri) {
		
		if (ctx->pri->connStatus == NETDEF_SERVER_STATUS_CS_UNCONNECTE || ctx->pri->connStatus == NETDEF_SERVER_STATUS_OUTLINE) {
 	
			if (ctx->pri->reconnTime < CUTickMS()) {

				ctx->pri->reconnTime = CUTickMS() + DEFAULT_RECONNNECT_TIME;
				ctx->pri->reconnCount++;
			
				if (ctx->pri->reconnCount > DEFAULT_RECONNECT_MAX) {
#ifndef __WIN__
					system("reboot");
					
#endif
				}
				/*mqtt client reconnect*/
				NetCtxConnectionManagerStart(ctx);
			
				CULog("mqtt client start reconnect(%d)", ctx->pri->reconnCount);
			}
     	
		}

	}
}

void NetCtxServiceHandlePoll(netCtx_t* ctx) {

	NetCtxJsonHandlerPoll(ctx);
}

static void keepalive_taskHandle(void* arg) {
	
	NetCtxJsonSendUplink(s_net_context, (void *)1, T_KEEPALIVE);
}

void NetServiceInitialize(netCtx_t* ctx) {
	
	uint32_t send_keepliave_period;

	NetCtxJsonHandle_Init(ctx);
	NetNtpServiceInitialize(ctx);
#if GW_HEARTBEAT_ENABLE > 0
#ifdef __WIN__
	send_keepliave_period = DEFAULT_KEEPALIVE_PERIOD;
#else 
	send_keepliave_period = ctx->platformCfg.heartbeatInterval * DEFAULT_SECOND_UNIT;
#endif
	printf("send_keepliave_period = %d\r\n", send_keepliave_period);
	s_net_context = ctx;
	CUTask_t* keepalive_task = CUTaskCreate(keepalive_taskHandle, send_keepliave_period, 1, s_net_context, CU_PRIORITYLOW);
	if (!keepalive_task) {
		LOGERR("Create keepalive_task failed.");
		exit(EXIT_FAILURE);
	}
	CUTaskSchdule(keepalive_task);
#endif
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
