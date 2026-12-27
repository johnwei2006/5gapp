#include <assert.h>
#include "src/service/heartbeat_service.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "src/transport/downlink_queue.h"
#include "src/transport/lora_forwarder_adapter.h"
#include "src/service/downlink_service.h"
#include "src/protocol/lora_packet_codec.h"
#include "src/service/uplink_service.h"
#include "Util/CUTask.h"
#include "src/infrastructure/firmware_file.h"
#include "lora/lora_firmware.h"
#include "Util/crclib/crc16.h"

const char *_CULogFile(const char *path) { return path; }

static void check_downlink(void)
{
    unsigned char dst[DOWNLINK_FRAME_CAPACITY] = {0xaa};
    assert(!downlink_service_enqueue(NULL));
    assert(!downlink_service_enqueue("[]"));
    assert(!downlink_service_enqueue("{\"prea\":8}}"));
    assert(downlink_service_enqueue("{\"id\":1}"));
    assert(downlink_service_enqueue("{\"id\":2}"));
    assert(downlink_service_enqueue("{\"prea\":8}"));
    assert(downlink_queue_pop(NULL, 1) == -1);
    const char expected[] = "{\"txpk\":{\"prea\":8}}";
    int n = 4 + (int)strlen(expected);
    assert(downlink_queue_pop(dst, n) == -1 && dst[0] == 0xaa);
    assert(downlink_queue_pop(dst, n + 1) == n);
    assert(memcmp(dst, "\x02\x00\x00\x03", 4) == 0);
    assert(strcmp((char *)dst + 4, expected) == 0);
    for (int i = 1; i <= 2; ++i) {
        assert(downlink_queue_pop(dst, sizeof(dst)) > 0);
        char want[64];
        snprintf(want, sizeof(want), "{\"txpk\":{\"id\":%d}}", i);
        assert(!strcmp((char *)dst + 4, want));
    }
    assert(downlink_queue_pop(dst, sizeof(dst)) == -1);
    char big[DOWNLINK_FRAME_CAPACITY + 1];
    memset(big, ' ', sizeof(big));
    memcpy(big, "{}", 2);
    big[sizeof(big)-1] = '\0';
    assert(!downlink_service_enqueue(big));
    for (unsigned i = 0; i < DOWNLINK_QUEUE_LIMIT; ++i) {
        assert(downlink_service_enqueue("{}"));
    }
    assert(!downlink_service_enqueue("{}"));
    for (unsigned i = 0; i < DOWNLINK_QUEUE_LIMIT; ++i) {
        assert(downlink_queue_pop(dst, sizeof(dst)) > 0);
    }
    assert(downlink_queue_delivered() == DOWNLINK_QUEUE_LIMIT + 3);
    assert(!lora_packet_message_type("{}"));
    assert(!lora_packet_message_type("{\"data\":\"QA==\"}"));
    assert(!lora_packet_message_type("{\"data\":\"QAAAAAAAAAAAACA=\"}"));
    assert(lora_packet_message_type("{\"data\":\"QAAAAAAAAAAAAAA=\"}") == WAVE_MESSAGE_UNCONFIRMED);
    puts("PASS downlink: priority, FIFO, exact capacity, malformed data, queue cap");
}

#define PER_THREAD 40
static void *produce(void *arg)
{
    int base = *(int *)arg;
    for (int i = 0; i < PER_THREAD; ++i) {
        char packet[32];
        snprintf(packet, sizeof(packet), "{\"n\":%d}", base + i);
        assert(downlink_service_enqueue(packet));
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
        if (downlink_queue_pop(dst, sizeof(dst)) > 0) {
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
static int publish(const char *const *packets, size_t count, bool history, uint32_t *mid)
{
    assert(!history && count == 1 && lora_packet_is_valid(packets[0]));
    *mid = calls++;
    return 0;
}

static int reject(const char *const *packets, size_t count, bool history, uint32_t *mid)
{
    publish(packets, count, history, mid);
    return -1;
}

static void check_uplink(void)
{
    const char *pair = "{\"rxpk\":[{\"n\":1},{\"n\":2}]}";
    uplink_service_receive(pair, false);
    uplink_service_receive("{}", true);
    uplink_service_receive("{\"rxpk\":1}", true);
    assert(uplink_service_pending() == 0);
    uplink_service_receive(pair, true);
    assert(uplink_service_pending() == 2 && !uplink_service_acknowledge(0));
    assert(uplink_service_poll(0, publish));
    assert(uplink_service_acknowledge(0) && uplink_service_pending() == 1);
    assert(!uplink_service_acknowledge(0));
    assert(uplink_service_poll(1, publish));
    assert(!uplink_service_poll(UPLINK_RETRY_MS, publish));
    assert(uplink_service_poll(1 + UPLINK_RETRY_MS, publish));
    assert(uplink_service_acknowledge(1) && !uplink_service_acknowledge(2));
    assert(uplink_service_pending() == 0 && calls == 3);
    uplink_service_receive(pair, true);
    assert(!uplink_service_poll(0, reject) && !uplink_service_acknowledge(3));
    assert(uplink_service_poll(0, publish) && uplink_service_acknowledge(4));
    assert(uplink_service_poll(2000, publish));
    assert(uplink_service_poll(4000, publish));
    assert(!uplink_service_poll(6000, publish) && uplink_service_pending() == 0);
    char many[4096] = "{\"rxpk\":[";
    for (unsigned i = 0; i < 300; ++i) {
        strcat(many, i ? ",{\"n\":1}" : "{\"n\":1}");
    }
    strcat(many, "]}");
    uplink_service_receive(many, true);
    assert(uplink_service_pending() == UPLINK_LIMIT);
    for (unsigned i = 0; i < UPLINK_LIMIT; ++i) {
        assert(uplink_service_poll(0, publish) && uplink_service_acknowledge(calls - 1));
    }
    assert(!uplink_service_pending());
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
    assert(!firmware_file_path(99));
    assert(firmware_file_store("sentinel", "abc", 3, expected) == 0);
    assert(firmware_file_store("image", "abc", 3, expected) == 0);
    assert(firmware_file_store("image", "xyz", 3, expected) != 0);
    assert(firmware_file_store("missing/file", "abc", 3, expected) != 0);
    const char *paths[] = {"sentinel", "image"};
    for (size_t i = 0; i < 2; ++i) {
        char data[4] = {0};
        FILE *fp = fopen(paths[i], "rb");
        assert(fp && fread(data, 1, 4, fp) == 3 && !strcmp(data, "abc"));
        fclose(fp);
    }
    puts("PASS OTA staging: verified publish, rollback, unrelated file preserved");
}

static unsigned heartbeat_count;
static int send_heartbeat(uint32_t *message_id)
{
    *message_id = heartbeat_count++;
    return 0;
}

static void check_heartbeat(void)
{
    heartbeat_service_initialize(0, 60);
    assert(heartbeat_service_poll(59999, send_heartbeat) && !heartbeat_count);
    assert(heartbeat_service_poll(60000, send_heartbeat));
    assert(!heartbeat_service_acknowledge(1));
    assert(heartbeat_service_acknowledge(0) && !heartbeat_service_acknowledge(0));
    for (int minute = 2; minute <= 5; ++minute) {
        assert(heartbeat_service_poll(minute * 60000, send_heartbeat));
        assert(heartbeat_service_poll(minute * 60000 + 8000, send_heartbeat) == (minute != 5));
        assert(!heartbeat_service_acknowledge(minute - 1));
    }
    assert(heartbeat_count == 5);
    puts("PASS heartbeat: interval, MID zero, duplicate and expired ACK, failure threshold");
}

int main(void)
{
    check_heartbeat();
    check_downlink();
    concurrent();
    check_uplink();
    scheduler();
    ota();
    firmware();
    return 0;
}
