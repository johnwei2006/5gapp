#include "src/service/history_service.h"
#include "src/interface/history_repository.h"
#include "CSLora.h"
#include "Util/CommonUtil.h"
#include "Util/CUTask.h"
#include <stdio.h>

#define HISTORY_INTERVAL_MS 10000
#define HISTORY_WINDOW 100
#define HISTORY_BATCH_SIZE 10

static history_record_t records[HISTORY_WINDOW];
static int position, count;
static uint64_t retry_at;

bool history_service_archive(const char *identifier, const char *message)
{
    return CSLoraMessageType(message) != WAVE_MESSAGE_UNCONFIRM ||
           history_database_insert_pending(identifier, message);
}

static void load_pending(void *unused)
{
    (void)unused;
    if (!history_database_trim_uploaded(HISTORY_WINDOW)) {
        fprintf(stderr, "History cleanup failed\n");
    }
    if (position == count) {
        int loaded = history_database_load_pending(records, HISTORY_WINDOW);
        position = 0;
        count = loaded > 0 ? loaded : 0;
    }
}

bool history_service_start(void)
{
    if (!history_database_open()) {
        return false;
    }
    CUTask_t *task = CUTaskCreate(load_pending, HISTORY_INTERVAL_MS, 1, NULL, CU_PRIORITYLOW);
    if (!task) {
        fprintf(stderr, "Cannot schedule history replay\n");
        return false;
    }
    CUTaskSchdule(task);
    return true;
}

void history_service_poll(uint64_t now_ms, PublishPackets publish)
{
    if (position == count || now_ms < retry_at) {
        return;
    }
    json_item_t *array = json_item_create(JSON_ARRAY, "rxpk");
    if (!array) {
        return;
    }
    int end = position;
    int selected[HISTORY_BATCH_SIZE];
    int size = 0;
    while (end < count && size < HISTORY_BATCH_SIZE) {
        json_item_t *packet = json_item_parse_from_text(records[end].message);
        if (packet && packet->type == JSON_OBJECT) {
            json_item_add_subitem(array, packet);
            selected[size++] = end;
        } else {
            json_item_destroy(packet);
            fprintf(stderr, "Invalid history record retained\n");
        }
        ++end;
    }
    if (!size) {
        json_item_destroy(array);
    } else if (publish(array, true, NULL) != 0) {
        retry_at = now_ms + HISTORY_INTERVAL_MS;
        return;
    }
    for (int index = 0; index < size; ++index) {
        history_record_t *record = &records[selected[index]];
        if (!history_database_mark_uploaded(record->identifier, record->message)) {
            fprintf(stderr, "History transfer rolled back; will reload pending record\n");
        }
    }
    history_database_release(records + position, end - position);
    position = end;
}
