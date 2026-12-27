#ifndef NETWORK_OPTIONS_H
#define NETWORK_OPTIONS_H

#define ENABLE_GATEWAY_HEARTBEAT 1
#define ENABLE_NTP_LOG 1

/* Windows simulation uses a fixed 20s heartbeat; Linux enforces a 3-minute interval. */
#define SIMULATED_HEARTBEAT_INTERVAL_SECONDS 20
#define MIN_PRODUCTION_HEARTBEAT_SECONDS (3 * 60)

#define OTA_DOWNLOAD_TIMEOUT_MS 10000

#define OTA_TMP_FILE "/tmp/LoraGateway.tar.gz"
#define GATEWAY_FIRMWARE_APPLY_COMMAND "/home/shell/do_ota.sh " OTA_TMP_FILE
#ifndef __WIN__
#define OTA_TMP_DATA_FILE "/tmp/DataFirmware"
#define OTA_TMP_ACT_FILE "/tmp/ActFirmware"
#define OTA_TMP_IRRI_FILE "/tmp/IrriFirmware"
#else
#define OTA_TMP_DATA_FILE "DataFirmware"
#define OTA_TMP_ACT_FILE "ActFirmware"
#define OTA_TMP_IRRI_FILE "IrriFirmware"
#endif

#endif
