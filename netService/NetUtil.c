/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetUtil.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-2-23     XuHaiChun      the first version
 */
#include "NetCommon.h"
#include "NetDef.h"
#include "NetUtil.h"

char *NetNumToString(uint32_t num)
{
    static char buf[64];
    
    memset(buf, 0, sizeof(buf));
    sprintf(buf, "%d", num);
 
    return buf;
}

mint64_t NetStringToNum(const char* s) {

    if (strlen(s) == 0)
    {
        return 0;
    }
    
    bool negative = false;
    const char* end = s;
    const char* p = s + strlen(s) - 1;
    mint64_t n = 0;
    mint64_t tmpN = 0;
    uint8_t ten = 0;
    //¸ººÅ
    if (end[0] == '-')
    {
        negative = true;
        end++;
    }

    while (1)
    {
        tmpN = p[0] - '0';
        uint8_t  i;
        for (i = 0; i < ten; i++)
        {
            tmpN *= 10;
        }
        n += tmpN;

        if (p == end)
        {
            break;
        }

        ten++;
        p--;
    }
    if (negative)
    {
        return -n;
    }

    return n;

}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/