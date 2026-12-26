#ifndef __NETDEF_H
#define __NETDEF_H

typedef enum
{
    NETDEF_SERVER_STATUS_IDLE,            
    NETDEF_SERVER_STATUS_CS_CONNECTED,    
    NETDEF_SERVER_STATUS_CS_UNCONNECTE,
    NETDEF_SERVER_STATUS_ONLINE,         
    NETDEF_SERVER_STATUS_OUTLINE,
}NetDef_ServerStatus_t;

typedef struct netCtxPlatformCfg_st {
    uint16_t keepAliveInterval;
    uint16_t heartbeatInterval;
    const char* serverUrl;
    const char *clientid;
    const char *projectid;
    const char *gatewayid;
} netCtxPlatformCfg_t;

//对象隐藏 私有数据      
//平台连接上下文
struct netCtxPri_st;
typedef struct netCtx_st {
    netCtxPlatformCfg_t  platformCfg;
    struct netCtxPri_st *pri;
} netCtx_t;

typedef struct netCtxPayloadCfg_st {
    
    const char *msg;
    int msgLen;
    int qos;
    int retained;
    int token;
    char* topicName;
}netCtxPayloadCfg_t;

typedef signed long long    mint64_t;

#define   EVENT_RECV_UPLINK_RESP       0x01
#define   EVENT_RECV_DOWNLINK_RESP     0x02
#define   EVENT_RECV_OPTCTRL_REQ       0X03
#define   EVENT_RECV_GW_OTA_NOTIFY     0x04 
#define   EVENT_RECV_OTA_DATA          0x05
#define   EVENT_RECV_NODE_OTA_NOTIFY   0x06
#define   EVENT_RECV_GW_REBOOT_NODIFY  0x07
#define   EVENT_RECV_HEARTBEAT_RESP    0x08    

#define   ARRAY_SIZE(x)   (sizeof(x) / sizeof(x[0]))
#define   ASSERT(exp)     if(!(exp))mlog("ERROR: ASSERT FAIL!!!, %s [%s]", #exp, __func__);

#endif //!#NETDEF_H
