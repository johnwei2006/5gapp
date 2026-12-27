#include "gateway_health_service.h"
#include <stdlib.h>
#include "Util/CULog.h"
#include "Util/CUTask.h"
#include "uplink_service.h"
#include "src/transport/downlink_queue.h"
#include "src/transport/lora_forwarder_adapter.h"
#include "src/infrastructure/gateway_system.h"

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
        CULog("No radio traffic for 30 minutes");
        last_radio = now;
        gateway_system_reboot();
    }
    static uint64_t last;
    if (now - last < LOG_STATUS_MS) {
        return;
    }
    last = now;
    int received, valid, transmitted, invalid, unchecked;
    lora_forwarder_get_counters(&received, &valid, &transmitted, &invalid, &unchecked);
    unsigned downlink_count = downlink_queue_delivered();
    double rx_ratio = received ? valid * 1.0 / received : 0;
    double tx_ratio = downlink_count ? transmitted * 1.0 / downlink_count : 0;
    double txrx_ratio = valid ? transmitted * 1.0 / valid : 0;
    double up_ratio = sent ? confirmed * 1.0 / sent : 0;
    CULog("################### status #############################");
    CULog("online        =%d", online);
    CULog("rxok ratio: %f, rxok: %d, rxnb: %d, rxbad: %d, rxnocrc: %d",
        rx_ratio, valid, received, invalid, unchecked);
    CULog("txok ratio: %f, txok: %d, downcnt: %u", tx_ratio, transmitted, downlink_count);
    CULog("txrx ratio: %f, txok: %d, rxok: %d", txrx_ratio, transmitted, valid);
    CULog("upok ratio: %f, upackcnt: %u, upcnt: %u", up_ratio, confirmed, sent);
    CULog("RF   radio      keepalive invaild time:%llus",
        (unsigned long long)((now - last_radio) / 1000));
    CULog("########################################################");
}

static void reboot_gateway(void *unused)
{
    (void)unused;
    gateway_system_reboot();
}

void gateway_health_request_reboot(void)
{
    CUTaskDelayDo(reboot_gateway, 5000, NULL);
}
