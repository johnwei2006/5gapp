#include "Uplink.h"
#include "CSLora.h"
#include "CoreService.h"
#include "DBService.h"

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
    if (CSLoraMessageType(item->text) == WAVE_MESSAGE_UNCONFIRM) {
        DBServiceInsertUpRecord(item->uid, item->text);
    }
#else
    (void)item;
#endif
}

unsigned UplinkPending(void)
{
    return live.count;
}

void UplinkInsert(const char *text, bool online)
{
    if (!text || !*text || (!online && !EN_HISTORY_SQLDB)) {
        return;
    }
    json_item_t *root = json_item_parse_from_text(text);
    json_item_t *array = root ? json_item_get_subitem_by_name(root, "rxpk") : NULL;
    if (!array || array->type != JSON_ARRAY) {
        json_item_destroy(root);
        return;
    }

    for (json_item_t *rx = array->value; rx; rx = rx->next) {
        if (rx->type != JSON_OBJECT || !rx->value) {
            continue;
        }
        if (live.count >= UPLINK_LIMIT && !EN_HISTORY_SQLDB) {
            fprintf(stderr, "Uplink queue full; dropping remaining packets\n");
            break;
        }

        Entry *item = malloc(sizeof(*item));
        if (!item) {
            fprintf(stderr, "Cannot allocate uplink entry\n");
            break;
        }
        *item = (Entry){0};
        item->text = malloc((size_t)json_item_eval_parse_text_len(rx) + 1);
        if (!item->text) {
            free(item);
            fprintf(stderr, "Cannot allocate uplink payload\n");
            break;
        }
        json_item_parse_to_text(rx, item->text);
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
    }
    json_item_destroy(root);
}

bool UplinkAcknowledge(uint32_t mid)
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

#if EN_HISTORY_SQLDB
static Queue backlog = {.head = {.next = &backlog.head, .prev = &backlog.head}};

void CSInsertUnupPacket(const char *uid, const char *msg)
{
    Entry *item;
    if (!uid || !msg || !*msg || strlen(uid) >= sizeof(item->uid) ||
        backlog.count >= UPLINK_LIMIT) {
        return;
    }
    CUListForeach(&backlog.head, item) {
        if (!strcmp(uid, item->uid)) {
            return;
        }
    }
    item = malloc(sizeof(*item));
    if (!item || !(item->text = CUStringDup(msg))) {
        free(item);
        fprintf(stderr, "Cannot queue history record\n");
        return;
    }
    strcpy(item->uid, uid);
    CUListAdd(&backlog.head, item);
    ++backlog.count;
}

static void replay(uint64_t now, PublishPackets publish)
{
    static uint64_t retry_at;
    if (!backlog.count || now < retry_at) {
        return;
    }
    Entry *item, *batch[10];
    unsigned n = 0;
    json_item_t *array = json_item_create(JSON_ARRAY, "rxpk");
    if (!array) {
        return;
    }
    CUListForeach(&backlog.head, item) {
        json_item_t *rx = json_item_parse_from_text(item->text);
        if (!rx || rx->type != JSON_OBJECT) {
            json_item_destroy(rx);
            fprintf(stderr, "Invalid history record\n");
            continue;
        }
        json_item_add_subitem(array, rx);
        batch[n++] = item;
        if (n == sizeof(batch) / sizeof(batch[0])) {
            break;
        }
    }
    if (!n) {
        json_item_destroy(array);
        retry_at = now + 10000;
    } else if (publish(array, true, NULL) == 0) {
        for (unsigned i = 0; i < n; ++i) {
            DBServiceUpdateUpRecord(batch[i]->uid, batch[i]->text);
            discard(&backlog, batch[i]);
        }
    } else {
        retry_at = now + 10000;
    }
}
#endif

bool UplinkPoll(uint64_t now, PublishPackets publish)
{
#if EN_HISTORY_SQLDB
    replay(now, publish);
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

        json_item_t *array = json_item_create(JSON_ARRAY, "rxpk");
        json_item_t *rx = json_item_parse_from_text(item->text);
        if (!array || !rx) {
            json_item_destroy(array);
            json_item_destroy(rx);
            fprintf(stderr, "Cannot construct uplink packet\n");
            discard(&live, item);
            continue;
        }
        json_item_add_subitem(array, rx);
        item->last_try = now;
        ++item->attempts;
        if (publish(array, false, &item->mids[item->sent]) != 0) {
            return false;
        }
        ++item->sent;
        return true;
    }
    return false;
}
