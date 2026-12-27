/* Copyright (c) 2020-2021, Kebai Development Team
 * License-Identifier: KebaiGateway_1.0 */
#include "mqtt_client.h"
#include "mqtt/MQTTAsync.h"
#include "Util/CULog.h"
#include "Util/CUTask.h"
#include <pthread.h>
#include <limits.h>

#define SUBSCRIPTION_TIMEOUT_MS 10000
#define MQTT_QUEUE_LIMIT 200
#define MQTT_PAYLOAD_LIMIT (256 * 1024)

static MQTTAsync client;
static mqtt_client_config_t settings;
static MQTTAsync_willOptions will = MQTTAsync_willOptions_initializer;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static mqtt_connection_state_t state = MQTT_OFFLINE;
static uint64_t subscription_deadline_ms;
static size_t pending_subscriptions, queued;

typedef struct {
    size_t subscription;
    char payload[];
} incoming_message_t;

mqtt_connection_state_t mqtt_client_state(void)
{
    pthread_mutex_lock(&lock);
    if (state == MQTT_CONNECTING && subscription_deadline_ms &&
        CUTickMS() >= subscription_deadline_ms) {
        state = MQTT_SUBSCRIPTION_FAILED;
        fprintf(stderr, "MQTT subscription timeout (%zu pending)\n", pending_subscriptions);
    }
    mqtt_connection_state_t result = state;
    pthread_mutex_unlock(&lock);
    return result;
}

static void deliver(void *argument)
{
    incoming_message_t *message = argument;
    settings.receive(message->subscription, message->payload);
    free(message);
    pthread_mutex_lock(&lock);
    --queued;
    pthread_mutex_unlock(&lock);
}

static int receive_message(void *context, char *topic, int topic_length, MQTTAsync_message *message)
{
    (void)context;
    int length = message->payloadlen;
    if (!topic || (topic_length && (size_t)topic_length != strlen(topic)) ||
        length <= 0 || length > MQTT_PAYLOAD_LIMIT || !message->payload ||
        memchr(message->payload, '\0', (size_t)length)) {
        fprintf(stderr, "Invalid MQTT topic or payload length: %d\n", length);
        goto done;
    }
    for (size_t index = 0; index < settings.subscription_count; ++index) {
        if (strcmp(topic, settings.subscriptions[index])) {
            continue;
        }
        incoming_message_t *copy = malloc(sizeof(*copy) + (size_t)length + 1);
        pthread_mutex_lock(&lock);
        if (!copy || queued >= MQTT_QUEUE_LIMIT) {
            pthread_mutex_unlock(&lock);
            free(copy);
            fprintf(stderr, "MQTT receive queue unavailable\n");
            goto done;
        }
        ++queued;
        pthread_mutex_unlock(&lock);
        copy->subscription = index;
        memcpy(copy->payload, message->payload, (size_t)length);
        copy->payload[length] = '\0';
        CUTaskDelayDo(deliver, 0, copy);
        break;
    }
done:
    MQTTAsync_freeMessage(&message);
    MQTTAsync_free(topic);
    return 1;
}

static void connection_lost(void *context, char *cause)
{
    (void)context;
    (void)cause;
    pthread_mutex_lock(&lock);
    state = MQTT_OFFLINE;
    pthread_mutex_unlock(&lock);
}

static void connection_failed(void *context, MQTTAsync_failureData *response)
{
    fprintf(stderr, "MQTT connection failed: %d\n", response ? response->code : -1);
    connection_lost(context, NULL);
}

static void subscription_failed(void *context, MQTTAsync_failureData *response)
{
    (void)context;
    fprintf(stderr, "MQTT subscription failed: %d\n", response ? response->code : -1);
    pthread_mutex_lock(&lock);
    if (state == MQTT_CONNECTING) {
        state = MQTT_SUBSCRIPTION_FAILED;
    }
    pthread_mutex_unlock(&lock);
}

static void subscribed(void *context, MQTTAsync_successData *response)
{
    if (!response || response->alt.qos == 128) {
        subscription_failed(context, NULL);
        return;
    }
    CULog("Subscribe Server downlink option successed");
    pthread_mutex_lock(&lock);
    if (state == MQTT_CONNECTING && pending_subscriptions && !--pending_subscriptions) {
        state = MQTT_CONNECTED;
    }
    pthread_mutex_unlock(&lock);
}

static void connected(void *context, MQTTAsync_successData *response)
{
    (void)response;
    CULog("Successful connection");
    pthread_mutex_lock(&lock);
    subscription_deadline_ms = CUTickMS() + SUBSCRIPTION_TIMEOUT_MS;
    pthread_mutex_unlock(&lock);
    for (size_t index = 0; index < settings.subscription_count; ++index) {
        MQTTAsync_responseOptions options = MQTTAsync_responseOptions_initializer;
        options.onSuccess = subscribed;
        options.onFailure = subscription_failed;
        if (MQTTAsync_subscribe(client, settings.subscriptions[index], 0, &options) != MQTTASYNC_SUCCESS) {
            subscription_failed(context, NULL);
            break;
        }
        CULog("Subscribe Server downlink option: %s", settings.subscriptions[index]);
    }
}

bool mqtt_client_connect(void)
{
    MQTTAsync_connectOptions options = MQTTAsync_connectOptions_initializer;
    options.keepAliveInterval = settings.keep_alive_seconds;
    options.onFailure = connection_failed;
    options.onSuccess = connected;
    options.cleansession = 1;
    options.will = &will;
    pthread_mutex_lock(&lock);
    subscription_deadline_ms = 0;
    pending_subscriptions = settings.subscription_count;
    state = MQTT_CONNECTING;
    pthread_mutex_unlock(&lock);
    if (MQTTAsync_connect(client, &options) != MQTTASYNC_SUCCESS) {
        connection_lost(NULL, NULL);
        return false;
    }
    return true;
}

bool mqtt_client_start(const mqtt_client_config_t *config)
{
    if (!config || !config->receive || !config->subscription_count || !config->will_payload) {
        return false;
    }
    settings = *config;
    will.topicName = settings.will_topic;
    will.message = settings.will_payload;
    will.retained = 1;
    will.qos = 2;
    return MQTTAsync_create(&client, settings.address, settings.client_id,
                            MQTTCLIENT_PERSISTENCE_NONE, NULL) == MQTTASYNC_SUCCESS &&
           MQTTAsync_setCallbacks(client, NULL, connection_lost, receive_message, NULL) == MQTTASYNC_SUCCESS &&
           mqtt_client_connect();
}

int mqtt_client_publish(const char *topic, const char *payload, int qos, bool retained)
{
    if (!payload || strlen(payload) > INT_MAX) {
        return -1;
    }
    MQTTAsync_message message = MQTTAsync_message_initializer;
    message.payload = (void *)payload;
    message.payloadlen = (int)strlen(payload);
    message.qos = qos;
    message.retained = retained;
    int result = MQTTAsync_sendMessage(client, topic, &message, NULL);
    if (result != MQTTASYNC_SUCCESS) {
        fprintf(stderr, "MQTT publish failed: %d\n", result);
    }
    return result;
}
