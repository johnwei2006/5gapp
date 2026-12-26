/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: MonitoSoftService.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-4-1     XuHaiChun      the first version
 */
#include "Common.h"
#include "userOptions.h"
#include "./Util/SoftdWdg.h"
#include "MonitoSoftService.h"

static bool s_hw_keepalive_level_value = 0;

static CUTask_t* s_HardWdt_Task;

static void hw_keepalive_gpio_init(void) {
	
#ifndef __WIN__
	 if(access(KEEPALIVE_GPIO_PATH,F_OK) == 0) {
		 
		system(KEEPALIVE_GPIO_UNEXPORT);
	 }
	 
	 system(KEEPALIVE_GPIO_EXPORT);
	 system(KEEPALIVE_GPIO_OUT);
#endif
}

static void* DaemonmIdleTask_Scan(void *arg)
{
    static  uint64_t  curtime;
    static  uint64_t  lasttime;
	
    lasttime = CUTickMS();

    for (;;) {

        curtime = CUTickMS();
		
        if (curtime > lasttime + DEF_SOFTWDT_TIMEOUT) {
	
			lasttime = CUTickMS();
            SOFT_WDG_Scan();
        }

		CUSleepMS(SCAN_DELAY_MS);
		
	}

    return NULL;
}

static void hw_keepalive_taskHandle(void* task) {
	
//	CULog("hw keepalive task running\r\n");

	s_hw_keepalive_level_value = !s_hw_keepalive_level_value;
	
	KEEPALIVE_GPIO_LEVEL(s_hw_keepalive_level_value);
}

int MSFeedSoftWtdInform(void *arg)
{
	int ret = -1;
	SOFT_WDG_INFO_S* info = NULL;
	
	info = (SOFT_WDG_INFO_S*)arg;
	ret = SOFT_WDG_Feed(info);

	return ret;
}

void* MSServiceRegister(const char *name, uint8_t timeoutCnt)
{
	void* ret = NULL;

	ret = SOFT_WdgCreate(name, timeoutCnt);

	return ret;
}

void MSServiceInit(void)
{
    int ret;
    pthread_t fd;

	s_hw_keepalive_level_value = 0; /*initial PG.4 Gpio level value*/
	
	hw_keepalive_gpio_init();

    ret = pthread_create(&fd, NULL, DaemonmIdleTask_Scan, NULL);
    if (ret != 0) {
        LOGERR("Create DaemonmIdleTask_Scan failed, ret = %d.", ret);
        exit(EXIT_FAILURE);
    }

	CUTask_t* hw_keepalive_task  = CUTaskCreate(hw_keepalive_taskHandle, 2000, 1, NULL, CU_PRIORITYLOW);
    if (!hw_keepalive_task) {
        LOGERR("Create hw_keepalive_task failed.");
        exit(EXIT_FAILURE);
    }
    CUTaskSchdule(hw_keepalive_task);
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
