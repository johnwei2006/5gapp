/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-16     XuHaiChun      the first version
 * 2021-5-06     XuHaiChun      add memery debug switch
 */
#include "Util/CommonUtil.h"
#include "Util/CULog.h"
#include "src/transport/downlink_queue.h"
#include "src/transport/lora_forwarder_adapter.h"

#define RECV_CONTENT  "{\"rxpk\":[{\"jver\":1,\"tmst\":4077277,\"chan\":4,\"rfch\":1,\"freq\":473.200000,\"mid\":8,\"stat\":1,\"modu\":\"LORA\",\"datr\":\"SF7BW125\",\"codr\":\"4/5\",\"rssis\":-96,\"lsnr\":12.5,\"foff\":297,\"rssi\":-96,\"size\":22, \"data\":\"QCcAAALzxT3QAQUUhQAAABN9CRUEACL/mfgBQYBB0gJCA91yA0PFAAAD\"}]}"

#ifdef __WIN__

static int simulated_frames;

int lpf_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    /* Windows debug harness: inject simulated radio uplinks and drain downlinks. */
    uint64_t last_inject = 0;
    for (;;) {
        unsigned char frame[DOWNLINK_FRAME_CAPACITY];
        int length = downlink_queue_pop(frame, sizeof(frame));
        if (length > 4) {
            CULog("tx: %s", (char *)frame + 4);
        }
        uint64_t now = CUTickMS();
        if (now - last_inject >= 2000) {
            last_inject = now;
            CULog("recv: %s", RECV_CONTENT);
            ++simulated_frames;
            lora_forwarder_receive_uplink(RECV_CONTENT);
        }
        CUSleepMS(50);
    }
}

void lora_forwarder_get_counters(int *received_count, int *valid_count, int *transmitted_count, int *invalid_count, int *unchecked_count)
{
    if (received_count) *received_count = simulated_frames;
    if (valid_count) *valid_count = simulated_frames;
    if (transmitted_count) *transmitted_count = 0;
    if (invalid_count) *invalid_count = 0;
    if (unchecked_count) *unchecked_count = 0;
}

#endif
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
