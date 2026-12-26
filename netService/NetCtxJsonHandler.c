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
#include "NetUtil.h"
#include "NetCtxPublic.h"
#include "NetOTAService.h"
#include "../DBService.h"

#define DEF_WAITRESP_TIMEOUT			8000
#define DEF_WAITRESP_FAILURE_CNT        3  /* heartbeat max count process exit */       	    		

static pthread_mutex_t s_mx_meas = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
	char *index;
	void(*funcEntry)(void* context, int size, void* json);
} FUNCENTRY_T;

static const char* ctxGetMid(netCtx_t* ctx)
{
	return NetNumToString(ctx->pri->mid++);
}

static json_item_t* NetCtxJsonBuild(netCtx_t *ctx, const char* cmd, const char* mid, const char* to)
{
	json_item_t* json = json_item_create(JSON_OBJECT, NULL); 
	
	if (cmd) {
		
		json_object_item_add_subitem(json, J_CREATE_S(T_CMD, cmd));
	}
	
	json_object_item_add_subitem(json, J_CREATE_S(T_MID, mid ? mid : ctxGetMid(ctx)));

	return json;	
}

static void ctxOnSend(void* context, MQTTAsync_successData* response)
{
	int ret = -1;
	
	netCtx_t* ctx = (netCtx_t*)context;

	if (ctx->pri->connStatus == NETDEF_SERVER_STATUS_OUTLINE) {
		CULog("Warn: mqtt send fail.\n");
	}
}

uint32_t NetCtxGetNextMid(netCtx_t* ctx)
{
	return ctx->pri->mid;
}

int NetCtxJHSendJson(netCtx_t* ctx, json_item_t* item, uint8_t type, uint8_t retained, uint8_t qos, bool freeJson)
{  
    int rc = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;
	MQTTAsync_message pubmsg = MQTTAsync_message_initializer;

	opts.onSuccess = ctxOnSend;
	opts.context = ctx;

	uint16_t textlen = (uint16_t)json_item_eval_parse_text_len(item);

	char* text = malloc(sizeof(uint8_t) * textlen + 1);

	if (text) {
		json_item_parse_to_text(item, text);
		
		CULog("uplink msg = %s ", text);
		pubmsg.payload = text;
		pubmsg.payloadlen = strlen(text);
		pubmsg.qos = qos;
		pubmsg.retained = retained;
	} else {
		exit(EXIT_FAILURE);
	}

	if (freeJson) {

		json_item_destroy(item);
	}

	if (type == WAIT_RESP_UPLINK) {

		CULog("gateway send wait response uplink message into cloud platform");
		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_uplink, &pubmsg, &opts);

	} else if (type == WAIT_RESP_FAULT) {

		CULog("gateway fault into cloud paltform");
		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_fault_uplink, &pubmsg, &opts);

	} else if (type == GW_UNCONFIRM_RESP) {

		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_resp, &pubmsg, &opts);
		CULog("gateway downlink unconfirm resp into cloud paltform");

	} else if (type == GW_ONLINE_MSG) {

		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_will, &pubmsg, &opts);
		CULog("gateway online message into cloud paltform");

	}else if (type == GW_UNCONFIRM_OTA_RESP) {
		
 		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_ota_resp, &pubmsg, &opts);
	    CULog("gateway unconfirm ota resp message into cloud paltform");
	}
	else if (type == GW_UNCONFIRM_NODE_OTA_RESP) {
		
		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_node_ota_resp, &pubmsg, &opts);
		CULog("gateway unconfirm node ota resp message into cloud paltform");
	}
	else if (type == GW_UNCONFIRM_REBOOT_RESP) {
		
		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_reboot_resp, &pubmsg, &opts);
		CULog("gateway unconfirm gw reboot resp message into cloud paltform");
		
	}else if(type == GW_UNCONFIRM_HISTORY_UPLINK) {

		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_history_uplink, &pubmsg, &opts);
		CULog("gateway unconfirm gw off-line history message into cloud paltform");
		
	}else if (type == GW_CONFIRM_HEARTBEAT_UPLINK) {

		rc = MQTTAsync_sendMessage(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_gw_msg_heartbeat_uplink, &pubmsg, &opts);
		CULog("gateway confirm gw heartbeat keepalive message send into cloud paltform");

	}else {
		
		CULog("invaild send topic!!!");
	}

	free(text);

    return rc;
}

static int NetCtxSendWaitRespJson(netCtx_t* ctx, uint8_t type, uint32_t mid, json_item_t* json)
{
	int rc = -1;

	WaitRespMsg_t* msg =  malloc(sizeof(WaitRespMsg_t));

	if (msg) {
		msg->mid = mid;
		msg->msgType = type;
		msg->time = CUTickMS();
		
		pthread_mutex_lock(&s_mx_meas);
		CUListAdd(&ctx->pri->waitRespMsgList, msg);
		pthread_mutex_unlock(&s_mx_meas);

		rc = NetCtxJHSendJson(ctx, json, type, 0,0,true);
	}
	else {
#ifndef _WIN__
		system("reboot");
#endif
	}

	return rc;
}

static int SendUnconfirmRespJson(netCtx_t* ctx, uint8_t type,json_item_t* json)
{
	int rc = -1;

	rc = NetCtxJHSendJson(ctx, json, type, 0,1,true);

	return rc;
}

static void delWaitRespMsg(WaitRespMsg_t* msg)
{
	pthread_mutex_lock(&s_mx_meas);
	CUListDel(msg);
    pthread_mutex_unlock(&s_mx_meas);
	
	free(msg);
}

static void ctxHandleRespMsg(void* context, int size, void* arg)
{
	json_item_t* json = (json_item_t*)arg;
	json_item_t* subitem = json_item_get_subitem_by_name(json, T_MID);

	if (!subitem) {

		return;
	}

    uint32_t  mid = (uint32_t)NetStringToNum(json_item_get_string_value(subitem));
	uint8_t   msgType = WAIT_RESP_MSG_NONE;

	WaitRespMsg_t* msg;

	netCtx_t* ctx = (netCtx_t*)context;

	CUListForeach(&ctx->pri->waitRespMsgList, msg) {
	
		if (msg->mid == mid) {
		
			msgType = msg->msgType;

			delWaitRespMsg(msg);

			break;
		}

	}

	if (msgType == WAIT_RESP_UPLINK) {
#if GW_NETCTX_ENABLE_LOG > 0		
		CULog("recv uplink resp mid=%d", mid);
#endif	
		if(ctx->pri->eventHandler) {

			ctx->pri->eventHandler(ctx, EVENT_RECV_UPLINK_RESP, &mid);
		}
	}else if(msgType == GW_CONFIRM_HEARTBEAT_UPLINK) {

		ctx->pri->eventHandler(ctx, EVENT_RECV_HEARTBEAT_RESP, &mid);
	}
}

static void ctxHandleMsgDownlink(void* context, int size, void* arg)
{
	json_item_t* json = (void*)arg;
	netCtx_t* ctx = (netCtx_t*)context; 

    char* mid = json_item_get_string_value(json_item_get_subitem_by_name(json, T_MID));

	json_item_t* txpkjson = json_item_get_subitem_by_name(json, T_TXPK);
	json_item_t* resp = NetCtxJsonBuild(ctx, T_RESP, mid, NULL);

    /* Send resp into cloud paltform */
    SendUnconfirmRespJson(ctx, GW_UNCONFIRM_RESP, resp);

    CULog("send downlink resp mid=%s", mid);

    /* Send downlink into node */
    if (ctx->pri->eventHandler) {
        ctx->pri->eventHandler(ctx, EVENT_RECV_DOWNLINK_RESP, txpkjson);
    } else {        
		CULog("event send downlink resp failed.");
    }
}

static void ctxHandleOptCtrlDownlink(void* context, int size, void* arg)
{
	json_item_t* json = (json_item_t*)arg;
	netCtx_t* ctx = (netCtx_t*)context;
	const char* mid = json_item_get_string_value(json_item_get_subitem_by_name(json, T_MID));

	json_item_t* txpkjson = json_item_get_subitem_by_name(json, T_TXPK);
	json_item_t* resp = NetCtxJsonBuild(ctx, T_RESP, mid, NULL);

	SendUnconfirmRespJson(ctx, GW_UNCONFIRM_RESP, resp);

    if (ctx->pri->eventHandler) {
        ctx->pri->eventHandler(ctx, EVENT_RECV_OPTCTRL_REQ, txpkjson);
    } else {
        CULog("event recv optctrl downlink resp failed.");
    }
}

static void ctxHandleNodeOtaNotify(void* context, int size, void *arg) {

	netCtx_t* ctx = (netCtx_t*)context;

	JSON_Value* root_val = (JSON_Value*)arg;
	
	EventOTAUpgradeArg_t  OtaPara;

	if (!root_val) {
		
		return;
	}

	memset(&OtaPara, 0, sizeof(EventOTAUpgradeArg_t));
	
	OtaPara.sendtype = json_object_get_string(json_value_get_object(root_val), "sendtype");
	OtaPara.type = json_object_get_number(json_value_get_object(root_val), "type");
	OtaPara.firmware.md5 = json_object_get_string(json_value_get_object(root_val), "md5");
	
	const char* version = json_object_get_string(json_value_get_object(root_val), "version");

	printf("version %s", version);
	if (strlen(version) < VERSION_LEN_MAX){

//		memset(OtaPara.version,0, VERSION_LEN_MAX);
		strncpy(OtaPara.version, version, strlen(version) + 1);
	}
	else {
		
		return;
	}

	OtaPara.firmware.url = json_object_get_string(json_value_get_object(root_val), "url");
	OtaPara.firmware.urlLenth = (int)json_object_get_number(json_value_get_object(root_val), "urlLength");
	OtaPara.firmware.mid = json_object_get_string(json_value_get_object(root_val), "id");

	JSON_Array* array_root = json_object_get_array(json_value_get_object(root_val), "ndIds");

	OtaPara.firmware.node.addr_cnt = (uint16_t)json_array_get_count(array_root);
	
	json_item_t* resp = NetCtxJsonBuild(ctx, T_RESP, OtaPara.firmware.mid, NULL);

	SendUnconfirmRespJson(ctx, GW_UNCONFIRM_RESP, resp);

#if 0
	if (ctx->pri->OTA.startupgrate) {

		NetOTAUpdateStatus(ctx, OtaPara.type, OTA_STATUS_UPGRAD_BUSY);

		return;
	}

	ctx->pri->OTA.startupgrate = true; 
#endif

	if (IS_UPDATE_NODE_TYPE(OtaPara.type)) {
		
		CULog("OtaPara.version %s\r\n", OtaPara.version);
		LORA_UpdateSetNodeVersion(OtaPara.version, ctx);
		LORA_UpdateSetNodeType(OtaPara.type);

		LORA_UpdateSetEnd();
		Node_ClearList();

		for (uint16_t i = 0; i < OtaPara.firmware.node.addr_cnt; i++) {

			if (json_array_get_string(array_root, i)) {
				
				Node_Add2List(json_array_get_string(array_root, i));
			}

		}

		Node_Print();
		
	}
	else {
	
		return;
	}

	if (ctx->pri->eventHandler) {
	
	ctx->pri->eventHandler(ctx, EVENT_RECV_NODE_OTA_NOTIFY, &OtaPara);
	
	}else {
		CULog("event recv  Ota notify failed.");
	}
}

static void ctxHandleOtaNotify(void* context, int size, void* arg) {

	json_item_t* json = (json_item_t*)arg;
	netCtx_t* ctx = (netCtx_t*)context;

	EventOTAUpgradeArg_t  OtaPara;
	
	memset(&OtaPara, 0, sizeof(EventOTAUpgradeArg_t));
	OtaPara.sendtype = json_item_get_string_value(json_item_get_subitem_by_name(json, "sendtype"));
	OtaPara.type = json_item_get_int32_value(json_item_get_subitem_by_name(json, "type"));
	OtaPara.firmware.md5 = json_item_get_string_value(json_item_get_subitem_by_name(json, "md5"));
	memset(OtaPara.version, 0, VERSION_LEN_MAX);
	strncpy(OtaPara.version, json_item_get_string_value(json_item_get_subitem_by_name(json, "version")), VERSION_LEN_MAX);
	OtaPara.firmware.url = json_item_get_string_value(json_item_get_subitem_by_name(json, "url"));
	OtaPara.firmware.urlLenth = json_item_get_int32_value(json_item_get_subitem_by_name(json, "urlLength"));
	OtaPara.firmware.mid = json_item_get_string_value(json_item_get_subitem_by_name(json, "id"));

	json_item_t* resp = NetCtxJsonBuild(ctx, T_RESP, OtaPara.firmware.mid, NULL);

	SendUnconfirmRespJson(ctx, GW_UNCONFIRM_RESP,resp);

#if 0
	if (ctx->pri->OTA.startupgrate) {

		NetOTAUpdateStatus(ctx, ctx->pri->OTA.tOtaUpdateArg.type, OTA_STATUS_UPGRAD_BUSY);

		return;
	}
#endif

	CULog("version = % s, url = % s", OtaPara.version, OtaPara.firmware.url);

	if (ctx->pri->eventHandler) {

		ctx->pri->eventHandler(ctx, EVENT_RECV_GW_OTA_NOTIFY, &OtaPara);
	}
	else {
		CULog("event recv  Ota notify failed.");
	}

}

static void ctxHandleRebootNotify(void* context, int size, void* arg) {

	json_item_t* json = (json_item_t*)arg;
	netCtx_t* ctx = (netCtx_t*)context;

//  json_item_t* resp = NetCtxJsonBuild(ctx, T_RESP, OtaPara.firmware.mid, NULL);
	const char* mid = json_item_get_string_value(json_item_get_subitem_by_name(json, T_MID));
	json_item_t* resp = NetCtxJsonBuild(ctx, NULL, mid, NULL);
	json_object_item_add_subitem(resp, J_CREATE_S(T_STATUS, "1"));
	json_object_item_add_subitem(resp, J_CREATE_S(T_GRSSI, "28"));

	SendUnconfirmRespJson(ctx, GW_UNCONFIRM_REBOOT_RESP, resp);
	
	if (ctx->pri->eventHandler) {

		ctx->pri->eventHandler(ctx, EVENT_RECV_GW_REBOOT_NODIFY, &mid);
	}
}

static const FUNCENTRY_T s_funcentrytbl[] = {
	/* Macro definition value isn't used, eg. NS_CMD_MSG_RESP */
	{NS_CMD_MSG_RESP,      ctxHandleRespMsg},
	{NS_CMD_MSG_DOWNLINK,  ctxHandleMsgDownlink},
	{NS_CMD_OPT_DOWNLINK,  ctxHandleOptCtrlDownlink},
	{NS_CMD_GW_OTA_NOTIFY,   ctxHandleOtaNotify},
	{NS_CMD_NODE_OTA_NOTIFY, ctxHandleNodeOtaNotify},
	{NS_CMD_GW_REBOOT_NODIFY, ctxHandleRebootNotify},
	{NS_CMD_HEARTBEAT_RESP,   ctxHandleRespMsg},
};

void NetCtxJHhandeJsonText(netCtx_t* ctx, const char *cmd, int payloadlen, void *payload)
{
	json_item_t* item;
	JSON_Value* root_val;

	root_val  = json_parse_string_with_comments(payload);
	
	if (root_val) {
		
		item = json_item_parse_from_text(payload);

		if (item) {
			
			if (strcmp(cmd, ctx->pri->MqttItem_t.topic_ns_msg_resp) == 0) {
				s_funcentrytbl[0].funcEntry(ctx, payloadlen, item);
			}
			else if (strcmp(cmd, ctx->pri->MqttItem_t.topic_ns_msg_downlink) == 0) {
				s_funcentrytbl[1].funcEntry(ctx, payloadlen, item);
			}
			else if (strcmp(cmd, ctx->pri->MqttItem_t.topic_ns_opt_downlink) == 0) {
				s_funcentrytbl[2].funcEntry(ctx, payloadlen, item);
			}
			else if (strcmp(cmd, ctx->pri->MqttItem_t.topic_ns_ota_notify) == 0) {
				s_funcentrytbl[3].funcEntry(ctx, payloadlen, item);
			}
			else if (strcmp(cmd, ctx->pri->MqttItem_t.topic_ns_node_ota_nofify) == 0) {

				s_funcentrytbl[4].funcEntry(ctx, payloadlen, root_val);
			}
			else if (strcmp(cmd, ctx->pri->MqttItem_t.topic_ns_reboot_nodify) == 0) {

				s_funcentrytbl[5].funcEntry(ctx, payloadlen, item);
			}
			else if (strcmp(cmd, ctx->pri->MqttItem_t.topic_ns_heartbeat_resp) == 0) {
			
				s_funcentrytbl[6].funcEntry(ctx, payloadlen, item);
			}
			else {

				LOGERR("Warn: Invaild downlink topic.!!!");
			}
		}else {
		
			json_value_free(root_val);
			return;
		}
	}else {
	
#if GW_NETCTX_ENABLE_LOG > 0
		LOGERR("Warn:parse fail.!!!");
#endif
		return;
	}

	json_value_free(root_val);
	json_item_destroy(item);
}

int NetCtxJsonSendUplink(netCtx_t* ctx, void* msg, const char* cmd)
{
    int rc = -1;
	json_item_t* newjson;
	
	uint32_t  retMID = ctx->pri->mid;
	const char* mid = ctxGetMid(ctx);

	json_item_t* Json = (json_item_t*)msg;

	newjson = NetCtxJsonBuild(ctx, cmd, mid, NULL);

    if (newjson && Json) {

		if (strcmp(cmd, T_KEEPALIVE) != 0) {

			json_item_add_subitem(newjson, Json);
		}

		if (strcmp(cmd, T_UPLINK) == 0) {
			rc = NetCtxSendWaitRespJson(ctx, WAIT_RESP_UPLINK, retMID, newjson);
		} else if (strcmp(cmd, T_FAULT) == 0) {
			rc = NetCtxSendWaitRespJson(ctx, WAIT_RESP_FAULT, retMID, newjson);
		}else if (strcmp(cmd, T_HISTORY_UPLINK) == 0) {
			rc = SendUnconfirmRespJson(ctx, GW_UNCONFIRM_HISTORY_UPLINK, newjson);
		}else if (strcmp(cmd, T_KEEPALIVE) == 0) {
			rc = NetCtxSendWaitRespJson(ctx, GW_CONFIRM_HEARTBEAT_UPLINK, retMID, newjson);
		}
	}

	return rc;
}

void NetCtxJsonHandlerPoll(netCtx_t* ctx)
{
	int n = 0;

	WaitRespMsg_t *waitRespMsg;

	if (ctx) {
		CUListForeach(&ctx->pri->waitRespMsgList, waitRespMsg) {
			if (CUTickMS() - waitRespMsg->time >= DEF_WAITRESP_TIMEOUT) {

				if (waitRespMsg->msgType == GW_CONFIRM_HEARTBEAT_UPLINK) {
					  
					ctx->pri->waitHbRespFailCount++;
				}

				delWaitRespMsg(waitRespMsg);
		
				if (ctx->pri->waitHbRespFailCount > DEF_WAITRESP_FAILURE_CNT) {

					ctx->pri->waitHbRespFailCount = 0;
			
					CULog("WARN:waitHbRespFailCount > %d,  connStatus(%d) system exit!!!", DEF_WAITRESP_FAILURE_CNT, ctx->pri->connStatus);
					exit(EXIT_FAILURE);
				}
				
				break;
			}
		}
	}
}

void NetCtxJsonHandle_Init(netCtx_t* ctx)
{
	CUListInit(&ctx->pri->waitRespMsgList);
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
