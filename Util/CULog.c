#include "CULog.h"
#include <stdarg.h>
#ifdef __WIN__
#include <Windows.h>
#else
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#endif

#include <pthread.h>

#include "src/infrastructure/gateway_watchdog.h"

#define SECONDS_OF_DAY         (60*60*24)

typedef struct LogItem_st {
    char *str;
    CULIST_ENTRY(struct LogItem_st);
} LogItem_t;

static FILE *g_extLogFile = NULL;
static char g_logItemListInited;
static pthread_mutex_t g_logItemListLock = PTHREAD_MUTEX_INITIALIZER;
static LogItem_t g_logItemList;

static void* s_LogThreadWatchdog = NULL;

static void CULogSetExtLogFile(const char *file)
{
    char buf[100] = {'\0'};

    if(g_extLogFile != NULL)
    {
        fclose(g_extLogFile);
        g_extLogFile = NULL;
    }

#ifndef __WIN__
    if(access(LOG_FILE_PATH,F_OK) != 0)
    {
        
    	//sprintf(buf, "mkdir %s -p", LOG_FILE_PATH);        
       // system(buf);
          CULog("Not fond log dir,creat dir!\n"); 
    }else {
	
	   g_extLogFile = fopen(file, "w");
           CULog("Open file:%s\n",file);
   }
#endif

    g_extLogFile = fopen(file, "w");
    CULog("Open file:%s\n",file); 
}

static void setupLog(void)
{
    char fileName[1024] = "LoraGateway.log";
    time_t t = time(NULL);
 //   struct tm *lt;
    static long day;
    if(day == t / SECONDS_OF_DAY) return;
    day = t / SECONDS_OF_DAY;
    strftime(fileName, sizeof(fileName), "LoraGateway-%F.txt", localtime(&t));

    char filePath[1024] = { 0 };

#ifdef __WIN__
    strcpy(filePath, fileName);
    CULogSetExtLogFile(filePath);
#else
    strcat(filePath,LOG_FILE_PATH);
    strcat(filePath, fileName);

    #ifdef ENABLE_LOG_WRITE_TO_FILE
        CULogSetExtLogFile(filePath);
    #endif
#endif
}

static uint32_t getms(void)
{
#ifdef __WIN__
    SYSTEMTIME tm;
    GetLocalTime(&tm);
    return tm.wMilliseconds;
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_usec / 1000;
#endif
}

const char *_CULogTimeStr(void)
{
    static __thread char str[1024];
    char timeStr[100];
    time_t t = time(NULL);

    struct tm local;
    strftime(timeStr, sizeof(timeStr), "%F %T", localtime_r(&t, &local));
    sprintf(str, "%s.%03u", timeStr, getms());
    return str;
}

const char *_CULogFile(const char *file)
{
    const char *tmp = strrchr(file, '\\');

    if (tmp) {
        return tmp + 1;
    }

    tmp = strrchr(file, '/');
    if (tmp) {
        return tmp + 1;
    }

    return file;
}

static void *logThread(void *p)
{
    LogItem_t *item;
    size_t outlen;

    printf("logThread start\n"); 

    s_LogThreadWatchdog = gateway_watchdog_register(WATCHDOG_OBSERVER_LOG, WATCHDOG_OBSERVER_TIMEOUT_COUNT);

    while (1) {
        gateway_watchdog_feed(s_LogThreadWatchdog);

        pthread_mutex_lock(&g_logItemListLock);
        item = CUListFirst(&g_logItemList);
        if (item) {
            CUListDel(item);
        }
        pthread_mutex_unlock(&g_logItemListLock);

        if (item == NULL) {
            CUSleepMS(1);
        } else {
            setupLog();
            outlen = strlen(item->str);
            fwrite(item->str, 1, outlen, stdout);
            if (g_extLogFile) {
                fwrite(item->str, 1, outlen, g_extLogFile);
                fflush(g_extLogFile);
            }

            free(item->str);
            free(item);
        }
    }
}

void _CULogPrintf(const char *fmt, ...)
{
    if (!g_logItemListInited) {
        g_logItemListInited = 1;
        CUListInit(&g_logItemList);
        pthread_t pid;
        pthread_create(&pid, NULL, logThread, NULL);
    }
	
	if (ENABLE_UTIL_LOG == 1) {
	    char out[10240];
	    va_list va;     //��������� �������ָ�������ָ��
	    va_start(va, fmt);//��VA_START���ʼ�������ն����VA_LIST������
	    vsnprintf(out, sizeof(out), fmt, va);
	    va_end(va);
        LogItem_t* logItem = NULL;
        logItem = malloc(sizeof(LogItem_t));
        
        if (!logItem) {
            exit(-1);
        }
    
        logItem->str = NULL;
	    logItem->str = malloc(strlen(out) + 1);
        
        if (logItem->str) {
            strcpy(logItem->str, out);
        } else {
            free(logItem);
            fprintf(stderr, "Cannot allocate log message\n");
            return;
        }
	  
	    pthread_mutex_lock(&g_logItemListLock);
	    CUListAdd(&g_logItemList, logItem);
	    pthread_mutex_unlock(&g_logItemListLock);
	}
}
