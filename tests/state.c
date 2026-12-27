/* ARM-only harness. Run from an empty working directory. */
#include "Common.h"
#include "src/service/history_service.h"
#include "src/interface/history_repository.h"
#include "src/service/uplink_service.h"
#include "mqtt/MQTTAsync.h"
#include "src/application/platform_session.h"
#include "src/transport/downlink_queue.h"
#include "src/service/firmware_upgrade_service.h"
#include "src/protocol/platform_message_codec.h"
#include "src/infrastructure/network_options.h"
#include "Util/crclib/crc8.h"
#include "lora/lora_update.h"
#include "src/infrastructure/http_client.h"
#include "sqlite/sqlite3.h"
#include <assert.h>
#include "src/transport/mqtt_client.h"
#include "src/service/downlink_service.h"

static uint64_t now;
static unsigned downloads, replies;
static unsigned failures, successes, replays;
static bool reject;
static sqlite3 *reader;
static const char *file = "staged.bin";

uint64_t __wrap_CUTickMS(void) { return now; }
const char *__wrap_firmware_file_path(unsigned type) { (void)type; return file; }
int __wrap_system(const char *cmd)
{
    assert(!strcmp(cmd, "/home/shell/do_ota.sh " OTA_TMP_FILE));
    return 1;
}
void *__wrap_http_get(const char *url, const char *params, int timeout)
{
    (void)params;
    (void)timeout;
    assert(!strcmp(url, "http://localhost/image"));
    static http_response_t response = {.savebuf = "abc", .len = 3};
    return &response;
}
void __wrap_http_request_destroy(void *request) { assert(request); }
int __wrap_MQTTAsync_sendMessage(MQTTAsync client, const char *topic,
                                 const MQTTAsync_message *msg, MQTTAsync_responseOptions *opts)
{
    (void)client;
    if (!strcmp(topic, platform_topic_name(PLATFORM_RESPONSE))) {
        assert(msg->qos == 1);
        ++replies;
    }
    (void)opts;
    JSON_Value *root = json_parse_string(msg->payload);
    assert(root);
    const char *status = json_object_get_string(json_value_get_object(root), "status");
    if (status) {
        downloads += !strcmp(status, FIRMWARE_STATUS_CODE_DOWNLOAD_SUCCESS);
        failures += !strcmp(status, FIRMWARE_STATUS_CODE_UPGRADE_FAILURE);
        successes += !strcmp(status, FIRMWARE_STATUS_CODE_UPGRADE_SUCCESS);
    }
    json_value_free(root);
    return MQTTASYNC_SUCCESS;
}

static MQTTAsync_messageArrived *receive;
static MQTTAsync_responseOptions subscription;

int __wrap_MQTTAsync_create(MQTTAsync *client, const char *address, const char *identifier,
                            int persistence, void *context)
{
    *client = &subscription;
    return MQTTASYNC_SUCCESS;
}

int __wrap_MQTTAsync_setCallbacks(MQTTAsync client, void *context, MQTTAsync_connectionLost *lost,
                                  MQTTAsync_messageArrived *arrived, MQTTAsync_deliveryComplete *sent)
{
    receive = arrived;
    return MQTTASYNC_SUCCESS;
}

int __wrap_MQTTAsync_connect(MQTTAsync client, const MQTTAsync_connectOptions *options)
{
    options->onSuccess(NULL, NULL);
    return MQTTASYNC_SUCCESS;
}

int __wrap_MQTTAsync_subscribe(MQTTAsync client, const char *topic, int qos,
                              MQTTAsync_responseOptions *options)
{
    subscription = *options;
    return MQTTASYNC_SUCCESS;
}

void __wrap_MQTTAsync_free(void *pointer) { (void)pointer; }
void __wrap_MQTTAsync_freeMessage(MQTTAsync_message **message) { (void)message; }

static void check_transport(void)
{
    static const char *topics[] = {"ack", "control", "down"};
    mqtt_client_config_t config = {
        .will_payload = "offline", .subscriptions = topics, .subscription_count = 3,
        .receive = platform_session_receive
    };
    assert(mqtt_client_start(&config));
    MQTTAsync_successData result = {0};
    subscription.onSuccess(NULL, &result);
    subscription.onSuccess(NULL, &result);
    assert(!platform_session_online());
    now += 10000;
    assert(mqtt_client_state() == MQTT_SUBSCRIPTION_FAILED);
    assert(mqtt_client_connect());
    for (int index = 0; index < 3; ++index) {
        subscription.onSuccess(NULL, &result);
    }
    assert(platform_session_online()); /* Before the main loop's first poll. */
    char payload[] = "{\"mid\":9,\"txpk\":{\"prea\":8}}!";
    MQTTAsync_message message = MQTTAsync_message_initializer;
    message.payload = payload;
    message.payloadlen = sizeof(payload) - 2;
    assert(receive(NULL, "down", 4, &message));
    memset(payload, 0, sizeof(payload));
    assert(!replies);
    CUTaskHandle();
    unsigned char frame[DOWNLINK_FRAME_CAPACITY];
    assert(replies == 1 && downlink_queue_pop(frame, sizeof(frame)) > 0);
    assert(!strcmp((char *)frame + 4, "{\"txpk\":{\"prea\":8}}"));
    assert(receive(NULL, "down", 4, &message)); /* Embedded NUL. */
    CUTaskHandle();
    platform_session_receive(PLATFORM_DOWNLINK, "{\"mid\":1.5,\"txpk\":{}}");
    assert(replies == 1 && downlink_queue_pop(frame, sizeof(frame)) < 0);
    for (int index = 0; index < DOWNLINK_QUEUE_LIMIT; ++index) {
        assert(downlink_service_enqueue("{}"));
    }
    platform_session_receive(PLATFORM_DOWNLINK, "{\"mid\":10,\"txpk\":{}}");
    assert(replies == 1);
    for (int index = 0; index < DOWNLINK_QUEUE_LIMIT; ++index) {
        assert(downlink_queue_pop(frame, sizeof(frame)) > 0);
    }
    puts("PASS ARM MQTT boundary: missing SUBACK, early online, counted payload, no false reply");
}

static void advance(unsigned ms)
{
    now += ms;
    CUTaskHandle();
}

static void notify(bool gateway)
{
    char text[512];
    int n = snprintf(text, sizeof(text),
        "{\"sendtype\":\"http\",\"type\":%d,\"id\":\"demo\",\"ndIds\":[\"01020304\"],"
        "\"version\":\"202512261400\",\"url\":\"http://localhost/image\","
        "\"md5\":\"900150983cd24fb0d6963f7d28e17f72\"}", gateway ? 0 : 8);
    assert(n > 0 && (size_t)n < sizeof(text));
    unsigned before = downloads;
    platform_session_receive(gateway ? PLATFORM_GATEWAY_UPGRADE : PLATFORM_NODE_UPGRADE, text);
    memset(text, 0, sizeof(text));
    assert(firmware_upgrade_busy());
    for (int tick = 0; tick < 5000 && before == downloads; ++tick) {
        CUSleepMS(1);
        CUTaskHandle();
    }
    assert(downloads == before + 1);
    assert(firmware_upgrade_busy());
}

static void respond(unsigned next)
{
    uint8_t packet[30] = {0x50, 27, 1, 2, 3, 4, [18]=0x8f, [19]=9, [28]=next};
    packet[29] = crc8_cyc_cal(0, packet, 29);
    assert(firmware_upgrade_receive_reply(packet, sizeof(packet)));
    advance(10);
}

static void read_frame(void)
{
    unsigned char data[DOWNLINK_FRAME_CAPACITY];
    assert(downlink_queue_pop(data, sizeof(data)) > 4);
    JSON_Value *root = json_parse_string((char *)data + 4);
    JSON_Object *tx = json_object_get_object(json_value_get_object(root), "txpk");
    assert(json_object_get_number(tx, "prea") == 8);
    assert(json_object_get_number(tx, "size") > 0);
    json_value_free(root);
}

static void ota(void)
{

    assert(firmware_upgrade_initialize(platform_session_report));
    notify(true);
    advance(5000);
    assert(!firmware_upgrade_busy() && failures == 1 && !successes);
    notify(false);
    assert(!remove(file));
    advance(5000);
    assert(!firmware_upgrade_busy() && failures == 2 && !successes);
    notify(false);
    advance(5000);
    read_frame();
    respond(0);
    /* A duplicate request before the forwarder even consumes the CRC
     * cannot be an acknowledgement of that frame. */
    respond(0);
    assert(firmware_upgrade_busy() && !successes);
    read_frame();
    assert(firmware_upgrade_busy() && !successes);
    respond(0);
    assert(!firmware_upgrade_busy() && successes == 1);
    notify(false);
    advance(5000);
    for (int i = 0; i < LORA_UPDATE_SEND_REPEAT; ++i) {
        read_frame();
        respond(1);
    }
    assert(!firmware_upgrade_busy() && successes == 1 && failures == 3);
    puts("\nPASS ARM OTA: asynchronous download, missing file, script failure, CRC ACK, retry cap");
}

static int publish(const char *const *packets, size_t count, bool history, uint32_t *mid)
{
    assert(history && !mid && count == 2 && strstr(packets[0], "old") && strstr(packets[1], "O'Brien"));
    ++replays;
    return reject ? -1 : 0;
}

static int rows(const char *sql)
{
    sqlite3_stmt *stmt;
    assert(sqlite3_prepare_v2(reader, sql, -1, &stmt, NULL) == SQLITE_OK);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    int count = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return count;
}

static void history(void)
{
    assert(sqlite3_open("lora.db", &reader) == SQLITE_OK);
    assert(sqlite3_exec(reader, "CREATE TABLE unup_packets(uid varchar(128),msg varchar(4000),up int,ts int8);"
                       "INSERT INTO unup_packets VALUES('legacy','{\"data\":\"old\"}',0,1)",
                       NULL, NULL, NULL) == SQLITE_OK);
    assert(history_service_start());
    assert(history_database_load_pending(NULL, -1) == -1);
    uplink_service_receive("{\"rxpk\":[{\"data\":\"QAAAAAAAAAAAAAA=\",\"name\":\"O'Brien\"}]}", false);
    assert(rows("SELECT count(*) FROM unup_packets") == 2);
    advance(10000);
    reject = true;
    uplink_service_poll(now, publish);
    assert(replays == 1 && rows("SELECT count(*) FROM unup_packets") == 2);
    advance(10000);
    reject = false;
    uplink_service_poll(now, publish);
    assert(replays == 2 && rows("SELECT count(*) FROM unup_packets") == 0);
    assert(rows("SELECT count(*) FROM up_packets WHERE msg LIKE '%O''Brien%'") == 1);
    assert(history_database_insert_pending("a", "{}"));
    assert(sqlite3_exec(reader, "CREATE TRIGGER reject BEFORE INSERT ON up_packets "
                       "BEGIN SELECT RAISE(ABORT,'test rollback'); END", NULL, NULL, NULL) == SQLITE_OK);
    assert(!history_database_mark_uploaded("a", "{}"));
    assert(rows("SELECT count(*) FROM unup_packets WHERE uid='a'") == 1);
    sqlite3_close(reader);
    puts("PASS ARM SQLite: legacy database, offline insert, retry, transaction rollback");
}

int main(void)
{
    assert(access("lora.db", F_OK) != 0 && access(file, F_OK) != 0);
    CUTaskInit();
    assert(platform_topics_initialize("project", "gateway"));
    check_transport();
    ota();
    history();
    return 0;
}
