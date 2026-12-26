/*
 * CU abbreviation is Core User
 */
#include <pthread.h>

#include "../Common.h"
#include "../Config.h"
#include "CUTask.h"

static CUTask_t g_tasks;
static pthread_mutex_t g_taskLock;

void CUTaskInit(void)
{
    int ret;

    CUListInit(&g_tasks);

    if (ret = pthread_mutex_init(&g_taskLock, NULL) != 0) {
        LOGERR("Create g_taskLock failed, ret = %d.", ret);
        exit(EXIT_FAILURE);
    }
}

static void lock(void)
{
    pthread_mutex_lock(&g_taskLock);
}

static void unlock(void)
{
    pthread_mutex_unlock(&g_taskLock);
}

void CUTaskHandle(void)
{
    char quit = 1;
    CUTask_t *task;
    CUTask_t *execTask = NULL;

    lock();
    CUListForeach(&g_tasks, task) {
        task->polled = 0;
    }
    unlock();

    do {
        quit = 1;
        execTask = NULL;
        lock();
        CUListForeach(&g_tasks, task) {
            if (!task->polled && CUTickMS() - task->execTime >= task->span) {
                quit = 0;
                task->polled = 1;
                execTask = task;
                
                if (task->repeat) {
                    task->execTime = CUTickMS();
                }
                break;
            }
            task->polled = 1;
        }
        unlock();

        if (execTask) {
            if (!execTask->repeat) {
                CUTaskUnschdule(execTask);
            }
           
            execTask->handler(execTask);
        }
    } while(!quit);
}

CUTask_t *CUTaskCreate(CUTaskEventHandler_t handler, uint64_t spanms, char repeat, void *arg, enum CUPriority_e pri)
{
    CUTask_t *task = malloc(sizeof(CUTask_t));

    if (task) {
        memset(task, 0, sizeof(CUTask_t));

        task->handler = handler;
        task->span = spanms;
        task->repeat = repeat; 
        task->userdata2 = arg;
        if (pri > CU_PRIORITYHIGH) {
            pri = CU_PRIORITYHIGH;
        }
        task->pri = pri;

        return task;
    }
   
    return NULL;
}

void CUTaskDestroy(CUTask_t *task)
{
    CUTaskUnschdule(task);
    free(task);
}

void CUTaskSchdule(CUTask_t *task)
{
    CUTask_t *pNode;
    CUTask_t *ret = NULL;

    task->execTime = CUTickMS();

    lock();

    ret = CUListFirst(&g_tasks);
    
    if (ret) {
        CUListForeach(&g_tasks, pNode) {
            
            if (task == pNode) {
                
                pNode->execTime = task->execTime;

                break;
            }

            if (task->pri >= pNode->pri) {
                CUListAdd(pNode, task);
                break;
            }
        }   
    } else {
        CUListAdd(&g_tasks, task);
    }
    
    unlock();
}

void CUTaskUnschdule(CUTask_t *task)
{
    lock();
    CUListDel(task);
    unlock();
}

static void tmpHandler(void *arg)
{
    CUTask_t* task = (CUTask_t*)arg;

    void(*func)(void *);
    
    void *ud = task->userdata2;
    func = task->userdata;
    CUTaskDestroy(task);
    func(ud);
}

void _CUTaskDelayDo(CUTaskDelayDoFunc_t func, uint64_t delayMS, void *userdata, enum CUPriority_e pri)
{
    CUTask_t *task = CUTaskCreate(tmpHandler, delayMS, 0, NULL, pri);
    task->userdata = (void *)func;
    task->userdata2 = userdata;
    CUTaskSchdule(task);
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
