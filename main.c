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
#include "src/application/gateway_application.h"
#include "MonitoSoftService.h"

#ifndef __WIN__
#include <sys/resource.h>
#endif 
#if EN_APPTEST_DEBUG > 0
#include "test/httptest.h"
#endif

static void* s_MainThreadWatchdog = NULL;

extern int lpf_main(int argc, char **argv);

static void *packet_forwarder(void *unused)
{
    (void)unused;
    char program[] = "lora-gateway";
    char *argv[] = {program, NULL};
    int status = lpf_main(1, argv);
    fprintf(stderr, "Packet forwarder stopped (status=%d)\n", status);
    exit(status);
}

static void start_packet_forwarder(void)
{
    pthread_t pid;
 
    if (pthread_create(&pid, NULL, packet_forwarder, NULL) != 0) {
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
    if (ConfigLoad(path, "VERSION") != 0) {
        return EXIT_FAILURE;
    }
    if (check) {
        printf("Gateway config OK: group=%u control_hz=%u\n",
               ConfigGetInfoFreqGroup(), GetInfoCtrChannelFreq());
        return EXIT_SUCCESS;
    }
    _CULogPrintf("(Build %s) \nAPP Version: %s\n",
        __DATE__" "__TIME__, ConfigGetInfo()->version);

    CUTaskInit();
    MSServiceInit();
    if (!gateway_application_start()) {
        fprintf(stderr, "Cannot start gateway services\n");
        return EXIT_FAILURE;
    }
    start_packet_forwarder();

    CUSleepMS(1000);

    while (1) {
      
        MSFeedSoftWtdInform(s_MainThreadWatchdog);
        CUTaskHandle();
        CUSleepMS(1);
    }
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
