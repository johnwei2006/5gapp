#ifndef USER_OPTIONS_H
#define USER_OPTIONS_H

/* Log Switch */
#define M_OPTION_ENABLE_LOG             1
#define M_OPTION_ENABLE_CSLOG           1

/* Dynamic Memery Check*/
#define EN_MEMERY_DEBUG                 1

/* APP TEST DEBUG*/
#define  EN_APPTEST_DEBUG               0
/*ActWave insert queue highest priority switch enable */
#define  EN_ACT_PRIORITY                1
/* history sql_db swtich enbale*/
#define  EN_HISTORY_SQLDB               0                      

#define MFILE ""
#define mprintf _CULogPrintf
#define mlog CULog

#ifdef __WIN__
#define __mpacked 
#endif

#define  DEF_OTAA_MAXCNT      5
#define  DEF_SX1302_RESET     "/home/reset_lgw.sh start"
#define  DEF_SOFTWDT_TIMEOUT  1000  //unit ms

#endif // !USER_OPTIONS_H
