#include "src/service/uplink_service.h"
#include "src/protocol/lora_packet_codec.h"
#include "Util/CUList.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "userOptions.h"
#include "src/service/history_service.h"

typedef struct Entry {
    CULIST_ENTRY(struct Entry);
    uint64_t last_try;
    unsigned attempts;
    unsigned sent;
    uint32_t mids[UPLINK_ATTEMPTS];
    char uid[30];
    char *text;
} Entry;

typedef struct {
    Entry head;
    unsigned count;
} Queue;

static Queue live = {.head = {.next = &live.head, .prev = &live.head}};

static void discard(Queue *queue, Entry *item)
{
    CUListDel(item);
    --queue->count;
    free(item->text);
    free(item);
}

static void archive(const Entry *item)
{
#if EN_HISTORY_SQLDB
    if (!history_service_archive(item->uid, item->text)) {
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
    if (live.count >= UPLINK_LIMIT && !EN_HISTORY_SQLDB) {
        free(packet);
        fprintf(stderr, "Uplink queue full; dropping remaining packets\n");
        return false;
    }
    Entry *item = calloc(1, sizeof(*item));
    if (!item) {
        free(packet);
        fprintf(stderr, "Cannot allocate uplink entry\n");
        return false;
    }
    item->text = packet;
#if EN_HISTORY_SQLDB
    snprintf(item->uid, sizeof(item->uid), "%u-%09d", (unsigned)time(NULL), rand());
#endif
    if (online && live.count < UPLINK_LIMIT) {
        CUListAdd(&live.head, item);
        ++live.count;
    } else {
        archive(item);
        free(item->text);
        free(item);
    }
    return true;
}

void uplink_service_receive(const char *text, bool online)
{
    if (text && *text && (online || EN_HISTORY_SQLDB)) {
        lora_packet_decode_uplink(text, online, enqueue_packet);
    }
}

bool uplink_service_acknowledge(uint32_t mid)
{
    Entry *item;
    CUListForeach(&live.head, item) {
        /* Zero is a valid MID. Never match a packet that hasn't been sent. */
        for (unsigned i = 0; i < item->sent; ++i) {
            if (item->mids[i] == mid) {
                discard(&live, item);
                return true;
            }
        }
    }
    return false;
}

bool uplink_service_poll(uint64_t now, publish_packets_t publish)
{
#if EN_HISTORY_SQLDB
    history_service_poll(now, publish);
#endif
    Entry *item;
    CUListForeach(&live.head, item) {
        if (item->attempts && now - item->last_try < UPLINK_RETRY_MS) {
            continue;
        }
        if (item->attempts == UPLINK_ATTEMPTS) {
            archive(item);
            discard(&live, item);
            continue;
        }

        const char *packet = item->text;
        item->last_try = now;
        ++item->attempts;
        if (publish(&packet, 1, false, &item->mids[item->sent]) != 0) {
            return false;
        }
        ++item->sent;
        return true;
    }
    return false;
}
