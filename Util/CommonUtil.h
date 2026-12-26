#ifndef COMMON_UTIL_H
#define COMMON_UTIL_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "../userOptions.h"

uint16_t CUSHexToChar(uint8_t ch);
uint8_t  CUSHexToAscii(uint8_t* dptr, uint8_t* sptr, uint8_t len);
char *CUStringDup(const char *str);

uint64_t CUTickMS(void);
uint64_t CUGetUtcToCurMs(void);
void CUSleepMS(int ms);
uint32_t CUGetFileSize(const char* filename);
const char* doubleToStr(double d);
char* get_local_time(char* time_str, int len, struct timeval* tv);
#if EN_MEMERY_DEBUG > 0
void *CUMalloc(size_t size, const char *file, const char *func, int ln);
void CUFree(void *mem);
void CUMemPrint(void);
#define malloc(size) CUMalloc(size, __FILE__, __FUNCTION__, __LINE__)
#define free(mem) CUFree(mem)
#endif
#include "CUTask.h"
#include "CULog.h"

#endif // !COMMON_UTIL_H
