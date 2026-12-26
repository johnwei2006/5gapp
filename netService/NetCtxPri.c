/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:  
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-25     XuHaiChun      the first version
 * 2021-4-26     XuZhenXing      the first version
 */

#include "NetCtxPri.h"
#include "NetCtxPublic.h"

static void ctxSubRespSucess(void* context, MQTTAsync_successData* response)
{
	CULog("Subscribe Server resp successed\n");
}

static void ctxSubRespFailure(void* context, MQTTAsync_failureData* response)
{
	CULog("Subscribe Server resp failure.\n");
}

int NetCtxPriSubRespDownLink(netCtx_t* ctx)
{
	int ret = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;

	opts.context = ctx;
	opts.onSuccess = ctxSubRespSucess;
	opts.onFailure = ctxSubRespFailure;

	ret = MQTTAsync_subscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_msg_resp, 0, &opts);
	if (ret != MQTTASYNC_SUCCESS) {
		CULog("Failed to start subscribe, return code %d\n", ret);
		exit(EXIT_FAILURE);
	}

	return ret;
}

int NetCtxPriUnSubRespDownLink(netCtx_t* ctx)
{
	int ret = -1;

	if (ctx->pri->MqttItem_t.Client) {
		MQTTAsync_unsubscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_msg_resp, NULL);
	}

	return ret;
}

static void ctxSubMsgSucess(void* context, MQTTAsync_successData* response)
{
	CULog("Subscribe Server downlink message successed\n");
}

static void ctxSubMsgFailure(void* context, MQTTAsync_failureData* response)
{
	CULog("Subscribe Server downlink message failure\n");
}

int NetCtxPriSubMsgDownLink(netCtx_t* ctx)
{
	int ret = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;

	opts.onSuccess = ctxSubMsgSucess;
	opts.onFailure = ctxSubMsgFailure;
	opts.context = ctx;

	ret = MQTTAsync_subscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_msg_downlink, 0,  &opts);
	if (ret != MQTTASYNC_SUCCESS) {
		CULog("Failed to start subscribe, return code %d\n", ret);
		exit(EXIT_FAILURE);
	}

	return ret;
}

int NetCtxPriUnSubmsgDownlink(netCtx_t* ctx)
{
	int ret = -1;

	if (ctx->pri->MqttItem_t.Client) {
		MQTTAsync_unsubscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_msg_downlink, NULL);
	}

	return ret;
}

static void ctxSubOTASucess(void* context, MQTTAsync_successData* response) {

	CULog("Subscribe Server otaa notify message successed\n");
}

static void ctxSubOTAFailure(void* context, MQTTAsync_failureData* response) {
	
	CULog("Subscribe Server otaa notify message failure\n");
}

static void ctxSubNodeOTASucess(void* context, MQTTAsync_successData* response) {

	CULog("Subscribe Server Node otaa notify message successed\n");
}

static void ctxSubNodeOTAFailure(void* context, MQTTAsync_failureData* response){

	CULog("Subscribe Server Node otaa notify message failure\n");
}

int NetCtxPriSubOTANotify(netCtx_t* ctx) {

	int ret = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;

	opts.onSuccess = ctxSubOTASucess;
	opts.onFailure = ctxSubOTAFailure;
	opts.context = ctx;

	ret = MQTTAsync_subscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_ota_notify, 0, &opts);
	if (ret != MQTTASYNC_SUCCESS) {
		CULog("Failed to start subscribe, return code %d\n", ret);
		exit(EXIT_FAILURE);
	}

	return ret;
}

int NetCtxPriUnSubOTANofity(netCtx_t* ctx) {

	int ret = -1;

	if (ctx->pri->MqttItem_t.Client) {
		MQTTAsync_unsubscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_ota_notify, NULL);
	}

	return ret;
}

int NetCtxPriSubNodeOTANotify(netCtx_t* ctx) {

	int ret = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;

	opts.onSuccess = ctxSubNodeOTASucess;
	opts.onFailure = ctxSubNodeOTAFailure;
	opts.context = ctx;

	ret = MQTTAsync_subscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_node_ota_nofify, 0, &opts);
	if (ret != MQTTASYNC_SUCCESS) {
		CULog("Failed to start subscribe, return code %d\n", ret);
		exit(EXIT_FAILURE);
	}

	return ret;
}

int NetCtxPriUnSubNodeOTANotify(netCtx_t* ctx) {

	int ret = -1;

	if (ctx->pri->MqttItem_t.Client) {
		MQTTAsync_unsubscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_node_ota_nofify, NULL);
	}

	return ret;
}


static void ctxSubRebootSucess(void* context, MQTTAsync_successData* response) {

	CULog("Subscribe Server reboot notify message sucessed\n");
}

static void ctxSubRebootFailure(void* context, MQTTAsync_failureData* response) {
	
	CULog("Subscribe Server reboot notify message failure\n");

	exit(EXIT_FAILURE);
}


static void ctxSubHeartbeatSucess(void* context, MQTTAsync_successData* response) {

	CULog("Subscribe Server Heartbeat resp message sucessed\n");
}

static void ctxSubHeartbeatFailure(void* context, MQTTAsync_failureData* response) {
	
	CULog("Subscribe Server Heartbeat resp message failure\n");

	exit(EXIT_FAILURE);
}

int NetCtxPriSubRebootNotify(netCtx_t* ctx) {
	
	int ret = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;

	opts.onSuccess = ctxSubRebootSucess;
	opts.onFailure = ctxSubRebootFailure;
	opts.context = ctx;

	ret = MQTTAsync_subscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_reboot_nodify, 0, &opts);
	if (ret != MQTTASYNC_SUCCESS) {
		CULog("Failed to start subscribe reboot topic, return code %d\n", ret);
		exit(EXIT_FAILURE);
	}

	return ret;
}

int NetCtxPriUnSubRebootNotify(netCtx_t* ctx) {

	int ret = -1;

	if (ctx->pri->MqttItem_t.Client) {
		MQTTAsync_unsubscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_reboot_nodify, NULL);
	}

	return ret;
}


int NetCtxPriSubHeartbeatNotify(netCtx_t* ctx) {

	int ret = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;

	opts.onSuccess = ctxSubHeartbeatSucess;
	opts.onFailure = ctxSubHeartbeatFailure;
	opts.context = ctx;

	ret = MQTTAsync_subscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_heartbeat_resp, 0, &opts);

	if (ret != MQTTASYNC_SUCCESS) {

		CULog("Failed to start subscribe heartbeat resp topic, return code %d\n", ret);

		exit(EXIT_FAILURE);
	}

	return ret;

}

int NetCtxPriUnSubHeartbeatNotify(netCtx_t* ctx) {

	int ret = -1;

	if (ctx->pri->MqttItem_t.Client) {
		MQTTAsync_unsubscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_heartbeat_resp, NULL);
	}

	return ret;
}



static void ctxSubOptSucess(void* context, MQTTAsync_successData* response)
{
	CULog("subscribe Server downlink option  successed.\n");
}

static void ctxSubOptFailure(void* context, MQTTAsync_failureData* response)
{
	CULog("subscribe Server downlink option fail.\n");
}

int NetCtxPriSubOptDownlink(netCtx_t* ctx)
{
	int ret = -1;

	MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;

	opts.onSuccess = ctxSubOptSucess;
	opts.onFailure = ctxSubOptFailure;
	opts.context = ctx;

	ret = MQTTAsync_subscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_opt_downlink, 0, &opts);
	if (ret != MQTTASYNC_SUCCESS) {
		CULog("Failed to start subscribe, return code %d\n", ret);
		exit(EXIT_FAILURE);
	}

	return ret;
}

int NetCtxPriUnSubOptDownlink(netCtx_t* ctx)
{
	int ret = -1;

	if (ctx->pri->MqttItem_t.Client) {
		MQTTAsync_unsubscribe(ctx->pri->MqttItem_t.Client, ctx->pri->MqttItem_t.topic_ns_opt_downlink, NULL);
	}

	return ret;
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
