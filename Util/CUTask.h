#ifndef CUTASK_H
#define CUTASK_H
#include "CommonUtil.h"
#include "CUList.h"

enum CUPriority_e {
    CU_PRIORITYLOW,
    CU_PRIORITYMID,
    CU_PRIORITYHIGH
};

struct CUTask_st;

typedef void(*CUTaskEventHandler_t)(void *);

typedef struct CUTask_st {
    char repeat;
    char polled;
    enum CUPriority_e pri;
    uint64_t span;
    uint64_t execTime;
    CUTaskEventHandler_t handler;
    CUTaskEventHandler_t delayed;
    void *userdata2;
    CULIST_ENTRY(struct CUTask_st);
} CUTask_t;

void CUTaskInit(void);

void CUTaskHandle(void);

CUTask_t* CUTaskCreate(CUTaskEventHandler_t handler, uint64_t spanms, char repeat, void* arg, enum CUPriority_e pri);
void CUTaskDestroy(CUTask_t *task);
void CUTaskUnschdule(CUTask_t *task);
void CUTaskSchdule(CUTask_t *task);

typedef void(*CUTaskDelayDoFunc_t)(void *);
#define CUTaskDelayDo(a, b, c) _CUTaskDelayDo((CUTaskDelayDoFunc_t)a, b, c, CU_PRIORITYMID)
void _CUTaskDelayDo(CUTaskDelayDoFunc_t func, uint64_t delayMS, void* userdata, enum CUPriority_e pri);

#endif // !CUTASK_H
