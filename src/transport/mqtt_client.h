#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    MQTT_CONNECTING, MQTT_CONNECTED, MQTT_OFFLINE, MQTT_SUBSCRIPTION_FAILED
} mqtt_connection_state_t;

/* One gateway connection. Configuration must outlive the client. */
typedef struct {
    const char *address;
    const char *client_id;
    const char *will_topic;
    const char *will_payload;
    int keep_alive_seconds;
    const char *const *subscriptions;
    size_t subscription_count;
    void (*receive)(size_t subscription, const char *payload);
} mqtt_client_config_t;

bool mqtt_client_start(const mqtt_client_config_t *config);
bool mqtt_client_connect(void);
mqtt_connection_state_t mqtt_client_state(void);
int mqtt_client_publish(const char *topic, const char *payload, int qos, bool retained);
