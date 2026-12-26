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

#define HISTORY_FILE "lora.db"
#define REPLAY_PERIOD_MS 10000

/* The scheduler is the only owner. Never recreate a database just because
 * a legacy sidecar is missing. Both tables retain the deployed schema. */
static sqlite3 *db;

static bool execute(const char *sql)
{
    if (sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK) {
        return true;
    }
    fprintf(stderr, "History: %s\n", sqlite3_errmsg(db));
    return false;
}

static bool record(const char *sql, const char *uid, const char *msg)
{
    sqlite3_stmt *stmt = NULL;
    bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
              sqlite3_bind_text(stmt, 1, uid, -1, SQLITE_STATIC) == SQLITE_OK &&
              sqlite3_bind_text(stmt, 2, msg, -1, SQLITE_STATIC) == SQLITE_OK &&
              sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) == 1;
    if (!ok) {
        fprintf(stderr, "History record not updated: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return ok;
}

bool DBServiceInsertUpRecord(const char *uid, const char *msg)
{
    return record("INSERT INTO unup_packets(uid,msg,up,ts) "
                  "VALUES(?1,?2,0,strftime('%s','now'))", uid, msg);
}

bool DBServiceUpdateUpRecord(const char *uid, const char *msg)
{
    if (!execute("BEGIN IMMEDIATE")) {
        return false;
    }
    if (record("DELETE FROM unup_packets WHERE rowid = (SELECT rowid FROM unup_packets "
               "WHERE uid=?1 AND msg=?2 ORDER BY rowid LIMIT 1)", uid, msg) &&
        record("INSERT INTO up_packets(uid,msg,up,ts) VALUES(?1,?2,0,strftime('%s','now'))",
               uid, msg) && execute("COMMIT")) {
        return true;
    }
    execute("ROLLBACK");
    return false;
}

static void replay(void *unused)
{
    (void)unused;
    execute("DELETE FROM up_packets WHERE rowid IN "
            "(SELECT rowid FROM up_packets ORDER BY ts DESC,rowid DESC LIMIT -1 OFFSET 100)");

    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(db, "SELECT uid,msg FROM unup_packets ORDER BY ts,rowid LIMIT 100",
                                -1, &stmt, NULL);
    if (rc == SQLITE_OK) {
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            CSInsertUnupPacket((const char *)sqlite3_column_text(stmt, 0),
                               (const char *)sqlite3_column_text(stmt, 1));
        }
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "History replay: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
}

void DBServiceInit(void)
{
    if (sqlite3_open(HISTORY_FILE, &db) != SQLITE_OK ||
        !execute("CREATE TABLE IF NOT EXISTS up_packets(uid varchar(128),msg varchar(4000),up int,ts int8);"
                 "CREATE TABLE IF NOT EXISTS unup_packets(uid varchar(128),msg varchar(4000),up int,ts int8)")) {
        fprintf(stderr, "Cannot initialize %s: %s\n", HISTORY_FILE, sqlite3_errmsg(db));
        exit(EXIT_FAILURE);
    }
    CUTask_t *task = CUTaskCreate(replay, REPLAY_PERIOD_MS, 1, NULL, CU_PRIORITYLOW);
    if (!task) {
        fprintf(stderr, "Cannot create history task\n");
        exit(EXIT_FAILURE);
    }
    CUTaskSchdule(task);
}
