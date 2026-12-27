/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: MonitoSoftService.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-4-1     XuHaiChun      the first version
 */
#include <pthread.h>
#include "userOptions.h"
#include "Util/CULog.h"
#include "Util/CUTask.h"
#include "Util/SoftdWdg.h"
#include "src/infrastructure/gateway_watchdog.h"

static bool gpio_level;

static void *watchdog_scan(void *unused)
{
    (void)unused;
    uint64_t last_scan_ms = CUTickMS();
    for (;;) {
        uint64_t now_ms = CUTickMS();
        if (now_ms - last_scan_ms > SOFTWARE_WATCHDOG_TIMEOUT_MS) {
            last_scan_ms = now_ms;
            SOFT_WDG_Scan();
        }
        CUSleepMS(WATCHDOG_SCAN_INTERVAL_MS);
    }
    return NULL;
}

static void watchdog_toggle_gpio(void *unused)
{
    (void)unused;
    gpio_level = !gpio_level;
    KEEPALIVE_GPIO_LEVEL(gpio_level);
}

int gateway_watchdog_feed(void *observer)
{
    return SOFT_WDG_Feed(observer);
}

void *gateway_watchdog_register(const char *name, uint8_t timeout_count)
{
    return SOFT_WdgCreate(name, timeout_count);
}

bool gateway_watchdog_initialize(void)
{
#ifndef __WIN__
    if (access(KEEPALIVE_GPIO_PATH, F_OK) == 0) {
        system(KEEPALIVE_GPIO_UNEXPORT);
    }
    system(KEEPALIVE_GPIO_EXPORT);
    system(KEEPALIVE_GPIO_OUT);
#endif
    pthread_t worker;
    if (pthread_create(&worker, NULL, watchdog_scan, NULL) != 0) {
        CULog("Cannot start watchdog scan");
        return false;
    }
    pthread_detach(worker);
    CUTask_t *task = CUTaskCreate(watchdog_toggle_gpio, 2000, 1, NULL, CU_PRIORITYLOW);
    if (!task) {
        CULog("Cannot schedule watchdog");
        return false;
    }
    CUTaskSchdule(task);
    return true;
}
