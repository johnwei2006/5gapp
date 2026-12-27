#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FIRMWARE_VERSION_LENGTH_MAX					  24

#define FIRMWARE_STATUS_CODE_DOWNLOAD_START                "1"
#define FIRMWARE_STATUS_CODE_DOWNLOAD_BUSY                 "2"
#define FIRMWARE_STATUS_CODE_DOWNLOAD_SUCCESS               "3"  //下载成功
#define FIRMWARE_STATUS_CODE_DOWNLOAD_FAILURE              "4"
#define FIRMWARE_STATUS_CODE_UPGRADE_BUSY                "6" //升级中
#define FIRMWARE_STATUS_CODE_UPGRADE_SUCCESS       "7"
#define FIRMWARE_STATUS_CODE_UPGRADE_FAILURE      "8"

#define FIRMWARE_TYPE_IS_NODE(type)  (type == FIRMWARE_TYPE_NODE_ACT || type == FIRMWARE_TYPE_NODE_IRRIGATION || type == FIRMWARE_TYPE_NODE_DATA)

typedef enum {
	FIRMWARE_STATUS_IDLE = 0,            //空闲
	FIRMWARE_STATUS_DOWNLOADING_START,   //开始下载
	FIRMWARE_STATUS_DOWNLOADING,         //下载中
	FIRMWARE_STATUS_DOWNLOAD_SUCCESS,  //下载成功
	FIRMWARE_STATUS_DOWNLOADING_FAILURE, //下载失败
	FIRMWARE_STATUS_UPGRADING_START ,    //开始升级
	FIRMWARE_STATUS_UPGRADE_BUSY ,     //升级中
	FIRMWARE_STATUS_UPGRADE_SUCCESS,   //升级成功
	FIRMWARE_STATUS_UPGRADE_FAILURE,  //升级失败
}firmware_status_t;

typedef enum {

	FIRMWARE_TYPE_GATEWAY_APP = 0,
	FIRMWARE_TYPE_GATEWAY_UBOOT,
	FIRMWARE_TYPE_GATEWAY_KERNEL,
	FIRMWARE_TYPE_GATEWAY_FILESYSTEM,
	FIRMWARE_TYPE_ALL,
	FIRMWARE_TYPE_NODE_ACT = 8,
	FIRMWARE_TYPE_NODE_IRRIGATION = 9,
	FIRMWARE_TYPE_NODE_DATA = 10,
	FIRMWARE_TYPE_INVALID
}firmware_type_t;

typedef struct {
    firmware_type_t type;
    char version[FIRMWARE_VERSION_LENGTH_MAX];
    struct {
        const char *message_id;
        const char *url;
        const char *md5;
    } firmware;
    size_t node_count;
    const char *node_ids[UINT8_MAX];
} firmware_request_t;
