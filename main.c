/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:  
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-08     XuHaiChun      the first version
 * 2021-3-11     XuHaiChun      add DBsql 
 */
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Util/CULog.h"
#include "Util/CUTask.h"
#include "Util/CommonUtil.h"
#include "src/infrastructure/gateway_config.h"
#include "src/application/gateway_application.h"
#include "src/infrastructure/gateway_watchdog.h"

#ifndef __WIN__
#include <sys/resource.h>
#endif

extern int lpf_main(int argc, char **argv);

static void *packet_forwarder_thread(void *unused)
{
    (void)unused;
    char program[] = "lora-gateway";
    char *argv[] = {program, NULL};
    int status = lpf_main(1, argv);
    fprintf(stderr, "Packet forwarder stopped (status=%d)\n", status);
    exit(status);
}

static void gateway_start_packet_forwarder(void)
{
    pthread_t thread;

    if (pthread_create(&thread, NULL, packet_forwarder_thread, NULL) != 0) {
        _CULogPrintf("Packet forwarder thread create failed.\n");
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char **argv)
{
    const bool check = argc >= 2 && strcmp(argv[1], "--check-config") == 0;
    if (argc != 1 && (!check || argc > 3)) {
        fprintf(stderr, "Usage: %s [--check-config [path]]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *path = argc == 3 ? argv[2] : "global_conf.json";
    if (gateway_config_load(path, "VERSION") != 0) {
        return EXIT_FAILURE;
    }
    if (check) {
        printf("Gateway config OK: group=%u control_hz=%u\n",
               gateway_config_frequency_group(), gateway_config_control_frequency_hz());
        return EXIT_SUCCESS;
    }
    _CULogPrintf("(Build %s) \nAPP Version: %s\n",
        __DATE__" "__TIME__, gateway_config_get()->version);

    CUTaskInit();
    if (!gateway_watchdog_initialize() || !gateway_application_start()) {
        fprintf(stderr, "Cannot start gateway services\n");
        return EXIT_FAILURE;
    }
    gateway_start_packet_forwarder();

    for (;;) {
        CUTaskHandle();
        CUSleepMS(1);
    }
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
