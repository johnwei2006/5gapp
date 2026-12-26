/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: OTAService.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-5-27    XuHaiChun      the first version
 * 2021-6-22    XuHaiChun      Modify startHttp
 * 2021-12-14   XuHaiChun      Create Node OTAA Func
 * 2021-12-23   Xuhaichun      Update File
 */
#include "NetCtxPri.h"
#include "NetOTAService.h"
#include "NetHttpMethod.h"
#include "NetCtxJsonHandler.h"

static EventOTAUpgradeArg_t s_EventOTAData;
static  FILE*		s_otaTMPFile = NULL;//OTA        
static  CUTask_t*   s_node_otaa_pid = NULL;
static  netCtx_t*	s_ota_ctx;
static 	uint8_t		s_loraBuffer[1024] = { 0 };
static  uint32_t    s_firware_size = 0;
static volatile uint8_t  s_updateSendCnt;

static pthread_mutex_t s_recvCnt_mutexlock = PTHREAD_MUTEX_INITIALIZER;

static void closeOTAFile(void) {

	if (s_otaTMPFile) {
		
		fclose(s_otaTMPFile);
		s_otaTMPFile = NULL;
	}
}
//TODO
static void startFtp(netCtx_t *ctx) {

	netCtx_t* pCtx = (netCtx_t*)ctx;    
}

static void startHttp(netCtx_t *ctx) {

#ifndef __WIN__
	int sd;
	HTTPParam_T* http = NULL;

	http = http_get(ctx->pri->OTA.tOtaUpdateArg.firmware.url, NULL, ctx->pri->OTA.timeout);
	
	if (http) {

		CULog("http resultLen<%d>!\n", http->len);
		
		system("rm -rf /tmp/*");

		if (s_otaTMPFile) {
			
			closeOTAFile();
		}

		if(ctx->pri->OTA.tOtaUpdateArg.type == OTA_TYPE_NODE_ACT) {
			s_otaTMPFile = fopen(OTA_TMP_ACT_FILE, "wb");
		}else if(ctx->pri->OTA.tOtaUpdateArg.type == OTA_TYPE_NODE_IRRI) {
			s_otaTMPFile = fopen(OTA_TMP_IRRI_FILE, "wb");
		}else if(ctx->pri->OTA.tOtaUpdateArg.type  == OTA_TYPE_NODE_DATA) {
			s_otaTMPFile = fopen(OTA_TMP_DATA_FILE, "wb");
		}else if(ctx->pri->OTA.tOtaUpdateArg.type == OTA_TYPE_GW_APP) {
			s_otaTMPFile = fopen(OTA_TMP_FILE, "wb");
		}
	
		if (s_otaTMPFile) {
			
			if (http->savebuf) {

				fwrite(http->savebuf, http->len, 1, s_otaTMPFile);
				fflush(s_otaTMPFile);
			}

			closeOTAFile();

			CULog("http write file sucess.\n");
		
			ctx->pri->OTA.otastatus = OTA_STATUS_DOWNLOADING_SUCESS;
			ctx->pri->eventHandler(ctx, EVENT_RECV_OTA_DATA, NULL);
		}

		HttpRequest_Destory(http);
	}
	else {
		
		 ctx->pri->OTA.otastatus = OTA_STATUS_DOWNLOADING_FAILURE;
		 ctx->pri->eventHandler(ctx, EVENT_RECV_OTA_DATA, NULL);
	}

	
#else 

	CULog("http write file sucess.\n");

	ctx->pri->OTA.otastatus = OTA_STATUS_DOWNLOADING_SUCESS;
    ctx->pri->eventHandler(ctx, EVENT_RECV_OTA_DATA, NULL);

#endif
}

void* NetGetOTAContext(void) {

	if (s_ota_ctx) {
		
		return s_ota_ctx;
	}

	return NULL;
}

void NetStartOTADownload(void* ctx, EventOTAUpgradeArg_t* ota, void* arg) {

	netCtx_t* pCtx= (netCtx_t *)ctx;

 	if (pCtx->pri->OTA.startdownload) {
		
		CULog("err, ota has start.");

		return;
	}

	char* url = malloc(ota->firmware.urlLenth + 1);
   
	if (url) {
		
		memcpy(url, ota->firmware.url, ota->firmware.urlLenth);
		url[ota->firmware.urlLenth] = '\0';
	}

	pCtx->pri->OTA.tOtaUpdateArg.firmware.url = url;
	pCtx->pri->OTA.startdownload = true;
	pCtx->pri->OTA.retriesCnt = 0;
	pCtx->pri->OTA.tOtaUpdateArg.type = ota->type;
	pCtx->pri->OTA.timeout = DOWNLOAD_OTAA_TIMEOUT;

	memset(pCtx->pri->OTA.tOtaUpdateArg.version, 0, VERSION_LEN_MAX);
	strncpy(pCtx->pri->OTA.tOtaUpdateArg.version, ota->version, VERSION_LEN_MAX);
	
	if (ota->firmware.mid) {

		if (pCtx->pri->OTA.tOtaUpdateArg.firmware.mid) {
			
			free(pCtx->pri->OTA.tOtaUpdateArg.firmware.mid);
		}

		char *mid = malloc(strlen(ota->firmware.mid) + 1);
		
		if (mid) {
			
			memcpy(mid, ota->firmware.mid, strlen(ota->firmware.mid) + 1);
			pCtx->pri->OTA.tOtaUpdateArg.firmware.mid = mid;
		}
		else {
			exit(EXIT_FAILURE);
		}

	}else {
		
		free(pCtx->pri->OTA.tOtaUpdateArg.firmware.url);
		return;
	}
	
	if(IS_UPDATE_NODE_TYPE( ota->type)) {

		pCtx->pri->OTA.tOtaUpdateArg.firmware.node.addr_cnt = ota->firmware.node.addr_cnt;
	}
	
	if (strcmp(ota->sendtype , "http") == 0) {
		
		startHttp(pCtx);
	}
	else if(strcmp(ota->sendtype, "ftp") == 0){
		
		startFtp(pCtx);
	}
	else {
		
		CULog("invaild type.");
	}
	
}

void NetStopOTADownload(void* ctx) {
	
	netCtx_t* pCtx = (netCtx_t*)ctx;
	pCtx->pri->OTA.startdownload = false;

	if (pCtx->pri->OTA.tOtaUpdateArg.firmware.url) {
		
		free(pCtx->pri->OTA.tOtaUpdateArg.firmware.url);
	}

}

void NetOTAUpdateStatus(void* ctx, uint8_t etype, OTA_STATUS status) {

	char valueStr[32] = { 0 };
	uint16_t progress;

	netCtx_t* pCtx = (netCtx_t*)ctx;

	json_item_t* json = json_item_create(JSON_OBJECT, NULL);

	json_object_item_add_subitem(json, J_CREATE_S(T_CMD, T_OTA_P));
    
	json_object_item_add_subitem(json, J_CREATE_I(T_TYPE, etype));


	if (status == OTA_STATUS_DOWNLOADING_FAILURE) {

		json_object_item_add_subitem(json, J_CREATE_S(T_STATUS, DOWNLOAD_PKT_FAILURE));

	}
	else if (status == OTA_STATUS_DOWNLOADING_SUCESS) {

		json_object_item_add_subitem(json, J_CREATE_S(T_STATUS, DOWNLOAD_PKT_SUCESS));

	}
	else if (status == OTA_STATUS_UPGRAD_SUCESS) {

		json_object_item_add_subitem(json, J_CREATE_S(T_STATUS, DOWNLOAD_OTAA_UPDATE_SUCESS));
	}
	else if (status == OTA_STATUS_UPGRAD_FAILURE) {

		json_object_item_add_subitem(json, J_CREATE_S(T_STATUS, DOWNLOAD_OTAA_UPDATE_FAILURE));
	}
	else if (status == OTA_STATUS_UPGRAD_BUSY) {

		json_object_item_add_subitem(json, J_CREATE_S(T_STATUS, DOWNLOAD_OTAA_BUSY));
	}
	else {

		json_object_item_add_subitem(json, J_CREATE_S(T_STATUS, DOWNLOAD_OTAA_UPDATE_FAILURE));
	}

	if (etype == OTA_TYPE_GW_APP) {
	
		json_object_item_add_subitem(json, J_CREATE_S(T_MID, pCtx->pri->OTA.tOtaUpdateArg.firmware.mid));
		json_object_item_add_subitem(json, J_CREATE_S(T_VER, pCtx->pri->OTA.tOtaUpdateArg.version));

		if (status == OTA_STATUS_UPGRAD_SUCESS) {
			
			progress = 10000;
			sprintf(valueStr, "%u.%02u", progress / 100, progress % 100);
			json_object_item_add_subitem(json, J_CREATE_S(T_PERCENT, valueStr));
		}
		
		NetCtxJHSendJson(ctx, json, GW_UNCONFIRM_OTA_RESP, 0, 0, true);

	}
	else if (IS_UPDATE_NODE_TYPE(etype)) {
	
		json_object_item_add_subitem(json, J_CREATE_S(T_VER, pCtx->pri->OTA.tOtaUpdateArg.version));
		json_object_item_add_subitem(json, J_CREATE_S(T_ID, pCtx->pri->OTA.tOtaUpdateArg.firmware.mid));
		if (status != OTA_STATUS_DOWNLOADING_FAILURE && status != OTA_STATUS_DOWNLOADING_SUCESS) {
			
			char buf[20] = {'\0'};
			
			uint8_t *pNodeId = pCtx->pri->OTA.tOtaUpdateArg.firmware.node.node_t->nodeID;
			snprintf(buf, 20, "%02x%02x%02x%02x", pNodeId[0], pNodeId[1], pNodeId[2], pNodeId[3]);
			json_object_item_add_subitem(json, J_CREATE_S(T_NDID, buf));

			if (status == OTA_STATUS_UPGRAD_SUCESS) {
				
				progress = 10000;

				sprintf(valueStr, "%u.%02u", progress / 100, progress % 100);
			}
			else {
				
				progress = pCtx->pri->OTA.tOtaUpdateArg.firmware.node.node_t->progress * 100;
				sprintf(valueStr, "%u.%02u", progress / 100, progress % 100);
			}
		
			json_object_item_add_subitem(json, J_CREATE_S(T_PERCENT, valueStr));
			
		}

		NetCtxJHSendJson(ctx, json, GW_UNCONFIRM_NODE_OTA_RESP, 0, 0, true);
	}  
}

void  NetOTANodeTimerReload(void)
{
	if (s_node_otaa_pid) {
	
		CUTaskSchdule(s_node_otaa_pid);
	}
}

void NetLoRaUpdateProccess(int state)
{
	static uint8_t progress;

	lora_node_t node = LORA_UpdateGerNowNode();           //当前需要升级的节点
	
	if (node == NULL) return;

    printf("NetLoRaUpdateProccess \r\n");

	pthread_mutex_lock(&s_recvCnt_mutexlock);

	netCtx_t* ctx = (netCtx_t*)NetGetOTAContext();

	ctx->pri->OTA.tOtaUpdateArg.firmware.node.node_t = node;
  
	switch (state)
	{
	case LORA_NODE_RESP_STATE_LAST_VERSION:
		//已经升级完成了,上报进度
		node->state = LORA_NODE_UPDATE_STATE_OK;  //升级完成

		printf("update %02X%02X%02X%02X last version\r\n", node->nodeID[0], node->nodeID[1], node->nodeID[2], node->nodeID[3]);
		//执行下一个
		LORA_UpdateSetNextNode();
		LORA_UpdatePutSendEvent();  //发送升级包事件
	
		s_updateSendCnt = 0;
		break;
	case LORA_NODE_RESP_STATE_SAVE_OK:
	case LORA_NODE_RESP_STATE_REPEAT:
		if (node->nowPkt == 0)
		{
			node->state = LORA_NODE_UPDATE_STATE_OK;  //升级完成
			
			NetOTAUpdateStatus(ctx, LORA_UpdateGetNodeType(), OTA_STATUS_UPGRAD_SUCESS);
			//执行下一个
	//        LORA_UpdateSetNextNode();
			s_updateSendCnt = 0;
			 
			break;
		}
		// TODO
		//报告数据升级进度，执行下一包,这里减少上传进度上报次数，减少流量消耗
		if (progress != (uint8_t)node->progress) {

			NetOTAUpdateStatus(ctx, LORA_UpdateGetNodeType(), OTA_STATUS_UPGRAD_BUSY);
 
		}
		//Cloud_UploadLoRaNodeUpdateProgress(node->progress, LORA_GetNowNodeVersion());
		progress = (uint8_t)node->progress;
		s_updateSendCnt = 0;
		LORA_UpdatePutSendEvent();  //发送升级包事件
		printf("update %02X%02X%02X%02X save ok\r\n", node->nodeID[0], node->nodeID[1], node->nodeID[2], node->nodeID[3]);
		break;
	case LORA_NODE_RESP_STATE_TYPE_ERROR:
	case LORA_NODE_RESP_STATE_CHECK_ERROR:
		s_updateSendCnt++;
	default:break;
	}
	pthread_mutex_unlock(&s_recvCnt_mutexlock);
}

static void  *node_Ota_TaskHandler(void* arg) {

#define  DOWN_BUFF_SIZE    512
#define  DOWN_POWER_VALUE  27
#define  DOWN_SFBW_DATR   "SF10BW125"
#define  DOWN_CODE_VALUE  "4/8"

	netCtx_t* ctx = (netCtx_t*)arg;

	while (1) {
		
		lora_node_t node = LORA_UpdateGerNowNode();         //当前需要升级的节点

		if (node != NULL && LORA_UpdateGetSendEvent() == LORA_UPDATE_EVENT_HAPPENED) //lora升级包发送事件
		{
	        
			pthread_mutex_lock(&s_recvCnt_mutexlock);

			if (node->nowPkt == 0) {
				
				s_updateSendCnt += 1;         //0包少发几次
			}
			
			if (++s_updateSendCnt > LORA_UPDATE_SEND_REPEAT)    //发送次数过多
			{
				s_ota_ctx->pri->OTA.tOtaUpdateArg.firmware.node.node_t = node;
				//报告节点升级错误
				if (node->nowPkt != 0)
				{
					printf("node id %s:update %02X%02X%02X%02X send count too many error\n", node->nodeID,node->nodeID[0], node->nodeID[1], node->nodeID[2], node->nodeID[3]);
					
					node->state = LORA_NODE_UPDATE_STATE_OFFLINE;   //认为节点离线，准备发送下一个

					NetOTAUpdateStatus(s_ota_ctx, LORA_UpdateGetNodeType(), OTA_STATUS_UPGRAD_FAILURE);
				}
				else
				{
					printf("node id %s:update %02X%02X%02X%02X UPGRADE Sucess!!\r\n", node->nodeID, node->nodeID[0], node->nodeID[1], node->nodeID[2], node->nodeID[3]);
					node->state = LORA_NODE_UPDATE_STATE_OK;  //升级完成
					NetOTAUpdateStatus(s_ota_ctx, LORA_UpdateGetNodeType(), OTA_STATUS_UPGRAD_SUCESS);
				}

				LORA_UpdateSetNextNode();
	
				s_updateSendCnt = 0;
			
			}
			else
			{
				int j = 0;

				uint32_t  freq = GetInfoCtrChannelFreq();

				uint8_t   buff_down[DOWN_BUFF_SIZE] = { '\0' };
				uint16_t  buff_index = 0;

				buff_down[buff_index] = '{';
				++buff_index;

				j = snprintf((char*)(buff_down + buff_index), DOWN_BUFF_SIZE - buff_index, "\"powe\":%d,\"imme\":true,\"chan\":%1u,\"rfch\":%1u,\"freq\":%.6lf", DOWN_POWER_VALUE,0, 0, ((double)freq / 1e6));

				if (j > 0) {
					
					buff_index += j;
				}
				else {

					LOGERR("ERROR: [down] snprintf failed line %u\n", (__LINE__ - 4));
					exit(EXIT_FAILURE);
				}

				memcpy((void*)(buff_down + buff_index), (void*)",\"codr\":\"4/8\"", 13);
				buff_index += 13;

				memcpy((void*)(buff_down + buff_index), (void*)",\"datr\":\"SF10BW125\"", 19);
				buff_index += 19;

				uint16_t prea = LORA_UpdateGetNodeType() == LORA_NODE_TYPE_ACT ? 8 : 314;//ACT 8,Irri 314,DATA 314
				
				memset(s_loraBuffer, 0, sizeof(s_loraBuffer));	

		 	    uint16_t size = LORA_UpdateCreatPushPkt(s_loraBuffer);  //创建推送帧


				printf("ota send:");

				for (uint16_t i = 0; i < size; i++) {
				
					printf(" %02x", s_loraBuffer[i]);
				}

				printf("\r\n");

				j = snprintf((char*)(buff_down + buff_index), DOWN_BUFF_SIZE - buff_index, ",\"prea\":%d,\"size\":%u", prea, size);
				if (j > 0) {
					buff_index += j;
				}
				else {

					LOGERR("ERROR: [down] snprintf failed line %u\n", (__LINE__ - 4));
					exit(EXIT_FAILURE);
				}

				memcpy((void*)(buff_down + buff_index), (void*)",\"data\":\"", 9);
				buff_index += 9;


				j = bin_to_b64(s_loraBuffer, size, (char*)(buff_down + buff_index), 341);

				if (j >= 0) {
					buff_index += j;
				}
				else {

					LOGERR("ERROR: [down] bin_to_b64 failed line %u\n", (__LINE__ - 5));
					exit(EXIT_FAILURE);
				}

				buff_down[buff_index] = '"';
				++buff_index;
				buff_down[buff_index] = '}';
				++buff_index;

				CULog("update %02X%02X%02X%02X,cnt %u, send %u bytes\n", node->nodeID[0], node->nodeID[1], node->nodeID[2], node->nodeID[3], s_updateSendCnt, size);
				buff_down[buff_index] = '}';
				++buff_index;
				buff_down[buff_index] = '\0'; /* add string terminator, for safety */
			
				CSLoraLPFAddTxpk(buff_down);
			}
			
			pthread_mutex_unlock(&s_recvCnt_mutexlock);

			CUTaskSchdule(s_node_otaa_pid);
		}
		
		CUSleepMS(5);
	}
	
} 

static void execOTASh(void *arg) {

	printf("INFO: Update code script start.\r\n");

	netCtx_t* pCtx = (netCtx_t*)arg;

    if(pCtx) {
		
		uint8_t ota_type = pCtx->pri->OTA.tOtaUpdateArg.type;

		if (ota_type == OTA_TYPE_GW_APP) {
			CULog("execOTASh  OTA  type App\r\n");

			NetOTAUpdateStatus(pCtx, OTA_TYPE_GW_APP, OTA_STATUS_UPGRAD_SUCESS);
#ifndef __WIN__
			system("/home/shell/do_ota.sh "OTA_TMP_FILE);
#endif
			return;
		}
		else if (IS_UPDATE_NODE_TYPE(ota_type)) {
		
			switch(ota_type) {
					
			case OTA_TYPE_NODE_IRRI:

				if (access(OTA_TMP_IRRI_FILE, 0) != -1) {
						
					s_firware_size = CUGetFileSize(OTA_TMP_IRRI_FILE);
					LORA_FirmwareSetSize(s_firware_size);
				}

				break;
			case OTA_TYPE_NODE_DATA:

				if (access(OTA_TMP_DATA_FILE, 0) != -1) {

					s_firware_size = CUGetFileSize(OTA_TMP_DATA_FILE);
					LORA_FirmwareSetSize(s_firware_size);
				}

				break;
			case OTA_TYPE_NODE_ACT:
					
				if (access(OTA_TMP_ACT_FILE, 0) != -1) {

					s_firware_size = CUGetFileSize(OTA_TMP_ACT_FILE);
					LORA_FirmwareSetSize(s_firware_size);
				}

				break;

			}
			
			LORA_FirmwareCheckCRC();
			LORA_UpdateSetFirstNode();
			LORA_UpdatePutSendEvent();
			CULog("Node fireware size %d", s_firware_size);
		
		}		
		
	}

}

static void node_ota_timeout(void *arg) {

	CULog("WARNING: Node OTA TIMEOUT!!!\r\n");
	LORA_UpdatePutSendEvent();
}

static void  ota_upgrad_event(netCtx_t* ctx, uint32_t delay_time , void* arg) {

	/*delay 5 second after exec OTA */
	CULog("ota_upgrad_event event happen!");

	CUTaskDelayDo(execOTASh, delay_time, ctx);
}

void NetOTAServiceInit(void* ctx) {

	s_ota_ctx = (netCtx_t*)ctx;

	crc8_table_init();
	crc16_table_init();

	memset(&s_EventOTAData, 0, sizeof(s_EventOTAData));

	s_ota_ctx->pri->OTA.eventOtaHandler = ota_upgrad_event;

	s_node_otaa_pid = CUTaskCreate(node_ota_timeout, LORA_UPDATE_SEND_SECOND, 0, s_ota_ctx, CU_PRIORITYLOW);

	pthread_t thrid_node;
	pthread_create(&thrid_node, NULL, node_Ota_TaskHandler, s_ota_ctx);
	
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
