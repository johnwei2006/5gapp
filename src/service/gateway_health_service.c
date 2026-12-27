#include "gateway_health_service.h"
#include "Common.h"
#include "uplink_service.h"
#include "src/transport/downlink_queue.h"
#include "src/transport/lora_forwarder_adapter.h"

#define LOG_STATUS_MS 20000
#define RADIO_TIMEOUT_MS (30 * 60 * 1000)

static uint64_t last_radio;

void gateway_health_radio_activity(void)
{
    last_radio = CUTickMS();
}

void gateway_health_poll(uint64_t now, bool online, uint32_t sent, uint32_t confirmed)
{
    if (now - last_radio > RADIO_TIMEOUT_MS) {
        LOGERR("No radio traffic for 30 minutes");
        last_radio = now;
        system("reboot");
    }
    static uint64_t last;
    if (now - last < LOG_STATUS_MS) {
        return;
    }
    last = now;
    int received, valid, transmitted, invalid, unchecked;
    lora_forwarder_get_counters(&received, &valid, &transmitted, &invalid, &unchecked);
    LOG("online=%d rx=%d ok=%d bad=%d no_crc=%d tx=%d down=%u "
        "sent=%u confirmed=%u pending=%u radio_idle=%llus",
        online, received, valid, invalid, unchecked, transmitted, downlink_queue_delivered(),
        sent, confirmed, uplink_service_pending(), (unsigned long long)((now - last_radio) / 1000));
}

static void reboot_gateway(void *unused)
{
    (void)unused;
    system("reboot");
}

void gateway_health_request_reboot(void)
{
    CUTaskDelayDo(reboot_gateway, 5000, NULL);
}
