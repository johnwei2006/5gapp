#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "CSLora.h"
#include "Uplink.h"
#include "Util/CUTask.h"
#include "netService/OtaFile.h"
#include "lora/lora_firmware.h"
#include "Util/crclib/crc16.h"

const char *_CULogFile(const char *path) { return path; }

static void check_downlink(void)
{
    unsigned char dst[CS_DOWNLINK_CAPACITY] = {0xaa};
    assert(!CSLoraLPFAddTxpk(NULL));
    assert(!CSLoraLPFAddTxpk("[]"));
    assert(!CSLoraLPFAddTxpk("{\"prea\":8}}"));
    assert(CSLoraLPFAddTxpk("{\"id\":1}"));
    assert(CSLoraLPFAddTxpk("{\"id\":2}"));
    assert(CSLoraLPFAddTxpk("{\"prea\":8}"));
    assert(CSLoraLPFRecv(NULL, 1) == -1);
    const char expected[] = "{\"txpk\":{\"prea\":8}}";
    int n = 4 + (int)strlen(expected);
    assert(CSLoraLPFRecv(dst, n) == -1 && dst[0] == 0xaa);
    assert(CSLoraLPFRecv(dst, n + 1) == n);
    assert(memcmp(dst, "\x02\x00\x00\x03", 4) == 0);
    assert(strcmp((char *)dst + 4, expected) == 0);
    for (int i = 1; i <= 2; ++i) {
        assert(CSLoraLPFRecv(dst, sizeof(dst)) > 0);
        char want[64];
        snprintf(want, sizeof(want), "{\"txpk\":{\"id\":%d}}", i);
        assert(!strcmp((char *)dst + 4, want));
    }
    assert(CSLoraLPFRecv(dst, sizeof(dst)) == -1);
    char big[CS_DOWNLINK_CAPACITY + 1];
    memset(big, ' ', sizeof(big));
    memcpy(big, "{}", 2);
    big[sizeof(big)-1] = '\0';
    assert(!CSLoraLPFAddTxpk(big));
    for (unsigned i = 0; i < CS_DOWNLINK_LIMIT; ++i) {
        assert(CSLoraLPFAddTxpk("{}"));
    }
    assert(!CSLoraLPFAddTxpk("{}"));
    for (unsigned i = 0; i < CS_DOWNLINK_LIMIT; ++i) {
        assert(CSLoraLPFRecv(dst, sizeof(dst)) > 0);
    }
    assert(CSLoraDownCount() == CS_DOWNLINK_LIMIT + 3);
    assert(!CSLoraMessageType("{}"));
    assert(!CSLoraMessageType("{\"data\":\"QA==\"}"));
    assert(!CSLoraMessageType("{\"data\":\"QAAAAAAAAAAAACA=\"}"));
    assert(CSLoraMessageType("{\"data\":\"QAAAAAAAAAAAAAA=\"}") == WAVE_MESSAGE_UNCONFIRM);
    puts("PASS downlink: priority, FIFO, exact capacity, malformed data, queue cap");
}

#define PER_THREAD 40
static void *produce(void *arg)
{
    int base = *(int *)arg;
    for (int i = 0; i < PER_THREAD; ++i) {
        char packet[32];
        snprintf(packet, sizeof(packet), "{\"n\":%d}", base + i);
        assert(CSLoraLPFAddTxpk(packet));
    }
    return NULL;
}

static void concurrent(void)
{
    pthread_t producers[4];
    int bases[4];
    bool seen[4 * PER_THREAD] = {false};
    for (int i = 0; i < 4; ++i) {
        bases[i] = i * PER_THREAD;
        assert(!pthread_create(&producers[i], NULL, produce, &bases[i]));
    }
    unsigned received = 0;
    uint64_t start = CUTickMS();
    while (received < sizeof(seen)/sizeof(seen[0])) {
        unsigned char dst[128];
        assert(CUTickMS() - start < 5000);
        if (CSLoraLPFRecv(dst, sizeof(dst)) > 0) {
            int id;
            assert(sscanf((char *)dst + 4, "{\"txpk\":{\"n\":%d}}", &id) == 1);
            assert(id >= 0 && id < 4 * PER_THREAD && !seen[id]);
            seen[id] = true;
            ++received;
        }
    }
    for (int i = 0; i < 4; ++i) {
        assert(!pthread_join(producers[i], NULL));
    }
    puts("PASS concurrent downlink: 4 producers, 160 unique frames");
}

static unsigned calls;
static int publish(json_item_t *array, bool history, uint32_t *mid)
{
    assert(!history && !strcmp(array->name, "rxpk"));
    assert(json_item_get_subitem_count(array) == 1);
    assert(json_item_get_subitem_by_index(array, 0)->type == JSON_OBJECT);
    json_item_destroy(array);
    *mid = calls++;
    return 0;
}

static int reject(json_item_t *array, bool history, uint32_t *mid)
{
    publish(array, history, mid);
    return -1;
}

static void check_uplink(void)
{
    const char *pair = "{\"rxpk\":[{\"n\":1},{\"n\":2}]}";
    UplinkInsert(pair, false);
    UplinkInsert("{}", true);
    UplinkInsert("{\"rxpk\":1}", true);
    assert(UplinkPending() == 0);
    UplinkInsert(pair, true);
    assert(UplinkPending() == 2 && !UplinkAcknowledge(0));
    assert(UplinkPoll(0, publish));
    assert(UplinkAcknowledge(0) && UplinkPending() == 1);
    assert(!UplinkAcknowledge(0));
    assert(UplinkPoll(1, publish));
    assert(!UplinkPoll(UPLINK_RETRY_MS, publish));
    assert(UplinkPoll(1 + UPLINK_RETRY_MS, publish));
    assert(UplinkAcknowledge(1) && !UplinkAcknowledge(2));
    assert(UplinkPending() == 0 && calls == 3);
    UplinkInsert(pair, true);
    assert(!UplinkPoll(0, reject) && !UplinkAcknowledge(3));
    assert(UplinkPoll(0, publish) && UplinkAcknowledge(4));
    assert(UplinkPoll(2000, publish));
    assert(UplinkPoll(4000, publish));
    assert(!UplinkPoll(6000, publish) && UplinkPending() == 0);
    char many[4096] = "{\"rxpk\":[";
    for (unsigned i = 0; i < 300; ++i) {
        strcat(many, i ? ",{\"n\":1}" : "{\"n\":1}");
    }
    strcat(many, "]}");
    UplinkInsert(many, true);
    assert(UplinkPending() == UPLINK_LIMIT);
    for (unsigned i = 0; i < UPLINK_LIMIT; ++i) {
        assert(UplinkPoll(0, publish) && UplinkAcknowledge(calls - 1));
    }
    assert(!UplinkPending());
    puts("PASS uplink: offline, MID zero, late ACK, retries, rejected publish, 300-packet input");
}

static int order;
static void record(void *arg) { order = order * 10 + *(int *)arg; }
static void tick(void *arg) { record(((CUTask_t *)arg)->userdata2); }

static void scheduler(void)
{
    CUTaskInit();
    int one = 1, two = 2, three = 3;
    CUTaskDelayDo(record, 0, &one);
    CUTaskDelayDo(record, 0, &two);
    CUTask_t *task = CUTaskCreate(tick, 0, 1, &three, CU_PRIORITYLOW);
    CUTaskSchdule(task);
    CUTaskSchdule(task);
    CUTaskHandle();
    assert(order == 123);
    CUTaskHandle();
    assert(order == 1233);
    CUTaskDestroy(task);
    CUTaskHandle();
    assert(order == 1233);
    puts("PASS scheduler: deferred FIFO, low-priority tail, idempotent reschedule");
}

static void firmware(void)
{
    crc16_table_init();
    assert(!LORA_FirmwareOpen("missing"));
    uint8_t src[256], block[128];
    for (size_t i = 0; i < sizeof(src); ++i) {
        src[i] = (uint8_t)i;
    }
    const unsigned lengths[] = {1, 127, 128, 129, 256};
    for (size_t i = 0; i < sizeof(lengths)/sizeof(lengths[0]); ++i) {
        unsigned len = lengths[i];
        FILE *fp = fopen("firmware", "wb");
        assert(fp && fwrite(src, 1, len, fp) == len && fclose(fp) == 0);
        assert(LORA_FirmwareOpen("firmware"));
        assert(LORA_FirmwareGetCRC() == crc16_cyc_cal(0xffff, src, len));
        assert(!LORA_FirmwareReadPkg(0, block));
        assert(remove("firmware") == 0);
        for (unsigned pos = 0; pos < len; pos += 128) {
            unsigned size = len - pos < 128 ? len - pos : 128;
            assert(LORA_FirmwareReadPkg(1 + pos/128, block) == size);
            assert(!memcmp(src + pos, block, size));
            for (unsigned j = size; j < 128; ++j) {
                assert(block[j] == 0);
            }
        }
        assert(!LORA_FirmwareReadPkg(LORA_FirmwareGetPkgNumber() + 1, block));
        LORA_FirmwareClose();
    }
    puts("PASS firmware: missing image, pinned reads, 1/127/128/129/256 bytes and padding");
}

static void ota(void)
{
    const char *expected = "900150983cd24fb0d6963f7d28e17f72";
    assert(!OtaPath(99));
    assert(OtaStore("sentinel", "abc", 3, expected) == 0);
    assert(OtaStore("image", "abc", 3, expected) == 0);
    assert(OtaStore("image", "xyz", 3, expected) != 0);
    assert(OtaStore("missing/file", "abc", 3, expected) != 0);
    const char *paths[] = {"sentinel", "image"};
    for (size_t i = 0; i < 2; ++i) {
        char data[4] = {0};
        FILE *fp = fopen(paths[i], "rb");
        assert(fp && fread(data, 1, 4, fp) == 3 && !strcmp(data, "abc"));
        fclose(fp);
    }
    puts("PASS OTA staging: verified publish, rollback, unrelated file preserved");
}

int main(void)
{
    check_downlink();
    concurrent();
    check_uplink();
    scheduler();
    ota();
    firmware();
    return 0;
}
