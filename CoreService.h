#ifndef __CORESERVICE_H
#define __CORESERVICE_H

void CSInsertUnupPacket(const char* uid, const char* msg);
void CSUplinkQueueInsert(const char* str);
void CSStart(void);

#endif//!@__CORESERVICE_H