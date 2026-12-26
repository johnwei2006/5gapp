/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:DBService.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-3-12     XuHaiChun      the first version
 * 2021-3-13     XuhaiChun      implement sqlite basic function
 * 2021-12-3     XuhaiChun      refactor sqlite code function
 * 2023-3-15     XuhaiChun      update file
 */
#include "DBService.h"
#include "sqlite/sqlite3.h"
#include "CoreService.h"

#define CREATE_UP_PACKETS_TABLE "create table up_packets(uid varchar(128), msg varchar(4000), up int, ts int8)"
#define CREATE_UNUP_PACKETS_TABLE "create table unup_packets(uid varchar(128), msg varchar(4000), up int, ts int8)"

#define SQLITE_FILE "lora.db"

#define CHECK_UNUP_SPAN  10000
#define CHECK_CLEAR_SPAN 10000
#define LIMIT_RECORD_NB  100

static sqlite3* s_sql_db;

static int getDBVer(const char *dbName)
{
    char verFileName[100];
    snprintf(verFileName, sizeof(verFileName),"%s.VERSION", dbName);
    FILE *fp = fopen(verFileName, "r");
    if(fp == NULL)
    {
        return 0; //no db
    }
  
    int ver = 0;
    char buf[30];
    int n = fread(buf, 1, sizeof(buf), fp);

    if(n)
    {
        buf[n] = '\0';
        ver = atoi(buf);
    }

    fclose(fp);

    return ver;
}

static void setDBVer(const char *dbName, int ver)
{
    char verFileName[100];
    sprintf(verFileName, "%s.VERSION", dbName);
    FILE *fp = fopen(verFileName, "w");
    fprintf(fp, "%d", ver);
    fclose(fp);
}

static int execsql(sqlite3 *db, const char *sql)
{
    char *err = NULL;
  
    int ret = sqlite3_exec(db, sql, NULL, NULL, &err);
    if(ret != 0)
    {
        LOGERR("execsql %s fail, err=%s", sql, err);
    }
    return ret;
}

static sqlite3* initDB(const char* dbName)
{
    sqlite3* db = NULL;

    int dbVer = getDBVer(dbName);
    if (dbVer == 0) //´´½¨
    {
        remove(dbName);
        int ret = sqlite3_open(dbName, &db);
        if (ret != 0)
        {
            LOGERR("open db %s fail.", dbName);
            goto err;
        }

        ret = execsql(db, CREATE_UP_PACKETS_TABLE);
        if (ret != 0)
        {
            goto erropen;
        }

        ret = execsql(db, CREATE_UNUP_PACKETS_TABLE);
        if (ret != 0)
        {
            goto erropen;
        }

        setDBVer(dbName, 1);
    }
    else
    {
        sqlite3_open(dbName, &db);
    }

    return db;

erropen:
    sqlite3_close(db);
err:
    return NULL;
}

static int clearQueryCb(void* arg, int cnt, char** values, char** cols)
{
    int recordN = atoi(values[0]);

    if (recordN > LIMIT_RECORD_NB)
    {
        execsql(s_sql_db, "delete from up_packets where uid in(select uid from up_packets order by ts asc limit 100)");
    }

    return 0;
}


static void checkNeedClear()
{
    static uint64_t lastCheckTime;

    if(CUTickMS() - lastCheckTime < CHECK_CLEAR_SPAN)
    {
        return;
    }

    lastCheckTime = CUTickMS();

    char sql[1024];

    sprintf(sql, "select count(*) from up_packets");

    char *err = "";
    int ret = sqlite3_exec(s_sql_db, sql, clearQueryCb, NULL, &err);
    if(ret != 0)
    {
        LOGERR("query fail, err=%s", err);
    }
}

void DBServiceUpdateUpRecord(const char *uid, const char *msg)
{
    char sql[1024];
    sprintf(sql, "delete from unup_packets where uid = '%s'", uid);
    execsql(s_sql_db, sql);

    sprintf(sql, "insert into up_packets(uid,msg,up,ts) values('%s','%s',%d,%u)", uid, msg, 0, (uint32_t)time(NULL));
    execsql(s_sql_db, sql);
}

void DBServiceInsertUpRecord(const char *uid, const char *msg)
{
    char sql[1024];
 
    sprintf(sql, "insert into unup_packets(uid,msg,up,ts) values('%s','%s',%d,%u)", uid, msg, 0, (uint32_t)time(NULL));
    execsql(s_sql_db, sql);
}

static int queryCb(void* arg, int cnt, char**values, char**cols)  
{
    int i;
    char *uid = NULL;
    char *msg = NULL;
    //cnt = 4 
  
    for(i = 0; i < cnt; i++)
    {
        if(strcmp(cols[i], "uid") == 0)
        {
            uid = values[i];
        }

        if(strcmp(cols[i], "msg") == 0)
        {
            msg = values[i];
        }
    }

    if(uid && msg)
    {
        CSInsertUnupPacket(uid, msg);
    }
    return 0;
}

static void checkUnupPackets(void)
{
    static uint64_t lastCheckTime;

    if(CUTickMS() - lastCheckTime < CHECK_UNUP_SPAN)
    {
        return;
    }

    lastCheckTime = CUTickMS();

    LOG("check unup packets");

    char sql[1024];
  
    sprintf(sql, "select * from unup_packets order by ts asc limit 100");
    
    char *err = "";
    
    int ret = sqlite3_exec(s_sql_db, sql, queryCb, NULL, &err);

    if(ret != 0)
    {
        LOGERR("query fail, err=%s", err);
    }
}

static void dbTaskHandle(void *task)
{
    checkNeedClear();
    checkUnupPackets();
}

void DBServiceInit(void)
{
    s_sql_db = initDB(SQLITE_FILE);

    CUTask_t *task = CUTaskCreate(dbTaskHandle, 1000, 1,NULL, CU_PRIORITYLOW);
    
    if (task == NULL) {
       
        LOGERR("dbTaskHandle create failed.");
        exit(EXIT_FAILURE);

    } else {
        CUTaskSchdule(task);
    }
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
