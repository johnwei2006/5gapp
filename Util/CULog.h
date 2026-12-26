#ifndef CU_LOG_H
#define CU_LOG_H
#include "CommonUtil.h"
#include "../userOptions.h"

#define LOG_FILE_PATH              "/mnt/sdcard/log/"  
//#define LOG_FILE_PATH  "/home/log/"

//#define ENABLE_LOG_WRITE_TO_FILE

const char *_CULogTimeStr(void);
const char *_CULogFile(const char *file);
void _CULogPrintf(const char *fmt, ...);

#define CULog(...)  printf("%s %s: ", _CULogTimeStr(), _CULogFile(__FILE__));printf(__VA_ARGS__);printf("\n") 
//#define CULog(...) _CULogPrintf("%s %s: ", _CULogTimeStr(), _CULogFile(__FILE__));_CULogPrintf(__VA_ARGS__);_CULogPrintf("\n") 

#endif // !CU_LOG_H
