/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-25     XuHaiChun      the first version
 * 2021-4-26     XuZhenXing     Update print messages
 * 2021-6-12     XuHaiChun      Add OTAA Base funciton
 * 2021-12-2     XuHaiChun      Add Node OTAA base function
 * 2023-12-22    XuHaiChun      Add Lora Running And Fault Monito
 * 2023-1-18     XuhaiChun      Add History Message Refactor the Code
 * 2024-11-14    XuhaiChun      Add Heartbeat Uplink Default time Use For fault-tolerant
 */
#include "gateway_application.h"
#include "platform_session.h"
#include <stdlib.h>
#include "Util/CULog.h"
#include "Util/CUTask.h"
#include "src/infrastructure/gateway_watchdog.h"
#include "src/infrastructure/ntp_service.h"
#include "src/transport/lora_forwarder_adapter.h"
#include "src/service/firmware_upgrade_service.h"
#include "src/service/gateway_health_service.h"
#include "src/service/history_service.h"
#include "src/service/uplink_service.h"

static void *observer;

static void receive_radio(void *packet)
{
    gateway_health_radio_activity();
    uplink_service_receive(packet, platform_session_online());
    free(packet);
}

static void gateway_application_poll(void *unused)
{
    (void)unused;
    static uint32_t sent;
    uint64_t now = CUTickMS();
    if (!platform_session_poll(now)) {
        CULog("Platform session could not recover");
        exit(EXIT_FAILURE);
    }
    bool online = platform_session_online();
    if (online && uplink_service_poll(now, platform_session_publish)) {
        ++sent;
    }
    gateway_health_poll(now, online, sent, platform_session_confirmed());
    gateway_watchdog_feed(observer);
}

bool gateway_application_start(void)
{
#if ENABLE_HISTORY_SQLITE
    if (!history_service_start()) {
        return false;
    }
#endif
    lora_forwarder_register(receive_radio, firmware_upgrade_receive_reply);
    if (!ntp_service_initialize() || !firmware_upgrade_initialize(platform_session_report)) {
        return false;
    }
    observer = gateway_watchdog_register(WATCHDOG_OBSERVER_GATEWAY_APPLICATION,
        WATCHDOG_OBSERVER_TIMEOUT_COUNT);
    CUTask_t *task = CUTaskCreate(gateway_application_poll, 0, 1, NULL, CU_PRIORITYLOW);
    if (!task || !observer || !platform_session_start()) {
        return false;
    }
    gateway_health_radio_activity();
    CUTaskSchdule(task);
    return true;
}
