/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetSystime.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-26     XuHaiChun      the first version
 */
#include "NetCommon.h"
#include "NetSystime.h"

static volatile mtime_t s_time = 0;

void NetSysTimePass(mtime_t ms)
{
    s_time += ms;
}

mtime_t NetSysTime(void)
{
    return s_time;
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
