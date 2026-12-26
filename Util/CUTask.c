/* Producers may schedule from any thread. Only the main loop runs handlers
 * and destroys tasks. A detached task has both links set to NULL. */
#include <pthread.h>
#include "CUTask.h"

static CUTask_t tasks;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void CUTaskInit(void)
{
    CUListInit(&tasks);
}

static void detach(CUTask_t *task)
{
    if (task->next) {
        CUListDel(task);
        task->next = task->prev = NULL;
    }
}

void CUTaskHandle(void)
{
    pthread_mutex_lock(&lock);
    CUTask_t *task;
    CUListForeach(&tasks, task) {
        task->polled = 0;
    }

    for (;;) {
        uint64_t now = CUTickMS();
        CUListForeach(&tasks, task) {
            if (!task->polled && now - task->execTime >= task->span) {
                break;
            }
        }
        if (task == &tasks) {
            break;
        }
        task->polled = 1;
        if (task->repeat) {
            task->execTime = now;
        } else {
            detach(task);
        }
        pthread_mutex_unlock(&lock);
        task->handler(task);
        pthread_mutex_lock(&lock);
    }
    pthread_mutex_unlock(&lock);
}

CUTask_t *CUTaskCreate(CUTaskEventHandler_t handler, uint64_t spanms,
                       char repeat, void *arg, enum CUPriority_e pri)
{
    CUTask_t *task = malloc(sizeof(*task));
    if (task) {
        *task = (CUTask_t){
            .handler = handler, .span = spanms, .repeat = repeat,
            .userdata2 = arg, .pri = pri > CU_PRIORITYHIGH ? CU_PRIORITYHIGH : pri
        };
    }
    return task;
}

void CUTaskDestroy(CUTask_t *task)
{
    CUTaskUnschdule(task);
    free(task);
}

void CUTaskSchdule(CUTask_t *task)
{
    pthread_mutex_lock(&lock);
    task->execTime = CUTickMS();
    if (!task->next) {
        CUTask_t *at;
        CUListForeach(&tasks, at) {
            if (task->pri > at->pri) {
                break;
            }
        }
        /* Also inserts when at is the sentinel (lowest priority). */
        CUListAdd(at, task);
    }
    pthread_mutex_unlock(&lock);
}

void CUTaskUnschdule(CUTask_t *task)
{
    pthread_mutex_lock(&lock);
    detach(task);
    pthread_mutex_unlock(&lock);
}

static void run_once(void *arg)
{
    CUTask_t *task = arg;
    CUTaskDelayDoFunc_t func = task->delayed;
    void *data = task->userdata2;
    free(task); /* Already detached under the scheduler lock. */
    func(data);
}

void _CUTaskDelayDo(CUTaskDelayDoFunc_t func, uint64_t delayMS, void *data, enum CUPriority_e pri)
{
    CUTask_t *task = CUTaskCreate(run_once, delayMS, 0, data, pri);
    if (!task) {
        fprintf(stderr, "Cannot allocate deferred task\n");
        exit(EXIT_FAILURE);
    }
    task->delayed = func;
    CUTaskSchdule(task);
}
