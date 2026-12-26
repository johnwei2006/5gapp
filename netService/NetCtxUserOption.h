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

#endif//!@__NETCTXUSEROPTION_H
