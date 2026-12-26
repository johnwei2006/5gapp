#ifndef __NETCTXPRI_H
#define __NETCTXPRI_H
#include "NetCommon.h"
#include "NetDef.h"
#include "NetNtpService.h"
#include "NetCtxUserOption.h"
#include "NetOTAService.h"
#include "../Util/crclib/crc16.h"
#include "../Util/crclib/crc8.h"
#include "../CSLora.h"
#include "../Util/CommonUtil.h"
#include "../libtools/inc/base64.h"
#include "../lora/lora_update.h"
#include "../lora/lora_firmware.h"

#ifdef __WIN__
#define access    _access
#endif
typedef void(*EventHandler_t)(netCtx_t *ctx, uint8_t evt, void *arg);
typedef void(*EventOtaHandler_t)(netCtx_t* ctx,uint32_t upgrad_time, void* arg);
typedef void(*EventMutexLock_t)(void);
typedef struct WaitRespMsg_st
{
	uint32_t mid;
	uint8_t msgType;
	uint64_t time;
	CULIST_ENTRY(struct WaitRespMsg_st);
} WaitRespMsg_t;

#define TOPIC_CAPACITY 128
typedef struct {
    MQTTAsync Client;
    MQTTAsync_connectOptions conopts;
    MQTTAsync_disconnectOptions disc_opts;
    char topic_gw_fault_uplink[TOPIC_CAPACITY];
    char topic_gw_msg_uplink[TOPIC_CAPACITY];
    char topic_gw_msg_resp[TOPIC_CAPACITY];
    char topic_gw_msg_ota_resp[TOPIC_CAPACITY];
    char topic_gw_msg_node_ota_resp[TOPIC_CAPACITY];
    char topic_gw_msg_will[TOPIC_CAPACITY];
    char topic_gw_msg_history_uplink[TOPIC_CAPACITY];
    char topic_gw_msg_reboot_resp[TOPIC_CAPACITY];
    char topic_gw_msg_heartbeat_uplink[TOPIC_CAPACITY];
    char topic_ns_msg_resp[TOPIC_CAPACITY];
    char topic_ns_msg_downlink[TOPIC_CAPACITY];
    char topic_ns_opt_downlink[TOPIC_CAPACITY];
    char topic_ns_ota_notify[TOPIC_CAPACITY];
    char topic_ns_node_ota_nofify[TOPIC_CAPACITY];
    char topic_ns_reboot_nodify[TOPIC_CAPACITY];
    char topic_ns_heartbeat_resp[TOPIC_CAPACITY];
} MqttState;

typedef struct netCtxPri_st {
    bool startConnct;
    uint8_t timezone;
    uint8_t reconnCount;
    uint32_t mid;
    uint64_t reconnTime;
    uint64_t lastServerStatusTime;
    uint32_t netdev_MonitoCount;
    NetDef_ServerStatus_t connStatus;
    WaitRespMsg_t waitRespMsgList;
    int waitHbRespFailCount;  /* heartbeat uplink no response fail count*/
    EventHandler_t eventHandler;
    EventMutexLock_t event_Lock;
    EventMutexLock_t event_UnLock;
    struct {

        OTA_STATUS  otastatus;
        bool     startdownload;
        bool     startupgrate;
        uint8_t  retriesCnt;
        uint16_t timeout;
        EventOtaHandler_t eventOtaHandler;
        EventOTAUpgradeArg_t  tOtaUpdateArg;
    }OTA;

    MqttState MqttItem_t;
} netCtxPri_t;

int NetCtxPriSubMsgDownLink(netCtx_t* ctx);
int NetCtxPriUnSubmsgDownlink(netCtx_t* ctx);

int NetCtxPriSubOTANotify(netCtx_t* ctx);
int NetCtxPriUnSubOTANofity(netCtx_t* ctx);

int NetCtxPriSubRespDownLink(netCtx_t* ctx);
int NetCtxPriUnSubRespDownLink(netCtx_t* ctx);

int NetCtxPriSubOptDownlink(netCtx_t* ctx);
int NetCtxPriUnSubOptDownlink(netCtx_t* ctx);

int NetCtxPriSubNodeOTANotify(netCtx_t* ctx);
int NetCtxPriUnSubNodeOTANotify(netCtx_t* ctx);

int NetCtxPriSubRebootNotify(netCtx_t* ctx);
int NetCtxPriUnSubRebootNotify(netCtx_t* ctx);

int NetCtxPriSubHeartbeatNotify(netCtx_t* ctx);
int NetCtxPriUnSubHeartbeatNotify(netCtx_t* ctx);


#endif//!@__NETCTXPRI_H
