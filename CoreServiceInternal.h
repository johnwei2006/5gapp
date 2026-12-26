/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: CoreServiceInternal.h
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-3-2     XuHaiChun      the first version
 */
#ifndef _CORESERVICEINTERNAL_H
#define _CORESERVICEINTERNAL_H
#include "Common.h"
#include "Config.h"
#include "Util/MD5.h"
#include "./Util/SoftdWdg.h"
#include "DBService.h"
#include "netService/NetCtxPublic.h"
#include "Util/list.h"

typedef struct
{
    netCtx_t* Ctx;
    const char* name_object;
    uint32_t downCount;
    uint32_t upCount;
    uint32_t upACKCount;
    netCtxPayloadCfg_t tMqttpayload;
    struct {
        uint32_t lora_keepalive_time;
    }lora;
#if 0
    struct {
        char gotCoord;
        struct coord_s coord;
        struct lgw_conf_rxrf_s rfConfs[2];
        struct lgw_conf_rxif_s ifConfs[8];
    }lora;
#endif
}CoreService_t;

extern CoreService_t	 g_tCoreService;

#endif//!@_CORESERVICEINTERNAL_H
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
