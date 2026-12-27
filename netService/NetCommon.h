/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-2-15     XuHaiChun      the first version
 */
#ifndef __NETCOMMON_H
#define __NETCOMMON_H
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <errno.h>
#ifndef __WIN__
#include <sys/stat.h>
#include <sys/types.h>  
#include <dirent.h>
#include <arpa/inet.h>
#else 
#include <io.h>
#endif
#include "../Util/json.h"
#include "src/infrastructure/gateway_config.h"
#include "../Util/CULog.h"
#include "../Util/CUList.h"
#include "../mqtt/MQTTAsync.h"
#include "../Util/CommonUtil.h"
#include "../Util/CUTask.h"
#include "../lora_pkt_fwd/inc/parson.h"

#define NETASSERT(x)  if(!x) {printf("FUNC %s- LINE %d\n", __func__, __LINE__);while(1);}

#endif//!@_NETCOMMON_H
 /************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
