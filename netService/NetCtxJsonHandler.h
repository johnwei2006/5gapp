#ifndef __NETCTXJSONHANDLER_H
#define __NETCTXJSONHANDLER_H

#define T_DOWNLINK   "downlink"
#define T_UPLINK     "uplink"
#define T_KEEPALIVE  "keepalive"
#define T_HISTORY_UPLINK  "hisuplink"
#define T_FAULT     "fault"
#define T_RESP      "resp"
#define T_CMD       "cmd"
#define T_MID       "mid"
#define T_ID        "id"
#define T_CODE      "code"
#define T_WILL      "will"
#define T_OTA       "otanotify"
#define T_OTA_P     "otaPost"
#define T_STATUS    "status"
#define T_TYPE      "type"
#define T_VER       "version"
#define T_NDID      "ndId"
#define T_PERCENT   "percent"
#define T_GRSSI     "grssi"
//LORA 
#define T_TXPK      "txpk"
#define T_RXPK      "rxpk"

#define WAIT_RESP_MSG_NONE     0
#define WAIT_RESP_UPLINK       1
#define WAIT_RESP_FAULT        2

#define GW_UNCONFIRM_RESP      3
#define GW_ONLINE_MSG          4

#define GW_UNCONFIRM_OTA_RESP	    5
#define GW_UNCONFIRM_NODE_OTA_RESP  6
#define GW_UNCONFIRM_REBOOT_RESP    7
#define GW_UNCONFIRM_HISTORY_UPLINK 8
#define GW_CONFIRM_HEARTBEAT_UPLINK 9

int  NetCtxJHSendJson(netCtx_t* ctx, json_item_t* item, uint8_t type, uint8_t retained, uint8_t qos, bool freeJson);
void NetCtxJHhandeJsonText(netCtx_t* ctx, const char* cmd, int payloadlen, void* payload);
int platform_publish_packets(netCtx_t *ctx, const char *const *packets, size_t count, bool history, uint32_t *mid);
int NetCtxJsonSendUplink(netCtx_t *ctx, json_item_t *msg, const char *cmd, uint32_t *mid);
void NetCtxJsonHandlerPoll(netCtx_t* ctx);
void NetCtxJsonHandle_Init(netCtx_t* ctx);
#endif//!@__NETCTXJSONHANDLER_H
