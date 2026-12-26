#include "platform_session.h"
#include "Common.h"
#include "src/infrastructure/gateway_config.h"
#include "src/infrastructure/network_options.h"
#include "src/protocol/platform_message_codec.h"
#include "src/service/downlink_service.h"
#include "src/service/firmware_upgrade_service.h"
#include "src/service/gateway_health_service.h"
#include "src/service/heartbeat_service.h"
#include "src/service/uplink_service.h"
#include "src/transport/mqtt_client.h"

#define RECONNECT_INTERVAL_MS 5000
#define RECONNECT_LIMIT 48
#define MIN_INTERVAL_SECONDS 60

/* Only the main loop can assign platform IDs or consume confirmations. */
static uint32_t next_message_id, confirmed;
static bool online;
static const char *subscriptions[PLATFORM_SUBSCRIPTION_COUNT];

static int send_message(platform_topic_t topic, char *payload, int qos, bool retained)
{
    if (!payload) {
        LOGERR("Cannot encode platform message %u", topic);
        return -1;
    }
    int result = mqtt_client_publish(platform_topic_name(topic), payload, qos, retained);
    platform_message_release(payload);
    return result;
}

static void handle_event(const platform_event_t *event)
{
    switch (event->topic) {
    case PLATFORM_ACKNOWLEDGEMENT:
    case PLATFORM_HEARTBEAT_ACKNOWLEDGEMENT:
        if (!heartbeat_service_acknowledge(event->data.message_id) &&
            uplink_service_acknowledge(event->data.message_id)) {
            ++confirmed;
        }
        return;
    case PLATFORM_CONTROL:
    case PLATFORM_DOWNLINK:
        if (!downlink_service_enqueue(event->data.downlink)) {
            LOGERR("Invalid downlink or queue full");
            return;
        }
        break;
    case PLATFORM_GATEWAY_UPGRADE:
    case PLATFORM_NODE_UPGRADE:
        if (!firmware_upgrade_start(&event->data.upgrade)) {
            LOGERR("Upgrade not accepted");
            return;
        }
        break;
    case PLATFORM_REBOOT:
        gateway_health_request_reboot();
        break;
    default:
        return;
    }
    send_message(PLATFORM_RESPONSE,
                 platform_encode_response(event->identifier, event->topic == PLATFORM_REBOOT), 1, false);
}

void platform_session_receive(size_t subscription, const char *text)
{
    platform_decode_message(subscription, text, handle_event);
}

void platform_session_report(const char *identifier, const char *version, uint8_t type,
                             firmware_status_t status, const uint8_t *node_id, double progress)
{
    send_message(type == OTA_TYPE_GW_APP ? PLATFORM_GATEWAY_PROGRESS : PLATFORM_NODE_PROGRESS,
                 platform_encode_progress(identifier, version, type, status, node_id, progress), 0, false);
}

int platform_session_publish(const char *const *packets, size_t count, bool history, uint32_t *message_id)
{
    uint32_t identifier = next_message_id++;
    char *payload = platform_encode_uplink(packets, count, history, identifier);
    int result = send_message(history ? PLATFORM_HISTORY : PLATFORM_UPLINK, payload, history ? 1 : 0, false);
    if (!result && message_id) {
        *message_id = identifier;
    }
    return result;
}

static int send_heartbeat(uint32_t *message_id)
{
    *message_id = next_message_id++;
    return send_message(PLATFORM_HEARTBEAT, platform_encode_heartbeat(*message_id), 0, false);
}

static void read_modem_identifier(const char *path, char *value, size_t capacity)
{
    FILE *file = fopen(path, "r");
    if (file) {
        if (fgets(value, (int)capacity, file)) {
            value[strcspn(value, "\r\n")] = '\0';
        }
        fclose(file);
    }
}

static char *status_message(const char *status)
{
    const gateway_config_t *config = gateway_config_get();
    char timestamp[32], imei[128] = {0}, iccid[128] = {0};
    time_t now = time(NULL);
    struct tm local;
    if (!localtime_r(&now, &local) || !strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local)) {
        return NULL;
    }
    read_modem_identifier("./f03xx/imei", imei, sizeof(imei));
    read_modem_identifier("./f03xx/iccid", iccid, sizeof(iccid));
    return platform_encode_status(status, timestamp, imei, iccid, config->frequency_group, config->version);
}

bool platform_session_start(void)
{
    const gateway_config_t *config = gateway_config_get();
    if (!platform_topics_initialize(config->project_id, config->gateway_id_text)) {
        return false;
    }
    for (size_t index = 0; index < PLATFORM_SUBSCRIPTION_COUNT; ++index) {
        subscriptions[index] = platform_topic_name((platform_topic_t)index);
    }
    heartbeat_service_initialize(CUTickMS(), config->heartbeat_seconds < MIN_INTERVAL_SECONDS ?
                                 MIN_INTERVAL_SECONDS : config->heartbeat_seconds);
    mqtt_client_config_t settings = {
        .address = config->server_address,
        .client_id = config->client_id,
        .keep_alive_seconds = config->keep_alive_seconds < MIN_INTERVAL_SECONDS ?
                              MIN_INTERVAL_SECONDS : config->keep_alive_seconds,
        .will_topic = platform_topic_name(PLATFORM_STATUS),
        .will_payload = status_message("disconnect"),
        .subscriptions = subscriptions,
        .subscription_count = PLATFORM_SUBSCRIPTION_COUNT,
        .receive = platform_session_receive
    };
    return mqtt_client_start(&settings);
}

bool platform_session_poll(uint64_t now_ms)
{
    static uint64_t retry_at;
    static unsigned attempts;
    mqtt_connection_state_t state = mqtt_client_state();
    if (state == MQTT_SUBSCRIPTION_FAILED) {
        return false;
    }
    if (state == MQTT_CONNECTED && !online) {
        if (send_message(PLATFORM_STATUS, status_message("connect"), 2, true)) {
            return false;
        }
        attempts = 0;
    }
    online = state == MQTT_CONNECTED;
    if (state == MQTT_OFFLINE && now_ms >= retry_at) {
        retry_at = now_ms + RECONNECT_INTERVAL_MS;
        if (++attempts > RECONNECT_LIMIT) {
            gateway_health_request_reboot();
            attempts = 0;
        }
        if (!mqtt_client_connect()) {
            LOGERR("Cannot start MQTT reconnect");
        }
    }
#if GW_HEARTBEAT_ENABLE
    if (!heartbeat_service_poll(now_ms, send_heartbeat)) {
        LOGERR("Heartbeat response timeout");
        return false;
    }
#endif
    return true;
}

bool platform_session_online(void)
{
    return mqtt_client_state() == MQTT_CONNECTED;
}

uint32_t platform_session_confirmed(void)
{
    return confirmed;
}
