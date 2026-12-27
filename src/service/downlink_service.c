#include "downlink_service.h"
#include "src/protocol/lora_packet_codec.h"
#include "src/transport/downlink_queue.h"
#include "userOptions.h"

#define ACTWAVE_PREAMBLE 8

bool downlink_service_enqueue(const char *text)
{
    return downlink_service_enqueue_tracked(text, NULL);
}

bool downlink_service_enqueue_tracked(const char *packet, uint64_t *receipt)
{
    unsigned char frame[DOWNLINK_FRAME_CAPACITY];
    double preamble;
    size_t length = lora_packet_encode_downlink(packet, frame, sizeof(frame), &preamble);
    if (!length) {
        return false;
    }
    bool priority = ENABLE_ACTWAVE_PRIORITY && preamble == ACTWAVE_PREAMBLE;
    return downlink_queue_push(frame, length, priority, receipt);
}
