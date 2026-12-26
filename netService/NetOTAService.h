#ifndef __NETOTASERVICE_H
#define __NETOTASERVICE_H
#include "../lora/node.h"
#include "./NetDef.h"

#define VERSION_LEN_MAX					  24 

#define DOWNLOAD_PKT_START                "1"
#define DOWNLOAD_PKT_BUSY                 "2"
#define DOWNLOAD_PKT_SUCESS               "3"  //下载成功
#define DOWNLOAD_PKT_FAILURE              "4"
#define DOWNLOAD_OTAA_BUSY                "6" //升级中
#define DOWNLOAD_OTAA_UPDATE_SUCESS       "7"
#define DOWNLOAD_OTAA_UPDATE_FAILURE      "8"

#define IS_UPDATE_NODE_TYPE(type)  (type == OTA_TYPE_NODE_ACT || type == OTA_TYPE_NODE_IRRI || type == OTA_TYPE_NODE_DATA)

typedef enum {
	OTA_STATUS_IDLE = 0,            //空闲
	OTA_STATUS_DOWNLOADING_START,   //开始下载
	OTA_STATUS_DOWNLOADING,         //下载中
	OTA_STATUS_DOWNLOADING_SUCESS,  //下载成功
	OTA_STATUS_DOWNLOADING_FAILURE, //下载失败
	OTA_STATUS_UPGRADING_START ,    //开始升级
	OTA_STATUS_UPGRAD_BUSY ,     //升级中
	OTA_STATUS_UPGRAD_SUCESS,   //升级成功
	OTA_STATUS_UPGRAD_FAILURE,  //升级失败
}OTA_STATUS;

typedef enum {

	OTA_TYPE_GW_APP = 0,
	OTA_TYPE_GW_UBOOT,
	OTA_TYPE_GW_KERNEL,
	OTA_TYPE_GW_FILESYSTEM,
	OTA_TYPE_ALL,
	OTA_TYPE_NODE_ACT = 8,
	OTA_TYPE_NODE_IRRI = 9,
	OTA_TYPE_NODE_DATA = 10,
	OTA_TYPE_INVAILD
}OTA_TYPE_E;

typedef struct {

	OTA_TYPE_E type;
	char version[VERSION_LEN_MAX];

	const char* sendtype;
	struct {

		int urlLenth;
	    char* mid;
		char* url;	
	    uint8_t* md5;
		
		struct {
			uint8_t node_tag[4];
			uint16_t addr_cnt;
			lora_node_t node_t;
		}node;
	}firmware;
	
}EventOTAUpgradeArg_t;


void  NetLoRaUpdateProccess(int state);
void* NetGetOTAContext(void);
void  NetOTAUpdateStatus(void* ctx, uint8_t etype, OTA_STATUS status);
void  NetStartOTADownload(void* ctx, EventOTAUpgradeArg_t* ota, void* arg);
void  NetStopOTADownload(void* ctx);
void  NetOTANodeTimerReload(void);
void  NetOTAServiceInit(void* ctx);
#endif//!@__OTASERVICE_H