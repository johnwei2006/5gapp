#ifndef DB_SERVICE_H
#define DB_SERVICE_H
#include "Common.h"
#include "Util/CommonUtil.h"

void DBServiceInit(void);
bool DBServiceInsertUpRecord(const char *uid, const char *msg);
bool DBServiceUpdateUpRecord(const char *uid, const char *msg);

#endif // !DB_SERVICE_H
