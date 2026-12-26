#ifndef __SOFTWDT_H
#define __SOFTWDT_H

#define OK                0
#define ERRORT            (-1)
#define S_Log(...)      _CULogPrintf("%s %s: ", _CULogTimeStr(), _CULogFile(__FILE__));_CULogPrintf(__VA_ARGS__);_CULogPrintf("\n") 
#define S_LOGE     S_Log

typedef struct
{
    uint8_t maxCount;
    uint8_t count;
    uint8_t enable;
    uint8_t res;
    const char* wdgName;
}SOFT_WDG_INFO_S;

typedef struct _SOFT_WDG_LIST_S
{
    SOFT_WDG_INFO_S* softWdg;
    struct _SOFT_WDG_LIST_S* nextNode;
}SOFT_WDG_LIST_S;

void watchdog_close(void);
uint32_t SOFT_WDG_Scan(void);
int SOFT_WDG_Feed(SOFT_WDG_INFO_S* swdg);
SOFT_WDG_INFO_S* SOFT_WdgCreate(const char* name, uint8_t maxCount);


#endif//!@__SOFTWDT_H
