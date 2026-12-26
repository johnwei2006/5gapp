/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:  
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-08     XuHaiChun      the first version
 * 2021-3-11     XuHaiChun      add DBsql 
 */
#include "Common.h"
#include "Config.h"
#include "DBService.h"
#include "CoreService.h"
#include "MonitoSoftService.h"

#ifndef __WIN__
#include <sys/resource.h>
#endif 
#if EN_APPTEST_DEBUG > 0
#include "test/httptest.h"
#endif

static void* s_MainThreadWatchdog = NULL;

extern void* lpf_main(void*);

static void startLPF(void)
{
    pthread_t pid;
 
    if (pthread_create(&pid, NULL, lpf_main, (void*)NULL) != 0) {
        _CULogPrintf("Packet forwarder thread create failed.\n");
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    ConfigInit();
    _CULogPrintf("(Build %s) \nAPP Version: %s\n",
        __DATE__" "__TIME__, ConfigGetInfo()->version);

    CUTaskInit();
#if EN_HISTORY_SQLDB > 0
    DBServiceInit();
#endif
    MSServiceInit();
    CSStart();

    startLPF();

    CUSleepMS(1000);

    while (1) {
      
        MSFeedSoftWtdInform(s_MainThreadWatchdog);
        CUTaskHandle();
        CUSleepMS(1);
    }
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
