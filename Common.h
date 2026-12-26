#ifndef COMMON_H
#define COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#ifndef __WIN__
#include <sys/types.h>  
#include <dirent.h>
#include <arpa/inet.h>
#endif

#include "parson.h"
#include "Util/CUList.h"
#include "Util/CULog.h"
#include "Util/json.h"
#include "Util/CommonUtil.h"

#ifndef __WIN__
#include <unistd.h>
#endif  

#define DBG_NODE  printf
#define DBG_IAP   printf
#define LOG CULog
#define LOGERR LOG
#define MPRINTF  printf

#define ARRAY_SZIE(x)  sizeof(x)/sizeof(x[0])

#endif // !COMMON_H
