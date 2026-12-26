/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetCtxConnectManager.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-25     XuHaiChun      the first version
 * 2021-4-26     XuZhenXing     Cleanup for codes
 * 2021-5-14     XuZhenXing     Fixed some warnings
 * 2021-6-1      XuZhenXing     Support reading 5G Module(F03xx)
 * 2024-1-3      XuHaiChun      Add heartbeat function notify 
 * 2024-1-9      XuHaiChun      Modify mqtt client reconnect funciton
 */
#ifndef __WIN__
#include <sys/time.h>
#endif
#include "NetCtxPri.h"
#include "NetCtxUserOption.h"
#include "NetCtxJsonHandler.h"
#include "NetCtxConnectManager.h"

static MQTTAsync_willOptions s_tMqttWillops = MQTTAsync_willOptions_initializer;

static void GetTimeFormatStr(char * buf, uint32_t len)
{
    time_t raw_time;
    struct tm info_t;

    ntp_service(NULL);

    time(&raw_time);
    localtime_r(&raw_time, &info_t);
    strftime(buf, len, "%Y-%m-%d %H:%M:%S", &info_t);
}

static void add_modem_id(json_item_t *json, const char *key, const char *path)
{
    char value[128];
    FILE *fp = fopen(path, "r");
    if (!fp) {
        return;
    }
    if (fgets(value, sizeof(value), fp)) {
        value[strcspn(value, "\r\n")] = '\0';
        if (*value) {
            json_item_add_subitem(json, J_CREATE_S(key, value));
        }
    }
    fclose(fp);
}

static json_item_t *status_frame(const char *status)
{
    const ConfigInfo_t *config = ConfigGetInfo();
    char buf[128] = {0};
    snprintf(buf, sizeof(buf), "%d", rand());
    json_item_t *json = json_item_create(JSON_OBJECT, NULL);
    json_item_add_subitem(json, J_CREATE_S(T_CMD, T_WILL));
    json_item_add_subitem(json, J_CREATE_S(T_MID, buf));
    GetTimeFormatStr(buf, sizeof(buf));
    json_item_add_subitem(json, J_CREATE_S("time", buf));
    add_modem_id(json, "imei", "./f03xx/imei");
    add_modem_id(json, "iccid", "./f03xx/iccid");
    json_item_add_subitem(json, J_CREATE_S("kbp_v", "0.0.0.1"));
    json_item_add_subitem(json, J_CREATE_I("freqgroup", config->freqgroup));
    if (config->version[0]) {
        json_item_add_subitem(json, J_CREATE_S("version", config->version));
    }
    json_item_add_subitem(json, J_CREATE_S("status", status));
    return json;
}

static void onConnect(void* context, MQTTAsync_successData* response) {

#if GW_NETCTX_ENABLE_LOG > 0
	CULog("Successful connection\n");
#endif
	netCtx_t* ctx = (netCtx_t*)context;


	/*mqtt topic subscription*/
	NetCtxPriSubRespDownLink(context);
	NetCtxPriSubOptDownlink(context);
	NetCtxPriSubMsgDownLink(context);
	NetCtxPriSubOTANotify(context);
	NetCtxPriSubNodeOTANotify(context);
	NetCtxPriSubRebootNotify(context);
	NetCtxPriSubHeartbeatNotify(context);
	/* Send MQTT online message */
	NetCtxJHSendJson(ctx, status_frame("connect"), GW_ONLINE_MSG, 1, 2, true);
    pthread_mutex_lock(&ctx->pri->connectionLock);
    ctx->pri->connStatus = NETDEF_SERVER_STATUS_ONLINE;
    ctx->pri->reconnCount = 0;
    pthread_mutex_unlock(&ctx->pri->connectionLock);
}

static void set_offline(netCtx_t *ctx, NetDef_ServerStatus_t status)
{
    pthread_mutex_lock(&ctx->pri->connectionLock);
    ctx->pri->connStatus = status;
    ctx->pri->lastServerStatusTime = CUGetUtcToCurMs();
    pthread_mutex_unlock(&ctx->pri->connectionLock);
}

static void ctxConnlost(void *context, char *cause)
{
    (void)cause;
    set_offline(context, NETDEF_SERVER_STATUS_OUTLINE);
}

static void ctxOnConnectFailure(void *context, MQTTAsync_failureData *response)
{
    CULog("MQTT connect failure: %d", response ? response->code : 0);
    set_offline(context, NETDEF_SERVER_STATUS_CS_UNCONNECTE);
}

static void ctxDisconnect(void *context, MQTTAsync_successData *response)
{
    (void)response;
    set_offline(context, NETDEF_SERVER_STATUS_CS_UNCONNECTE);
}

static int ctxMsgReceive(void* context, char* topicName, int topicLen, MQTTAsync_message* message)
{   
    /* MQTT payloads are counted bytes, not C strings. */
    if (topicName && (topicLen == 0 || (size_t)topicLen == strlen(topicName)) &&
        message->payloadlen > 0) {
        NetCtxJHhandeJsonText(context, topicName, message->payloadlen, message->payload);
    }
    MQTTAsync_freeMessage(&message);
    MQTTAsync_free(topicName);
    return 1;
}

static char *ctxAssembleWillFrame(void)
{
    json_item_t *json = status_frame("disconnect");
    char *text = malloc((size_t)json_item_eval_parse_text_len(json) + 1);
    if (!text) {
        LOGERR("Cannot allocate MQTT will frame");
        exit(EXIT_FAILURE);
    }
    json_item_parse_to_text(json, text);
    json_item_destroy(json);
    return text;
}

bool NetCtxServiceIsOnline(void *context)
{
    netCtx_t *ctx = context;
    if (!ctx || !ctx->pri) {
        return false;
    }
    pthread_mutex_lock(&ctx->pri->connectionLock);
    bool online = ctx->pri->connStatus == NETDEF_SERVER_STATUS_ONLINE;
    pthread_mutex_unlock(&ctx->pri->connectionLock);
    return online;
}

void NetCtxConnectionManagerStart(netCtx_t* ctx)
{
	int ret = -1;

	if (s_tMqttWillops.topicName == NULL) {
		
		s_tMqttWillops.topicName = ctx->pri->MqttItem_t.topic_gw_msg_will;
	}
	
	if (s_tMqttWillops.message == NULL) {
		
		s_tMqttWillops.message = ctxAssembleWillFrame();
	}

	s_tMqttWillops.retained = 1;
	s_tMqttWillops.qos = 2;

	if (ctx && ctx->pri) {
		if (ctx->pri->MqttItem_t.Client) {
			MQTTAsync_setCallbacks(ctx->pri->MqttItem_t.Client, ctx, ctxConnlost, ctxMsgReceive, NULL);

			ctx->pri->MqttItem_t.conopts.onFailure = ctxOnConnectFailure;
			ctx->pri->MqttItem_t.conopts.onSuccess = onConnect;
			ctx->pri->MqttItem_t.conopts.cleansession = 1;
			ctx->pri->MqttItem_t.conopts.context = ctx;
			ctx->pri->MqttItem_t.conopts.will = &s_tMqttWillops;
			
			ctx->pri->MqttItem_t.conopts.keepAliveInterval = ctx->platformCfg.keepAliveInterval;
			
			ret = MQTTAsync_connect(ctx->pri->MqttItem_t.Client, &ctx->pri->MqttItem_t.conopts);

			if (ret != MQTTASYNC_SUCCESS) {
#if GW_NETCTX_ENABLE_LOG  > 0 
				CULog("Failed to start connect, return code %d\n", ret);
#endif		
				exit(EXIT_FAILURE);
			}
			else {

#if GW_NETCTX_ENABLE_LOG  > 0 
				CULog("start connect , return code %d\n", ret);
#endif		
			}

		}
	}
}

void NetCtxConnectionManagerDisconnect(netCtx_t* ctx) {

	int ret = -1;

	if (ctx && ctx->pri) {
	
		ctx->pri->MqttItem_t.disc_opts.context = ctx;
		ctx->pri->MqttItem_t.disc_opts.onSuccess = ctxDisconnect;

		ret = MQTTAsync_disconnect(ctx->pri->MqttItem_t.Client, &ctx->pri->MqttItem_t.disc_opts);

		if (ret != MQTTASYNC_SUCCESS)
		{
			CULog("Failed to start disconnect, return code %d\n", ret);
#ifndef __WIN__
			system("reboot");
#endif				
	}

		MQTTAsync_destroy(&ctx->pri->MqttItem_t.Client);
	}

}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
