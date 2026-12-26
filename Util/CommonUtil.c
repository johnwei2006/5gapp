/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: CommonUtil.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-6      XuHaiChun      the first version
 */
#include "CommonUtil.h"
//#include "Util/json.h"
#include <pthread.h>
#include "CUList.h"
#ifdef __WIN__
#include <Windows.h>
#else
#include <unistd.h>
#include <sys/time.h>
#include <sys/stat.h>  
#include <sys/types.h>
#endif

uint16_t CUSHexToChar(uint8_t ch)
{
    uint8_t temp;

    temp = ch & 0x0f;

    if (temp <= 0x09) {
        temp = '0' + temp;
    }
    else {
        temp = 'a' + temp - 0x0a;
    }
    return temp;
}

uint8_t CUSHexToAscii(uint8_t* dptr, uint8_t* sptr, uint8_t len)
{
    uint8_t i;
    uint8_t stemp;

    for (i = 1; i <= len; i++) {
        stemp = *sptr++;
        *dptr++ = CUSHexToChar(stemp / 10);
        *dptr++ = CUSHexToChar(stemp % 10);
    }
    return (2 * len);
}


char *CUStringDup(const char *str) 
{
    char* dup = NULL;
    
    dup = malloc(strlen(str) + 1);

    if (dup) {
        
        strcpy(dup, str);

        return dup;
    }
 
    return NULL;
}

uint64_t CUTickMS(void)
{
#ifdef __WIN__
    return GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t n = ts.tv_sec * 1000;
    n += ts.tv_nsec / 1000000UL;
    return n;
#endif
}

void CUSleepMS(int ms)
{
#ifdef __WIN__
    Sleep(ms);
#else
    usleep(1000 * ms);
#endif
}

uint64_t CUGetUtcToCurMs(void) {
    
#ifdef __WIN__
    return time(NULL) * 1000;
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);

    return (uint64_t)tv.tv_sec * 1000 + (uint64_t)tv.tv_usec / 1000;
#endif
}

const char* doubleToStr(double d)
{
    static char str[100];
    snprintf(str, sizeof(str), "%f", d);
    return str;
}

char* get_local_time(char* time_str, int len, struct timeval* tv)
{
    struct tm* localtm;
    char time_string[40];
    long milliseconds;
#if 0
    //gettimeofday(&tv, NULL);
    localtm = localtime(&tv->tv_sec);
    strftime(time_string, sizeof(time_string), "%Y\\%m\\%d %H-%M-%S", localtm); //Format: 2018\12\09 10-52-28.302

    milliseconds = tv->tv_usec / 1000;

    /* 以秒为单位打印格式化后的时间日期，小数点后为毫秒。*/
    snprintf(time_str, len, "%s.%03ld", time_string, milliseconds);
#endif
    return time_str;
}

typedef struct MemItem_st
{
    const char *file;
    const char *func;
    int ln;
    void *realMem;
    CULIST_ENTRY(struct MemItem_st);
}MemItem_t;

static pthread_mutex_t s_memlistLock = PTHREAD_MUTEX_INITIALIZER;
static char s_memlstInited;
static MemItem_t s_memlist;

#if EN_MEMERY_DEBUG > 0
#undef malloc
#undef free

void *CUMalloc(size_t size, const char *file, const char *func, int ln)
{
    if (!s_memlstInited) {
        pthread_mutex_lock(&s_memlistLock);
        CUListInit(&s_memlist);
        pthread_mutex_unlock(&s_memlistLock);
        s_memlstInited = 1;
    }

    MemItem_t *item = malloc(sizeof(MemItem_t));
    if (item) {
        item->file = file;
        item->func = func;
        item->ln = ln;
        item->realMem = malloc(size);

        if (item->realMem) {
            pthread_mutex_lock(&s_memlistLock);
            CUListAdd(&s_memlist, item);
            pthread_mutex_unlock(&s_memlistLock);

            return item->realMem;
        } else {
            free(item);
        }
    }
 
    return NULL;
}

void CUFree(void *mem)
{
    MemItem_t *item;

    pthread_mutex_lock(&s_memlistLock);
    CUListForeach(&s_memlist, item) {
        if (item->realMem == mem) {
            CUListDel(item);
            free(item->realMem);
            free(item);
            break;
        }
    }
    pthread_mutex_unlock(&s_memlistLock);
}

void CUMemPrint(void)
{
    printf("MEM ###############################################\n");
    MemItem_t *item;
    pthread_mutex_lock(&s_memlistLock);
    CUListForeach(&s_memlist, item)
    {
          printf("%s-%s[%d]\n", _CULogFile(item->file), item->func, item->ln);
    }
    pthread_mutex_unlock(&s_memlistLock);
    printf("###################################################\n");
}
#endif 

uint32_t CUGetFileSize(const char *filename) {
    
    uint32_t filesize = 0;
    
    if (filename) {
        
#ifdef __WIN__
         FILE* fp = fopen(filename, "r");
         
         if (!fp) {
            
             exit(EXIT_FAILURE);
         }

         fseek(fp, 0, SEEK_END);
         filesize = ftell(fp);
         fclose(fp);
#else 
        struct stat filebuf;
        stat(filename, &filebuf);
        filesize = filebuf.st_size;
#endif
    }
    else {
       
        exit(EXIT_FAILURE);
    }

    return  filesize;
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
