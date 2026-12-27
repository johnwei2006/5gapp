#pragma once
#include "src/interface/firmware_request.h"

typedef enum {
    PLATFORM_ACKNOWLEDGEMENT, PLATFORM_CONTROL, PLATFORM_DOWNLINK,
    PLATFORM_GATEWAY_UPGRADE, PLATFORM_NODE_UPGRADE, PLATFORM_REBOOT,
    PLATFORM_HEARTBEAT_ACKNOWLEDGEMENT, PLATFORM_SUBSCRIPTION_COUNT,
    PLATFORM_UPLINK = PLATFORM_SUBSCRIPTION_COUNT, PLATFORM_HISTORY,
    PLATFORM_RESPONSE, PLATFORM_HEARTBEAT, PLATFORM_STATUS,
    PLATFORM_GATEWAY_PROGRESS, PLATFORM_NODE_PROGRESS, PLATFORM_TOPIC_COUNT
} platform_topic_t;

typedef struct {
    platform_topic_t topic;
    const char *identifier;
    union {
        uint32_t message_id;
        const char *downlink;
        firmware_request_t upgrade;
    } data;
} platform_event_t;

bool platform_topics_initialize(const char *project, const char *gateway);
const char *platform_topic_name(platform_topic_t topic);
/* Event strings are borrowed only for the synchronous callback. */
void platform_decode_message(size_t subscription, const char *text,
                             void (*handle)(const platform_event_t *event));
/* Release encoder outputs with platform_message_release, not the caller's allocator. */
void platform_message_release(char *payload);
char *platform_encode_uplink(const char *const *packets, size_t count, bool history, uint32_t message_id);
char *platform_encode_heartbeat(uint32_t message_id);
char *platform_encode_response(const char *identifier, bool reboot);
char *platform_encode_status(const char *status, const char *timestamp, const char *imei,
                             const char *iccid, unsigned group, const char *version);
char *platform_encode_progress(const char *identifier, const char *version, uint8_t type,
                               firmware_status_t status, const uint8_t *node_id, double progress);
