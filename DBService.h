#ifndef DB_SERVICE_H
#define DB_SERVICE_H
#include "Common.h"
#include "Util/CommonUtil.h"

void DBServiceInit(void);
void DBServiceInsertNodeAddrRecord(const char* addrtype, const char* sn, const char* msg);
void DBServiceInsertUpRecord(const char *uid, const char *msg);
void DBServiceUpdateUpRecord(const char *uid, const char *msg);

#endif // !DB_SERVICE_H
