#ifndef __NETNTPSERVICE_H
#define __NETNTPSERVICE_H

void ntp_service(void* arg);
#include <stdbool.h>
bool NetNtpServiceInitialize(void* ctx);

#endif//!@__NETNTPSERVICE_H
