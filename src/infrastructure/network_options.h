#ifndef NETWORK_OPTIONS_H
#define NETWORK_OPTIONS_H

#define ENABLE_GATEWAY_HEARTBEAT 1
#define ENABLE_NTP_LOG 1

/* Windows simulation keeps the legacy 5s heartbeat instead of the 60s production interval. */
#define SIMULATED_HEARTBEAT_INTERVAL_SECONDS 5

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
