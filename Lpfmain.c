/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-16     XuHaiChun      the first version
 * 2021-5-06     XuHaiChun      add memery debug switch
 */
#include "Common.h"
#include "src/transport/downlink_queue.h"
#include "src/transport/lora_forwarder_adapter.h"
#include "userOptions.h"

#define RECV_CONTENT  "{\"rxpk\":[{\"jver\":1,\"tmst\":4077277,\"chan\":4,\"rfch\":1,\"freq\":473.200000,\"mid\":8,\"stat\":1,\"modu\":\"LORA\",\"datr\":\"SF7BW125\",\"codr\":\"4/5\",\"rssis\":-96,\"lsnr\":12.5,\"foff\":297,\"rssi\":-96,\"size\":22, \"data\":\"QCcAAALzxT3QAQUUhQAAABN9CRUEACL/mfgBQYBB0gJCA91yA0PFAAAD\"}]}"

#ifdef __WIN__

void* lpf_main(void* arg)
{
    uint64_t lastSendTime = 0;

    while (1)
    {
        if (CUTickMS() - lastSendTime > 200)
        {
            lastSendTime = CUTickMS();
         
#if EN_MEMERY_DEBUG > 0
            lora_forwarder_receive_uplink(RECV_CONTENT);
         //  CUMemPrint();
#endif
        }


        CUSleepMS(2000);

    }
}

void lora_forwarder_get_counters(int* rxnb, int* rxok, int* txok)
{
    
}

#endif
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
