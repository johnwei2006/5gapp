#include "src/service/uplink_service.h"
#include "src/protocol/lora_packet_codec.h"
#include "Util/CUList.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "userOptions.h"
#include "Util/CULog.h"
#include "src/service/history_service.h"

typedef struct uplink_entry_t {
    CULIST_ENTRY(struct uplink_entry_t);
    uint64_t last_try;
    unsigned attempts;
    unsigned sent;
    uint32_t message_ids[UPLINK_ATTEMPTS];
    char identifier[30];
    char *text;
} uplink_entry_t;

typedef struct {
    uplink_entry_t head;
    unsigned count;
} uplink_queue_t;

static uplink_queue_t live = {.head = {.next = &live.head, .prev = &live.head}};

static void discard(uplink_queue_t *queue, uplink_entry_t *item)
{
    CUListDel(item);
    --queue->count;
    free(item->text);
    free(item);
}

static void archive(const uplink_entry_t *item)
{
#if ENABLE_HISTORY_SQLITE
    if (!history_service_archive(item->identifier, item->text)) {
        fprintf(stderr, "Cannot archive uplink packet\n");
    }
#else
    (void)item;
#endif
}

unsigned uplink_service_pending(void)
{
    return live.count;
}

static bool enqueue_packet(char *packet, bool online)
{
    if (live.count >= UPLINK_LIMIT && !ENABLE_HISTORY_SQLITE) {
        free(packet);
        fprintf(stderr, "Uplink queue full; dropping remaining packets\n");
        return false;
    }
    uplink_entry_t *item = calloc(1, sizeof(*item));
    if (!item) {
        free(packet);
        fprintf(stderr, "Cannot allocate uplink entry\n");
        return false;
    }
    item->text = packet;
#if ENABLE_HISTORY_SQLITE
    snprintf(item->identifier, sizeof(item->identifier), "%u-%09d", (unsigned)time(NULL), rand());
#endif
    if (online && live.count < UPLINK_LIMIT) {
        CUListAdd(&live.head, item);
        ++live.count;
        CULog("uplink add, queusize=%u", live.count);
    } else {
        CULog("uplink archived while offline");
        archive(item);
        free(item->text);
        free(item);
    }
    return true;
}

void uplink_service_receive(const char *text, bool online)
{
    if (text && *text && (online || ENABLE_HISTORY_SQLITE)) {
        lora_packet_decode_uplink(text, online, enqueue_packet);
    }
}

bool uplink_service_acknowledge(uint32_t message_id)
{
    uplink_entry_t *item;
    CUListForeach(&live.head, item) {
        /* Zero is a valid MID. Never match a packet that hasn't been sent. */
        for (unsigned i = 0; i < item->sent; ++i) {
            if (item->message_ids[i] == message_id) {
                CULog("uplink ack received, queusize=%u", live.count - 1);
                discard(&live, item);
                return true;
            }
        }
    }
    return false;
}

bool uplink_service_poll(uint64_t now, publish_packets_t publish)
{
#if ENABLE_HISTORY_SQLITE
    history_service_poll(now, publish);
#endif
    uplink_entry_t *item;
    CUListForeach(&live.head, item) {
        if (item->attempts && now - item->last_try < UPLINK_RETRY_MS) {
            continue;
        }
        if (item->attempts == UPLINK_ATTEMPTS) {
            CULog("uplink retries exhausted; archived to history");
            archive(item);
            discard(&live, item);
            continue;
        }

        const char *packet = item->text;
        item->last_try = now;
        ++item->attempts;
        if (publish(&packet, 1, false, &item->message_ids[item->sent]) != 0) {
            return false;
        }
        ++item->sent;
        return true;
    }
    return false;
}
