/* Exercise gateway startup and both packet-forwarder boundaries against loopback MQTT.
 * No radio, network time synchronization, watchdog device or system commands. */
#include "Common.h"
#include "Config.h"
#include "src/application/gateway_application.h"
#include "src/transport/downlink_queue.h"
#include "src/transport/lora_forwarder_adapter.h"
#include "src/service/uplink_service.h"
#include "mqtt/MQTTAsync.h"
#include <assert.h>

void __wrap_ntp_service(void *arg) { (void)arg; }
bool __wrap_NetNtpServiceInitialize(void *arg) { (void)arg; return true; }
void *__wrap_MSServiceRegister(const char *name, uint8_t count)
{
    (void)count;
    return (void *)name;
}
int __wrap_MSFeedSoftWtdInform(void *p) { return p != NULL; }
int __wrap_system(const char *cmd) { (void)cmd; abort(); }

static bool connected;
static int published;
static int replied;

int __real_MQTTAsync_sendMessage(MQTTAsync, const char *, const MQTTAsync_message *,
                                 MQTTAsync_responseOptions *);
int __wrap_MQTTAsync_sendMessage(MQTTAsync client, const char *topic,
                                 const MQTTAsync_message *msg, MQTTAsync_responseOptions *opts)
{
    int rc = __real_MQTTAsync_sendMessage(client, topic, msg, opts);
    if (rc == MQTTASYNC_SUCCESS) {
        if (!strcmp(topic, "kebai/v301/uc/example/102c53dd001/69")) {
            __atomic_store_n(&connected, true, __ATOMIC_RELEASE);
        } else if (!strcmp(topic, "kebai/v301/uc/example/102c53dd001/67")) {
            ++published; /* main loop only */
        } else if (!strcmp(topic, "kebai/v301/uc/example/102c53dd001/65")) {
            __atomic_add_fetch(&replied, 1, __ATOMIC_RELEASE);
        }
    }
    return rc;
}

int main(void)
{
    assert(ConfigLoad("tests/gateway.json", "VERSION") == 0);
    assert(!strcmp(ConfigGetInfo()->serverAddress, "tcp://127.0.0.1:1883"));
    CUTaskInit();
    assert(gateway_application_start());
    bool injected = false, down = false;
    uint64_t start = CUTickMS();
    while (CUTickMS() - start < 15000) {
        CUTaskHandle();
        if (!injected && __atomic_load_n(&connected, __ATOMIC_ACQUIRE)) {
            lora_forwarder_receive_uplink("{\"rxpk\":[{\"tmst\":1234,\"data\":\"QA==\"}]}");
            injected = true;
        }
        unsigned char frame[DOWNLINK_FRAME_CAPACITY];
        if (downlink_queue_pop(frame, sizeof(frame)) > 0) {
            assert(!memcmp(frame, "\x02\x00\x00\x03", 4));
            JSON_Value *root = json_parse_string((char *)frame + 4);
            JSON_Object *tx = json_object_get_object(json_value_get_object(root), "txpk");
            assert(tx && json_object_get_number(tx, "tmst") == 4000000000.0);
            assert(json_object_get_number(tx, "prea") == 8);
            assert(json_object_get_number(tx, "freq") == 473.2);
            assert(json_object_get_number(tx, "size") == 1);
            assert(!strcmp(json_object_get_string(tx, "data"), "QA=="));
            assert(!strcmp(json_object_get_string(tx, "codr"), "4/5"));
            assert(!strcmp(json_object_get_string(tx, "datr"), "SF7BW125"));
            json_value_free(root);
            down = true;
        }
        if (down && published == 1 && uplink_service_pending() == 0 &&
            __atomic_load_n(&replied, __ATOMIC_ACQUIRE) == 1) {
            puts("PASS ARM MQTT: radio -> broker -> ACK, broker -> PULL_RESP");
            return 0;
        }
        CUSleepMS(2);
    }
    fprintf(stderr, "Timeout: published=%d pending=%u down=%d\n", published, uplink_service_pending(), down);
    return 1;
}
