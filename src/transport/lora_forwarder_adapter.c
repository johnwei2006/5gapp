#include "lora_forwarder_adapter.h"
#include "Util/CUTask.h"
#include <pthread.h>

#define RADIO_QUEUE_LIMIT 200

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned queued;
static void (*receive_radio)(void *);
static node_reply_handler_t receive_reply;

/* Registered once, before the forwarder thread starts. */
void lora_forwarder_register(void (*receive)(void *), node_reply_handler_t reply)
{
    receive_radio = receive;
    receive_reply = reply;
}

bool lora_forwarder_receive_reply(uint8_t *payload, uint16_t length)
{
    return receive_reply && receive_reply(payload, length);
}

static void deliver(void *packet)
{
    pthread_mutex_lock(&lock);
    --queued;
    pthread_mutex_unlock(&lock);
    receive_radio(packet);
}

void lora_forwarder_receive_uplink(const char *text)
{
    if (!receive_radio || !text || !*text) {
        return;
    }
    char *copy = CUStringDup(text);
    if (!copy) {
        fprintf(stderr, "Cannot copy radio packet\n");
        return;
    }
    pthread_mutex_lock(&lock);
    if (queued == RADIO_QUEUE_LIMIT) {
        pthread_mutex_unlock(&lock);
        free(copy);
        fprintf(stderr, "Radio queue full\n");
        return;
    }
    ++queued;
    pthread_mutex_unlock(&lock);
    CUTaskDelayDo(deliver, 0, copy);
}
