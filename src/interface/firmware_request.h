#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VERSION_LEN_MAX					  24

#define DOWNLOAD_PKT_START                "1"
#define DOWNLOAD_PKT_BUSY                 "2"
#define DOWNLOAD_PACKET_SUCCESS               "3"  //下载成功
#define DOWNLOAD_PKT_FAILURE              "4"
#define DOWNLOAD_OTAA_BUSY                "6" //升级中
#define DOWNLOAD_OTAA_UPDATE_SUCCESS       "7"
#define DOWNLOAD_OTAA_UPDATE_FAILURE      "8"

#define IS_UPDATE_NODE_TYPE(type)  (type == OTA_TYPE_NODE_ACT || type == OTA_TYPE_NODE_IRRI || type == OTA_TYPE_NODE_DATA)

typedef enum {
	OTA_STATUS_IDLE = 0,            //空闲
	OTA_STATUS_DOWNLOADING_START,   //开始下载
	OTA_STATUS_DOWNLOADING,         //下载中
	OTA_STATUS_DOWNLOAD_SUCCESS,  //下载成功
	OTA_STATUS_DOWNLOADING_FAILURE, //下载失败
	OTA_STATUS_UPGRADING_START ,    //开始升级
	OTA_STATUS_UPGRADE_BUSY ,     //升级中
	OTA_STATUS_UPGRADE_SUCCESS,   //升级成功
	OTA_STATUS_UPGRADE_FAILURE,  //升级失败
}firmware_status_t;

typedef enum {

	OTA_TYPE_GW_APP = 0,
	OTA_TYPE_GW_UBOOT,
	OTA_TYPE_GW_KERNEL,
	OTA_TYPE_GW_FILESYSTEM,
	OTA_TYPE_ALL,
	OTA_TYPE_NODE_ACT = 8,
	OTA_TYPE_NODE_IRRI = 9,
	OTA_TYPE_NODE_DATA = 10,
	OTA_TYPE_INVALID
}firmware_type_t;

typedef struct {
    firmware_type_t type;
    char version[VERSION_LEN_MAX];
    struct {
        const char *message_id;
        const char *url;
        const char *md5;
    } firmware;
    size_t node_count;
    const char *node_ids[UINT8_MAX];
} firmware_request_t;
