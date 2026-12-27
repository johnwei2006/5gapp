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
#include "src/interface/history_repository.h"
#include "sqlite/sqlite3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HISTORY_FILE "lora.db"

/* The scheduler is the only owner. Never recreate a database just because
 * a legacy sidecar is missing. Both tables retain the deployed schema. */
static sqlite3 *database;

static bool execute(const char *sql)
{
    if (sqlite3_exec(database, sql, NULL, NULL, NULL) == SQLITE_OK) {
        return true;
    }
    fprintf(stderr, "History: %s\n", sqlite3_errmsg(database));
    return false;
}

static bool record(const char *sql, const char *identifier, const char *message)
{
    sqlite3_stmt *statement = NULL;
    bool ok = sqlite3_prepare_v2(database, sql, -1, &statement, NULL) == SQLITE_OK &&
              sqlite3_bind_text(statement, 1, identifier, -1, SQLITE_STATIC) == SQLITE_OK &&
              sqlite3_bind_text(statement, 2, message, -1, SQLITE_STATIC) == SQLITE_OK &&
              sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(database) == 1;
    if (!ok) {
        fprintf(stderr, "History record not updated: %s\n", sqlite3_errmsg(database));
    }
    sqlite3_finalize(statement);
    return ok;
}

bool history_database_insert_pending(const char *identifier, const char *message)
{
    return record("INSERT INTO unup_packets(uid,msg,up,ts) "
                  "VALUES(?1,?2,0,strftime('%s','now'))", identifier, message);
}

bool history_database_mark_uploaded(const char *identifier, const char *message)
{
    if (!execute("BEGIN IMMEDIATE")) {
        return false;
    }
    if (record("DELETE FROM unup_packets WHERE rowid = (SELECT rowid FROM unup_packets "
               "WHERE uid=?1 AND msg=?2 ORDER BY rowid LIMIT 1)", identifier, message) &&
        record("INSERT INTO up_packets(uid,msg,up,ts) VALUES(?1,?2,0,strftime('%s','now'))",
               identifier, message) && execute("COMMIT")) {
        return true;
    }
    execute("ROLLBACK");
    return false;
}

bool history_database_trim_uploaded(unsigned limit)
{
    char statement[192];
    snprintf(statement, sizeof(statement),
             "DELETE FROM up_packets WHERE rowid IN "
             "(SELECT rowid FROM up_packets ORDER BY ts DESC,rowid DESC LIMIT -1 OFFSET %u)", limit);
    return execute(statement);
}

void history_database_release(history_record_t *records, int count)
{
    for (int index = 0; index < count; ++index) {
        free(records[index].identifier);
        free(records[index].message);
    }
}

int history_database_load_pending(history_record_t *records, int capacity)
{
    if (!records || capacity <= 0) {
        return -1;
    }
    sqlite3_stmt *statement = NULL;
    int count = 0;
    int result = sqlite3_prepare_v2(database,
        "SELECT uid,msg FROM unup_packets WHERE uid IS NOT NULL AND msg IS NOT NULL "
        "ORDER BY ts,rowid LIMIT ?1", -1, &statement, NULL);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int(statement, 1, capacity);
    }
    if (result == SQLITE_OK) {
        while ((result = sqlite3_step(statement)) == SQLITE_ROW) {
            const char *identifier = (const char *)sqlite3_column_text(statement, 0);
            const char *message = (const char *)sqlite3_column_text(statement, 1);
            history_record_t *record = &records[count++];
            record->identifier = identifier ? strdup(identifier) : NULL;
            record->message = message ? strdup(message) : NULL;
            if (!record->identifier || !record->message) {
                result = SQLITE_NOMEM;
                break;
            }
        }
    }
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE) {
        fprintf(stderr, "History query failed (%d): %s\n", result, sqlite3_errmsg(database));
        history_database_release(records, count);
        return -1;
    }
    return count;
}

bool history_database_open(void)
{
    if (sqlite3_open(HISTORY_FILE, &database) != SQLITE_OK ||
        !execute("CREATE TABLE IF NOT EXISTS up_packets(uid varchar(128),msg varchar(4000),up int,ts int8);"
                 "CREATE TABLE IF NOT EXISTS unup_packets(uid varchar(128),msg varchar(4000),up int,ts int8)")) {
        fprintf(stderr, "Cannot initialize %s: %s\n", HISTORY_FILE, sqlite3_errmsg(database));
        return false;
    }
    return true;
}
