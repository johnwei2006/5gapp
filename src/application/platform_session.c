#include "platform_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "Util/CULog.h"
#include "src/infrastructure/gateway_config.h"
#include "src/infrastructure/modem_info.h"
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
#define MIN_MQTT_KEEP_ALIVE_SECONDS 60

/* Only the main loop can assign platform IDs or consume confirmations. */
static uint32_t next_message_id, confirmed;
static bool online;
static const char *subscriptions[PLATFORM_SUBSCRIPTION_COUNT];

static const char *outgoing_description(platform_topic_t topic)
{
    switch (topic) {
    case PLATFORM_STATUS:
        return "gateway online message into cloud platform";
    case PLATFORM_HEARTBEAT:
        return "gateway confirm gw heartbeat keepalive message send into cloud platform";
    case PLATFORM_RESPONSE:
        return "gateway send response message into cloud platform";
    case PLATFORM_UPLINK:
        return "gateway send wait response uplink message into cloud platform";
    case PLATFORM_HISTORY:
        return "gateway send history uplink message into cloud platform";
    case PLATFORM_GATEWAY_PROGRESS:
    case PLATFORM_NODE_PROGRESS:
        return "gateway send upgrade progress message into cloud platform";
    default:
        return "uplink message into cloud platform";
    }
}

static int send_message(platform_topic_t topic, char *payload, int qos, bool retained)
{
    if (!payload) {
        CULog("Cannot encode platform message %u", topic);
        return -1;
    }
    CULog("uplink msg = %s", payload);
    CULog("%s", outgoing_description(topic));
    int result = mqtt_client_publish(platform_topic_name(topic), payload, qos, retained);
    platform_message_release(payload);
    return result;
}

static void handle_event(const platform_event_t *event)
{
    switch (event->topic) {
    case PLATFORM_ACKNOWLEDGEMENT:
    case PLATFORM_HEARTBEAT_ACKNOWLEDGEMENT:
        if (heartbeat_service_acknowledge(event->data.message_id)) {
            CULog("event recv: heartbeat resp");
        } else if (uplink_service_acknowledge(event->data.message_id)) {
            ++confirmed;
        }
        return;
    case PLATFORM_CONTROL:
    case PLATFORM_DOWNLINK:
        CULog("event recv: downlink message");
        if (!downlink_service_enqueue(event->data.downlink)) {
            CULog("Invalid downlink or queue full");
            return;
        }
        break;
    case PLATFORM_GATEWAY_UPGRADE:
    case PLATFORM_NODE_UPGRADE:
        CULog("event recv: upgrade notify");
        if (!firmware_upgrade_start(&event->data.upgrade)) {
            CULog("Upgrade not accepted");
            return;
        }
        break;
    case PLATFORM_REBOOT:
        CULog("event recv: reboot notify");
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
    send_message(type == FIRMWARE_TYPE_GATEWAY_APP ? PLATFORM_GATEWAY_PROGRESS : PLATFORM_NODE_PROGRESS,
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

static char *status_message(const char *status)
{
    const gateway_config_t *config = gateway_config_get();
    char timestamp[32], imei[128] = {0}, iccid[128] = {0};
    time_t now = time(NULL);
    struct tm local;
    if (!localtime_r(&now, &local) || !strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local)) {
        return NULL;
    }
    modem_info_read_identity(MODEM_IDENTITY_IMEI_PATH, imei, sizeof(imei));
    modem_info_read_identity(MODEM_IDENTITY_ICCID_PATH, iccid, sizeof(iccid));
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
#ifdef __WIN__
    heartbeat_service_initialize(CUTickMS(), SIMULATED_HEARTBEAT_INTERVAL_SECONDS);
#else
    heartbeat_service_initialize(CUTickMS(),
        config->heartbeat_seconds < MIN_PRODUCTION_HEARTBEAT_SECONDS ?
        MIN_PRODUCTION_HEARTBEAT_SECONDS : config->heartbeat_seconds);
#endif
    mqtt_client_config_t settings = {
        .address = config->server_address,
        .client_id = config->client_id,
        .keep_alive_seconds = config->keep_alive_seconds < MIN_MQTT_KEEP_ALIVE_SECONDS ?
                              MIN_MQTT_KEEP_ALIVE_SECONDS : config->keep_alive_seconds,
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
            CULog("Cannot publish gateway online status; retrying");
            online = false;
            return true;
        }
        attempts = 0;
        online = true;
    } else {
        online = state == MQTT_CONNECTED;
    }
    if (state == MQTT_OFFLINE && now_ms >= retry_at) {
        retry_at = now_ms + RECONNECT_INTERVAL_MS;
        if (++attempts > RECONNECT_LIMIT) {
            gateway_health_request_reboot();
            attempts = 0;
        }
        if (!mqtt_client_connect()) {
            CULog("Cannot start MQTT reconnect");
        }
    }
#if ENABLE_GATEWAY_HEARTBEAT
    if (!heartbeat_service_poll(now_ms, send_heartbeat)) {
        CULog("Heartbeat response timeout");
#ifndef __WIN__
        return false;
#endif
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
