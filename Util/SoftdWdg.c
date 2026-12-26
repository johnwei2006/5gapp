/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: SoftWdg.C
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-4-1     XuHaiChun      the first version
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#ifndef __WIN__
#include <sys/ioctl.h>
#include <unistd.h>
#include <linux/types.h>
#include <linux/watchdog.h>
#endif

#include "CULog.h"
#include "SoftdWdg.h"

SOFT_WDG_LIST_S *sg_wdgList = NULL;
static char *TAG = "Thread";

static int wdt_fd = -1;

static int check_watchdog(void)
{
    int i;
    int ret;
    int wdt_timeout = 8;

#ifndef __WIN__
    if (wdt_fd >= 0)
        return 0;

    wdt_fd = open("/dev/watchdog", O_WRONLY);
    if (wdt_fd < 0) {
        CULog("Open hardware watchdog error!");
        return -1;
    }

    /* Setting watchdog timeout for 8s */
    for (i = 0; i < 10; i++) {
        ret = ioctl(wdt_fd, WDIOC_SETTIMEOUT, &wdt_timeout);
        if (ret != 0) {
            CULog("Set hardware watchdog timeout error!");
            continue;
        } else
            break;
    }

#endif
    return 0;
}

uint32_t SOFT_WDG_Enable(SOFT_WDG_INFO_S *swdg)
{    
    swdg->enable = 1;
    return OK;
}

uint32_t SOFT_WDG_Disable(SOFT_WDG_INFO_S *swdg)
{
    swdg->enable = 0;
    return OK;
}

int SOFT_WDG_Feed(SOFT_WDG_INFO_S *swdg)
{
    if(!swdg)
        return ERRORT;
    swdg->count = 0;
    return OK;
}

SOFT_WDG_INFO_S *SOFT_WdgCreate(const char *name, uint8_t maxCount)
{
    SOFT_WDG_LIST_S *node = NULL, *nextNode = NULL, *newNode = NULL;
    SOFT_WDG_INFO_S *swdg = (SOFT_WDG_INFO_S *)malloc(sizeof(SOFT_WDG_INFO_S));
    if(!swdg)
        goto __failed;

    memset(swdg, 0, sizeof(SOFT_WDG_INFO_S));
    swdg->wdgName = name;
    swdg->enable = 1;
    swdg->maxCount = maxCount;

    if(!sg_wdgList)
    {
        sg_wdgList = (SOFT_WDG_LIST_S *)malloc(sizeof(SOFT_WDG_LIST_S));
        if(!sg_wdgList)
            goto __failed;
        sg_wdgList->softWdg = swdg;
        sg_wdgList->nextNode = NULL;
    }
    else
    {
        node = sg_wdgList;

        while (node)
        {
            nextNode = node->nextNode;
            if (!nextNode)
            {
                break;
            }
            node = nextNode;
        }

        newNode = (SOFT_WDG_LIST_S*)malloc(sizeof(SOFT_WDG_LIST_S));
        if (!newNode)
            goto __failed;
        newNode->softWdg = swdg;
        newNode->nextNode = NULL;
       
        node->nextNode = newNode;

    }
    return swdg;
    __failed:
    S_LOGE("SOFT_WdgCreate failed\r\n");
    return NULL;
}

uint32_t SOFT_WDG_Scan(void)
{
    int ret;
    SOFT_WDG_LIST_S* node = NULL;
    node = sg_wdgList;
#ifndef __WIN__
    ret = check_watchdog();

    while (node) {
        if (node->softWdg) {
            if (node->softWdg->count > node->softWdg->maxCount) {
                CULog("[%s][%s]: time out!\n", TAG, node->softWdg->wdgName);

                /* Unlimit loop, waitting hardware watchdog reset */
                while (1) {
                    system("reboot");
                }
            }

            node->softWdg->count++;
        }

        node = node->nextNode;
    }

    /* Feed hardware watchdog */
    if (ret == 0)
        ioctl(wdt_fd, WDIOC_KEEPALIVE, NULL);
#endif
    return OK;
}

void watchdog_close(void)
{
#ifndef __WIN__
    int wdt_close = WDIOS_DISABLECARD;

    if (wdt_fd >= 0) {
        ioctl(wdt_fd, WDIOC_SETOPTIONS, &wdt_close);
        close(wdt_fd);
    }
#endif
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
