#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *identifier;
    char *message;
} history_record_t;

bool history_database_open(void);
bool history_database_insert_pending(const char *identifier, const char *message);
bool history_database_mark_uploaded(const char *identifier, const char *message);
bool history_database_trim_uploaded(unsigned limit);
/* Returns owned copies after finalizing the cursor, or -1 on error. */
int history_database_load_pending(history_record_t *records, int capacity);
void history_database_release(history_record_t *records, int count);
