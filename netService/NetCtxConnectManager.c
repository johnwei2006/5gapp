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

#define     CLIENT_STATUS_ONLINE    1
#define     CLIENT_STATUS_OUTLINE   0

static MQTTAsync_willOptions s_tMqttWillops = MQTTAsync_willOptions_initializer;

static void GetTimeFormatStr(char * buf, uint32_t len)
{
    time_t raw_time;
    struct tm *info_t;

    ntp_service(NULL);

    time(&raw_time);
    info_t = localtime(&raw_time);
    strftime(buf, len, "%Y-%m-%d %H:%M:%S", info_t);
}

static void ctxOnlineMessage(netCtx_t* ctx)
{
	char buf[128] = {0};
	uint8_t ver[16] = {'\0'};
	FILE *fp;
	uint32_t freqgroup;

	srand((uint32_t)time(NULL) * 10);
	snprintf(buf, sizeof(buf), "%d", rand());

	json_item_t* json = json_item_create(JSON_OBJECT, NULL);
	json_object_item_add_subitem(json, J_CREATE_S(T_CMD, T_WILL));
	json_object_item_add_subitem(json, J_CREATE_S(T_MID, buf));

	memset(buf, 0, sizeof(buf));
	GetTimeFormatStr(buf, sizeof(buf));
	json_object_item_add_subitem(json, J_CREATE_S("time", buf));

	fp = fopen("./f03xx/imei", "r");
	if (fp) {
		memset(buf, 0, sizeof(buf));

		fread(buf, 1, sizeof(buf), fp);
		json_object_item_add_subitem(json, J_CREATE_S("imei", buf));
		fclose(fp);
	}

	fp = fopen("./f03xx/iccid", "r");
	if (fp) {
		memset(buf, 0, sizeof(buf));

		fread(buf, 1, sizeof(buf), fp);
		json_object_item_add_subitem(json, J_CREATE_S("iccid", buf));
		fclose(fp);
	}

	json_object_item_add_subitem(json, J_CREATE_S("kbp_v", "0.0.0.1"));

	freqgroup = ConfigGetInfoFreqGroup();
	json_object_item_add_subitem(json, J_CREATE_I("freqgroup", freqgroup));

	fp = fopen("VERSION", "r");
	if (fp) {
		memset(buf, 0, sizeof(buf));

		fread(buf, 1, 100, fp);
		int ret = sscanf(buf, "%s", ver);
		json_object_item_add_subitem(json, J_CREATE_S("version", ver));
		fclose(fp);
	}

	json_object_item_add_subitem(json, J_CREATE_S("status", "connect"));

	NetCtxJHSendJson(ctx, json, GW_ONLINE_MSG, 1, 2,true);
}

static void onConnect(void* context, MQTTAsync_successData* response) {

#if GW_NETCTX_ENABLE_LOG > 0
	CULog("Successful connection\n");
#endif
	netCtx_t* ctx = (netCtx_t*)context;

	ctx->pri->connStatus = NETDEF_SERVER_STATUS_ONLINE;
	ctx->pri->reconnCount = 0;
	/*mqtt topic subscription*/
	NetCtxPriSubRespDownLink(context);
	NetCtxPriSubOptDownlink(context);
	NetCtxPriSubMsgDownLink(context);
	NetCtxPriSubOTANotify(context);
	NetCtxPriSubNodeOTANotify(context);
	NetCtxPriSubRebootNotify(context);
	NetCtxPriSubHeartbeatNotify(context);
	/* Send MQTT online message */
	ctxOnlineMessage(context);
}

static void ctxConnlost(void* context, char* cause)
{
	int rc;
#if GW_NETCTX_ENABLE_LOG > 0
	CULog("WARN: ctxConnlost Fail !!!.\n");
#endif
	netCtx_t *ctx = (netCtx_t*)context;

	ctx->pri->lastServerStatusTime = CUGetUtcToCurMs();

#if GW_NETCTX_ENABLE_LOG > 0
	CULog("lastServerStatusTime %lld\n", ctx->pri->lastServerStatusTime);
#endif
	ctx->pri->connStatus = NETDEF_SERVER_STATUS_OUTLINE;
}

static void ctxOnConnectFailure(void* context, MQTTAsync_failureData* response)
{
#if GW_NETCTX_ENABLE_LOG > 0
	CULog("WARN: ConnectFailure, rc %d\n", response ? response->code : 0);
#endif
	netCtx_t * ctx = (netCtx_t*)context;

	ctx->pri->connStatus = NETDEF_SERVER_STATUS_CS_UNCONNECTE;
}

static void ctxDisconnect(void* context, MQTTAsync_successData* response) {

	CULog("WARN: mqtt client ctxDisconnect !!!");

	netCtx_t* ctx = NULL;
	ctx = (netCtx_t*)context;
	if (!ctx) {

#ifndef __WIN__
		system("reboot");
#endif
	}

	ctx->pri->connStatus = NETDEF_SERVER_STATUS_CS_UNCONNECTE;
}


static int ctxMsgReceive(void* context, char* topicName, int topicLen, MQTTAsync_message* message)
{   
	int ret = -1;

//	CULog("payload : %s", (char *)message->payload);

	if (message->payloadlen > 0) {

		NetCtxJHhandeJsonText(context, topicName, message->payloadlen, message->payload);
	}

	MQTTAsync_freeMessage(&message);
	MQTTAsync_free(topicName);

	return ret;
}

static char* ctxAssembleWillFrame(void)
{
	char buf[128] = {0};
	uint8_t ver[16] = {'\0'};
	FILE *fp;
	uint32_t freqgroup;

	srand((uint32_t)time(NULL) * 10);  
	snprintf(buf, sizeof(buf), "%d", rand());

	json_item_t* json = json_item_create(JSON_OBJECT, NULL);
	json_object_item_add_subitem(json, J_CREATE_S(T_CMD, T_WILL));
	json_object_item_add_subitem(json, J_CREATE_S(T_MID, buf));

	memset(buf, 0, sizeof(buf));
	GetTimeFormatStr(buf, sizeof(buf));
	json_object_item_add_subitem(json, J_CREATE_S("time", buf));

	fp = fopen("./f03xx/imei", "r");
	if (fp) {
		memset(buf, 0, sizeof(buf));

		fread(buf, 1, sizeof(buf), fp);
		json_object_item_add_subitem(json, J_CREATE_S("imei", buf));
		fclose(fp);
	}

	fp = fopen("./f03xx/iccid", "r");
	if (fp) {
		memset(buf, 0, sizeof(buf));

		fread(buf, 1, sizeof(buf), fp);
		json_object_item_add_subitem(json, J_CREATE_S("iccid", buf));
		fclose(fp);
	}

	json_object_item_add_subitem(json, J_CREATE_S("kbp_v", "0.0.0.1"));

	freqgroup = ConfigGetInfoFreqGroup();
	json_object_item_add_subitem(json, J_CREATE_I("freqgroup", freqgroup));

	fp = fopen("VERSION", "r");
	if (fp) {
		memset(buf, 0, sizeof(buf));

		fread(buf, 1, 100, fp);
		int ret = sscanf(buf, "%s", ver);
		json_object_item_add_subitem(json, J_CREATE_S("version", ver));
		fclose(fp);
	}

	json_object_item_add_subitem(json, J_CREATE_S("status", "disconnect"));

	uint16_t textlen = (uint16_t)json_item_eval_parse_text_len(json);
	char* text = malloc(sizeof(uint8_t) * textlen + 1);
	if (text) {
		json_item_parse_to_text(json, text);
	} else {
#ifndef __WIN__
		system("reboot");
#endif
	}

	json_item_destroy(json);

	return text;
}

bool NetCtxServiceIsOnline(void* context)
{
	netCtx_t* ctx = NULL;

	ctx = (netCtx_t*)context;
	if (ctx) {
		if (ctx->pri->connStatus == NETDEF_SERVER_STATUS_ONLINE) {

			return CLIENT_STATUS_ONLINE;
		}
	}

	return CLIENT_STATUS_OUTLINE;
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
