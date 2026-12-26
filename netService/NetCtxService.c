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

int NetCtxSetPlatformCfg(netCtx_t *ctx, netCtxPlatformCfg_t *cfg) {

    int i;
	int ret = -1;
	static uint8_t  sflag;
    char buf[128];

	if (ctx && ctx->pri) {
		if (!sflag) {
			sflag = 1;
			memcpy(&ctx->platformCfg, cfg, sizeof(netCtxPlatformCfg_t));
			memcpy(&ctx->pri->MqttItem_t.conopts, &s_tMqttconnectInfo, sizeof(s_tMqttconnectInfo));
			memcpy(&ctx->pri->MqttItem_t.disc_opts, &s_tMqttdisconnet_opts, sizeof(s_tMqttdisconnet_opts));
			
			ctx->pri->MqttItem_t.conopts.keepAliveInterval = cfg->keepAliveInterval;
            /* Initial MQTT Topic */
            /* Initial gw_fault_uplink topic, gateway into cloud platform */
            memset(buf, 0, sizeof(buf));
            i = snprintf((char *)buf, sizeof(buf), "kebai/v301/uc/%s/%s/66", cfg->projectid, cfg->gatewayid);
            ctx->pri->MqttItem_t.topic_gw_fault_uplink = CUStringDup(buf);
            CULog("gw_fault_uplink: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_fault_uplink, i);

            /* Initial gw_msg_uplink topic, gateway into cloud platform */
            memset(buf, 0, sizeof(buf));
            i = snprintf((char *)buf, sizeof(buf), "kebai/v301/uc/%s/%s/67", cfg->projectid, cfg->gatewayid);
            ctx->pri->MqttItem_t.topic_gw_msg_uplink = CUStringDup(buf);
            CULog("gw_msg_uplink: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_uplink, i);

            /* Initial gw_msg_resp topic, gateway into cloud platform */
            memset(buf, 0, sizeof(buf));
            i = snprintf((char *)buf, sizeof(buf), "kebai/v301/uc/%s/%s/65", cfg->projectid, cfg->gatewayid);
            ctx->pri->MqttItem_t.topic_gw_msg_resp = CUStringDup(buf);
            CULog("gw_msg_resp: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_resp, i);
		
			 /* Initial gw_msg_ota_resp topic, gateway into cloud platform */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/uc/%s/%s/64", cfg->projectid, cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_gw_msg_ota_resp = CUStringDup(buf);
			CULog("gw_msg_ota_resp: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_ota_resp, i);		


			/* Initial gw_msg_node_ota_resp topic, gateway into cloud platform */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/uc/%s/%s/63", cfg->projectid, cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_gw_msg_node_ota_resp = CUStringDup(buf);
			CULog("gw_msg_node_ota_resp: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_node_ota_resp, i);

            /* Initial gw_msg_will topic, gateway into cloud platform */
            memset(buf, 0, sizeof(buf));
            i = snprintf((char *)buf, sizeof(buf), "kebai/v301/uc/%s/%s/69", cfg->projectid,  cfg->gatewayid);
            ctx->pri->MqttItem_t.topic_gw_msg_will = CUStringDup(buf);
            CULog("gw_msg_will: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_will, i);

			/* Initial gw_msg_history uplink topic, gateway into cloud platform */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/uc/%s/%s/70", cfg->projectid, cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_gw_msg_history_uplink = CUStringDup(buf);
			CULog("gw_msg_history: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_history_uplink, i);

			/* Initial gw_msg_reboot resp topic, gateway into cloud platform */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/uc/%s/%s/71", cfg->projectid, cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_gw_msg_reboot_resp = CUStringDup(buf);
			CULog("gw_msg_reoot_resp: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_reboot_resp, i);
			
			/*Initial ge_msg_heatbeat uplink topic, gateway into cloub platform*/
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/uc/%s/%s/72", cfg->projectid, cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_gw_msg_heartbeat_uplink = CUStringDup(buf);
			CULog("ge_msg_heatbeat: %s, topic length: %d", ctx->pri->MqttItem_t.topic_gw_msg_heartbeat_uplink, i);

            /* Initial ns_msg_resp topic, cloud platform into gateway or nodes */
            memset(buf, 0, sizeof(buf));
            i = snprintf((char *)buf, sizeof(buf), "kebai/v301/cp/%s/%s/15", cfg->projectid, cfg->gatewayid);
            ctx->pri->MqttItem_t.topic_ns_msg_resp = CUStringDup(buf);
            CULog("ns_msg_resp: %s, topic length: %d", ctx->pri->MqttItem_t.topic_ns_msg_resp, i);

            /* Initial ns_msg_downlink topic, cloud platform into gateway or nodes */
            memset(buf, 0, sizeof(buf));
            i = snprintf((char *)buf, sizeof(buf), "kebai/v301/cp/%s/%s/17", cfg->projectid,  cfg->gatewayid);
            ctx->pri->MqttItem_t.topic_ns_msg_downlink = CUStringDup(buf);
            CULog("ns_msg_downlink: %s, topic length: %d", ctx->pri->MqttItem_t.topic_ns_msg_downlink, i);

            /* Initial ns_opt_downlink topic, cloud platform into gateway or nodes */
            memset(buf, 0, sizeof(buf));
            i = snprintf((char *)buf, sizeof(buf), "kebai/v301/cp/%s/%s/18", cfg->projectid,  cfg->gatewayid);
            ctx->pri->MqttItem_t.topic_ns_opt_downlink = CUStringDup(buf);
            CULog("ns_opt_downlink: %s, topic length: %d", ctx->pri->MqttItem_t.topic_ns_opt_downlink, i);

			/* Initial ns_ota_notify topic, cloud platform into gateway */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/cp/%s/%s/14", cfg->projectid,  cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_ns_ota_notify = CUStringDup(buf);
			CULog("ns_ota_notify: %s, topic length: %d", ctx->pri->MqttItem_t.topic_ns_ota_notify, i);

			/* Initial ns_node_ota_notify topic, cloud platform into gateway */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/cp/%s/%s/13", cfg->projectid,  cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_ns_node_ota_nofify = CUStringDup(buf);
			CULog("ns_node_ota_notify: %s, topic length: %d", ctx->pri->MqttItem_t.topic_ns_node_ota_nofify, i);

			/* Initial ns_gw_reboot_notify topic, cloud platform into gateway */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/cp/%s/%s/21", cfg->projectid, cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_ns_reboot_nodify = CUStringDup(buf);
			CULog("ns_gw_reboot_notify: %s, topic length: %d", ctx->pri->MqttItem_t.topic_ns_reboot_nodify, i);

			/* Initial ns_gw_heartbeat_resp topic, cloud platform into gateway */
			memset(buf, 0, sizeof(buf));
			i = snprintf((char*)buf, sizeof(buf), "kebai/v301/cp/%s/%s/22", cfg->projectid, cfg->gatewayid);
			ctx->pri->MqttItem_t.topic_ns_heartbeat_resp = CUStringDup(buf);
			CULog("ns_gw_heartbeat_resp: %s, topic length: %d", ctx->pri->MqttItem_t.topic_ns_heartbeat_resp, i);
		}	
			
	   ret = MQTTAsync_create(&ctx->pri->MqttItem_t.Client, cfg->serverUrl, cfg->clientid,MQTTCLIENT_PERSISTENCE_NONE, NULL);

	   if (ret != MQTTASYNC_SUCCESS) {
		
#ifndef __WIN__
		   system("reboot");
#endif 
	   }
		
	}

	return ret;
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
