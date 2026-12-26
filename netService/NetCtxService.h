#ifndef __NETCTXSERVICE_H
#define __NETCTXSERVICE_H
#include "NetCommon.h"
#include "NetDef.h"
#include "NetCtxPri.h"
#include "NetCtxConnectManager.h"

netCtx_t* NetCtxServiceCreate(void);
void NetCtxServiceDestory(netCtx_t* ctx);

void NetServiceInitialize(netCtx_t* ctx);
int NetCtxSetPlatformCfg(netCtx_t* ctx, netCtxPlatformCfg_t* cfg);

void NetCtxSetEventHandler(netCtx_t* ctx, EventHandler_t eventHandleFunc);
void NetCtxServiceBackPoll(netCtx_t* ctx);
void NetCtxServiceHandlePoll(netCtx_t* ctx);
#endif //!#__NETCTXSERVICE_H
