#ifndef __NETCTXCONNECTMANAGER_H
#define __NETCTXCONNECTMANAGER_H

bool NetCtxServiceIsOnline(void* context);
void NetCtxConnectionManagerStart(netCtx_t* ctx);
void NetCtxConnectionManagerDisconnect(netCtx_t* ctx);
#endif //!@__NETCTXCONNECTMANAGER_H