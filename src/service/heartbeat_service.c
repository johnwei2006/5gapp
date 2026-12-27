#include "heartbeat_service.h"

#define HEARTBEAT_TIMEOUT_MS 8000
#define HEARTBEAT_FAILURE_LIMIT 3

/* The shortest supported interval is a minute, so only one can be outstanding. */
static uint64_t next_send_ms, deadline_ms;
static uint32_t interval_ms, pending_id;
static unsigned failures;
static bool pending;

void heartbeat_service_initialize(uint64_t now_ms, uint32_t interval_seconds)
{
    interval_ms = interval_seconds * 1000u;
    next_send_ms = now_ms + interval_ms;
    pending = false;
    failures = 0;
}

bool heartbeat_service_acknowledge(uint32_t message_id)
{
    if (!pending || pending_id != message_id) {
        return false;
    }
    pending = false;
    failures = 0;
    return true;
}

bool heartbeat_service_poll(uint64_t now_ms, int (*send)(uint32_t *message_id))
{
    if (pending && now_ms >= deadline_ms) {
        pending = false;
        if (++failures > HEARTBEAT_FAILURE_LIMIT) {
            return false;
        }
    }
    if (!pending && now_ms >= next_send_ms) {
        next_send_ms = now_ms + interval_ms;
        pending = send(&pending_id) == 0;
        /* A short simulated interval still needs a bounded ACK window. */
        uint32_t timeout_ms = interval_ms < HEARTBEAT_TIMEOUT_MS ?
                              interval_ms : HEARTBEAT_TIMEOUT_MS;
        deadline_ms = now_ms + timeout_ms;
    }
    return true;
}
