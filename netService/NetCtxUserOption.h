#ifndef __NETCTXUSEROPTION_H
#define __NETCTXUSEROPTION_H

#define  GW_HEARTBEAT_ENABLE              1
#define  GW_NETCTX_ENABLE_LOG              1

#define  DOWNLOAD_OTAA_TIMEOUT    (10000)  //10s
#define  OTA_TMP_FILE        "/tmp/LoraGateway.tar.gz"
#ifndef __WIN__
#define  OTA_TMP_DATA_FILE   "/tmp/DataFirmware"
#define  OTA_TMP_ACT_FILE    "/tmp/ActFirmware"
#define  OTA_TMP_IRRI_FILE   "/tmp/IrriFirmware"
#else 
#define  OTA_TMP_DATA_FILE   "DataFirmware"
#define  OTA_TMP_ACT_FILE    "ActFirmware"
#define  OTA_TMP_IRRI_FILE   "IrriFirmware"
#endif

#define NS_CMD_MSG_DOWNLINK	      "kebai/v301/cp/21020401/102c53dd001/17"
#define NS_CMD_OPT_DOWNLINK       "kebai/v301/cp/21020401/102c53dd001/18"
#define NS_CMD_MSG_RESP           "kebai/v301/cp/21020401/102c53dd001/15"
#define NS_CMD_GW_OTA_NOTIFY      "kebai/v301/cp/21020401/102c53dd001/14"
#define NS_CMD_NODE_OTA_NOTIFY    "kebai/v301/cp/21020401/102c53dd001/13"
#define NS_CMD_GW_REBOOT_NODIFY   "kebai/v301/cp/21020401/102c53dd001/21"
#define NS_CMD_HEARTBEAT_RESP     "kebai/v301/cp/21020401/102c53dd001/22"

#define GW_CMD_FALULT_UPLINK      "kebai/v301/uc/21020401/102c53dd001/66"
#define GW_CMD_MSG_UPLINK         "kebai/v301/uc/21020401/102c53dd001/67"
#define GW_CMD_MSG_RESP           "kebai/v301/uc/21020401/102c53dd001/65"
#define GW_CMD_OTA_UPDATE_STA     "kebai/v301/uc/21020401/102c53dd001/64"
#define GW_CMD_HEARTBEAT_UPLINK   "kebai/v301/uc/21020401/102c53dd001/72"


#endif//!@__NETCTXUSEROPTION_H
