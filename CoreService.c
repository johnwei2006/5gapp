/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: 
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-25     XuHaiChun      the first version
 * 2021-4-26     XuZhenXing     Update print messages
 * 2021-6-12     XuHaiChun      Add OTAA Base funciton 
 * 2021-12-2     XuHaiChun      Add Node OTAA base function
 * 2023-12-22    XuHaiChun      Add Lora Running And Fault Monito 
 * 2023-1-18     XuhaiChun      Add History Message Refactor the Code 
 * 2024-11-14    XuhaiChun      Add Heartbeat Uplink Default time Use For fault-tolerant
 */
#include "CSLora.h"
#include "CoreService.h"
#include "CoreServiceInternal.h"
#include "MonitoSoftService.h"
#include "Config.h"

#define NETWORK_INVAILD_MAXTIME   (120 * 1000) /*2min*/
#define LOG_STATUS_DELAY		  (20000)
#define LORA_MONITO_TIMEOUT		  (30 * 60 * 100)  /*ms*/
#define UPLINK_HB_MIN_TIME		  (60)
#define UPLINK_KEEPALVE_MIN_TIME  (60)
#define UPLINK_RETRIES_COUNT	  (3)
#define UPLINK_QUEUE_SIZE	      (200)
#define UPLINK_SEND_TIMEOUT	      (2000)
#define UPLINK_HISTORY_SEND_TIMEOUT  (10000)
#define UPLINK_UID_SIZE			  (30)

typedef struct UplinkQueueItem_st {
	char* jsonStr;
	uint8_t  retries;
	char uid[UPLINK_UID_SIZE];
	uint32_t mid;
	uint64_t sendTime;
	CULIST_ENTRY(struct UplinkQueueItem_st);
} UplinkQueueItem_t;

typedef enum queue_type_et {

	QUEUE_TYPE_CURRENT_UPLINK,
	QUEUE_TYPE_HISTORY_UPLINK,
}queue_type_e;

static UplinkQueueItem_t s_uplinkList;
static UplinkQueueItem_t s_uplinkHistoryList;
static uint64_t          s_network_disconnect_time;
static void*             s_taskHdlMonito = NULL;
static char				 s_otaFileMD5[33];
static uint8_t           s_otaFileVersion[12];
static void*             s_NetworkMonitoThreadWatchdog = NULL;
static pthread_mutex_t   s_monito_mutex = PTHREAD_MUTEX_INITIALIZER;

CoreService_t g_tCoreService;

static void netCtxLock(void) {

	pthread_mutex_lock(&s_monito_mutex);
}

static void netCtxUnLock(void) {

	pthread_mutex_unlock(&s_monito_mutex);
}

static void logStatus(void)
{
	static uint64_t lastPrintTime;

	if (CUTickMS() - lastPrintTime > LOG_STATUS_DELAY) {
		int rxnb, rxok, txok, rxbad, rxnocrc;
		CSLoraLPFGetRXTXCount(&rxnb, &rxok, &txok, &rxbad, &rxnocrc);
		uint32_t upCount = g_tCoreService.upCount;
		uint32_t downCount = g_tCoreService.downCount;
		char online = NetCtxServiceIsOnline(g_tCoreService.Ctx);
		double rxratio = rxnb ? rxok * 1.0 / rxnb : 0;
		double txratio = downCount ? txok * 1.0 / downCount : 0;
		double txrxratio = rxok ? txok * 1.0 / rxok : 0;
		double upratio = upCount ? g_tCoreService.upACKCount * 1.0 / upCount : 0;

#if M_OPTION_ENABLE_CSLOG > 0 
		LOG("################### status #############################");
		LOG("online        =%d", online);
		LOG("rxok ratio: %f, rxok: %d, rxnb: %d, rxbad: %d, rxnocrc: %d", rxratio, rxok, rxnb, rxbad, rxnocrc);
		LOG("txok ratio: %f, txok: %d, downcnt: %d", txratio, txok, downCount);
		LOG("txrx ratio: %f, txok: %d, rxok: %d", txrxratio, txok, rxok);
		LOG("upok ratio: %f, upackcnt: %d, upcnt: %d", upratio, g_tCoreService.upACKCount, upCount);
		LOG("RF   radio      keepalive invaild time:%d(s)", g_tCoreService.lora.lora_keepalive_time / 100);
		LOG("########################################################");
#endif
		lastPrintTime = CUTickMS();
	}
}

static void uplinkQueueAssertMonito(void) {

	system("reboot");
}

static int getUplinkQueueSize(uint8_t queue_type)
{
	int n = 0;
	UplinkQueueItem_t* item;
	UplinkQueueItem_t* tmp_list = NULL;
	if (queue_type == QUEUE_TYPE_CURRENT_UPLINK) {
		
		tmp_list = &s_uplinkList;
	}
	else if (queue_type == QUEUE_TYPE_HISTORY_UPLINK) {
		
		tmp_list = &s_uplinkHistoryList;
	}

	if (tmp_list) {
		
		CUListForeach(tmp_list, item) {

			n++;
		}
	}

	return n;
}

static void* networkMonitoThread(void* arg)
{
//	int network_keepalive_period = DEFAULT_KEEPALIVE_PERIOD;

    s_NetworkMonitoThreadWatchdog = MSServiceRegister(NETWORKMONITO_THREAD_WATCHDOG, THREAD_MAX_COUNT);
	
    while (1) {

        MSFeedSoftWtdInform(s_NetworkMonitoThreadWatchdog);

        CUSleepMS(2000);
    }
}

#if EN_HISTORY_SQLDB > 0
static void historyUplinkHandle(void) {

	int n = 0;

	UplinkQueueItem_t* item = NULL;

	if (!NetCtxServiceIsOnline(g_tCoreService.Ctx)) {
		
		return;
	}

	if (CUListFirst(&s_uplinkHistoryList) == NULL) {
		
		return;
	}

	json_item_t* rxpkJson = json_item_create(JSON_ARRAY, "rxpk");

	uint32_t mid = NetCtxGetNextMid(g_tCoreService.Ctx);

	CUListForeach(&s_uplinkHistoryList, item) {
	
		if (n > 10) {
			break;
		}

		if (item) {
			
			if (CUTickMS() - item->sendTime < UPLINK_HISTORY_SEND_TIMEOUT) {

				continue;
			}
			
			item->mid = mid;
			item->sendTime = CUTickMS();

			if (item->jsonStr) {

				json_item_t* newjson = json_item_parse_from_text(item->jsonStr);  
				
				json_item_add_subitem(rxpkJson, newjson);
			
				n++;
				DBServiceUpdateUpRecord(item->uid, item->jsonStr);
				CUListDel(item);
				free(item->jsonStr);
				free(item);
			}
		}
		
	}

	if (n > 0) {
#if M_OPTION_ENABLE_CSLOG > 0	
		LOG("send history data uplink");
#endif
		NetCtxJsonSendUplink(g_tCoreService.Ctx, rxpkJson, T_HISTORY_UPLINK);
	}
	else {
		json_item_destroy(rxpkJson);
	}
}

#endif

static void queue_node_destory(void *node) {
	
	UplinkQueueItem_t* tmp_item = node;
	
	if (tmp_item) {

		CUListDel(tmp_item);

		if (tmp_item->jsonStr) {

			free(tmp_item->jsonStr);
			free(tmp_item);
		}
		else {

			free(tmp_item);
		}
	}
}

static void uplinkHandle(void)
{
	static uint32_t cnt = 0;
	static uint32_t second = 0;
	int n = 0;
	uint32_t mid;

	UplinkQueueItem_t* item = NULL;
	json_item_t* rxpkJson = NULL;

	if (g_tCoreService.lora.lora_keepalive_time > LORA_MONITO_TIMEOUT) {
    /* check whether lora device crash error*/
#ifndef __WIN__
		LOGERR("WARN: lora device may be death halt!!!");
		system("reboot");
#else
		exit(EXIT_FAILURE);
#endif
	}

	if (CUListFirst(&s_uplinkList) == NULL) {
		
		g_tCoreService.lora.lora_keepalive_time++;

		return;
	}else {

		g_tCoreService.lora.lora_keepalive_time = 0;
	}

	CUListForeach(&s_uplinkList, item) {
	
		if (item) {
			
			if (CUTickMS() - item->sendTime < UPLINK_SEND_TIMEOUT) {

				continue;
			}
	
			item->sendTime = CUTickMS() ;
			item->retries++;

			if (item->retries > UPLINK_RETRIES_COUNT) {
#if EN_HISTORY_SQLDB > 0
				//insert history db
				if (WAVE_MESSAGE_UNCONFIRM == CSLoraMessageType(item->jsonStr)) {

					DBServiceInsertUpRecord(item->uid, item->jsonStr);
				}
#endif
				queue_node_destory(item);
				continue;
			}else {	

				rxpkJson = json_item_create(JSON_ARRAY, "rxpk");
				mid = NetCtxGetNextMid(g_tCoreService.Ctx);
				item->mid = mid;

				if (item->jsonStr) {

					json_item_t* newjson = json_item_parse_from_text(item->jsonStr);
					json_item_add_subitem(rxpkJson, newjson);	
					
					break;
				}
			}

		}
		
	}

	g_tCoreService.upCount++;
		
	if (rxpkJson) {
			
		NetCtxJsonSendUplink(g_tCoreService.Ctx, rxpkJson, T_UPLINK);
	}
}

void CSUplinkQueueInsert(const char* str)
{
	json_item_t* json = json_item_parse_from_text(str);  
	if (!json) {
#if M_OPTION_ENABLE_CSLOG > 0
		LOGERR("uplink data parse json fail, str=%s", str);
#endif
		return;
	}

	json_item_t* rxpkJson = json_item_get_subitem_by_name(json, "rxpk"); 
	if (!rxpkJson) {
#if M_OPTION_ENABLE_CSLOG > 0
		LOGERR("no rxpk, str=%s", str);
#endif
		json_item_destroy(json);
		return;
	}

#if M_OPTION_ENABLE_CSLOG > 0
	 LOG("uplink add, queusize=%d", getUplinkQueueSize(QUEUE_TYPE_CURRENT_UPLINK));
#endif

	int n = json_item_get_subitem_count(rxpkJson);

	 for (uint8_t i = 0; i < n; i++) {
		
		UplinkQueueItem_t* item = NULL;
		
		item = (UplinkQueueItem_t *)malloc(sizeof(UplinkQueueItem_t));

		if (item) {
			
			memset(item, 0, sizeof(UplinkQueueItem_t));

			json_item_t* rxpkItem = json_item_get_subitem_by_index(rxpkJson, i);
					 
			item->jsonStr = malloc(sizeof(uint8_t) * json_item_eval_parse_text_len(rxpkItem) + 1);
				
			if (item->jsonStr) {

				sprintf(item->uid, "%u-%09d", (uint32_t)time(NULL), rand());

				json_item_parse_to_text(rxpkItem, item->jsonStr);
				
				if (NetCtxServiceIsOnline(g_tCoreService.Ctx)) {
						
					item->sendTime = CUTickMS() - UPLINK_SEND_TIMEOUT - 1;
						
					if (getUplinkQueueSize(QUEUE_TYPE_CURRENT_UPLINK) < UPLINK_QUEUE_SIZE) {
						
						CUListAdd(&s_uplinkList, item);

					}else {
					   
						free(item->jsonStr);
						free(item);
					}
						
				}else {

#if DEF_DBSQL_ENABLE > 0
					#if M_OPTION_ENABLE_CSLOG > 0
					LOG("Insert unup packets to db_sql");
					#endif
					if (WAVE_MESSAGE_UNCONFIRM == CSLoraMessageType(item->jsonStr)) {
						
						DBServiceInsertUpRecord(item->uid, item->jsonStr);
					}

					free(item->jsonStr);
					free(item);
#endif
				}
			}else {

				free(item);
			}
		}else {
			
			exit(EXIT_FAILURE);
		 }
		
	 }
	
	 json_item_destroy(json);
}

static void taskHandle(void* task)
{	
	static uint64_t lastTime;
	
	if (lastTime == 0) {
		lastTime = CUTickMS();
	}

	NetSysTimePass((mtime_t)(CUTickMS() - lastTime));
	lastTime = CUTickMS();

	NetCtxServiceHandlePoll(g_tCoreService.Ctx);	
	NetCtxServiceBackPoll(g_tCoreService.Ctx);
	uplinkHandle();
#if EN_HISTORY_SQLDB > 0
	historyUplinkHandle();
#endif
	logStatus();
	MSFeedSoftWtdInform(s_taskHdlMonito);
}

static void handleUplinkSuccess(uint32_t mid)
{
	g_tCoreService.upACKCount++;
	UplinkQueueItem_t* item = NULL;
	
	CUListForeach(&s_uplinkList, item) {

		if(item) {

			if (item->mid != mid) {
				continue;
			}

			if(item->jsonStr) {

				CUListDel(item);

				free(item->jsonStr);
        		free(item);

			}else {

				CUListDel(item);
				free(item);
			
			}
		}
	
	}

#if M_OPTION_ENABLE_CSLOG > 0
	LOG("uplink success, queuesize=%d", getUplinkQueueSize(QUEUE_TYPE_CURRENT_UPLINK));
#endif
}

static void handleDownLink(void *arg)
{
	char tmpText[2048];

	json_item_t *txpk = NULL;

	if (arg) {
		
		txpk = (json_item_t*)arg;
		json_item_parse_to_text(txpk, tmpText);
	  
		CSLoraLPFAddTxpk(tmpText);
	}
}

static void handleOTA(netCtx_t* ctx, void *arg){
	 
	int rc = 0;

	NetStopOTADownload(ctx);

	if (ctx->pri->OTA.otastatus == OTA_STATUS_DOWNLOADING_FAILURE) {
		/* download removte error or http timeout And other error. */
		 NetOTAUpdateStatus(ctx, ctx->pri->OTA.tOtaUpdateArg.type, OTA_STATUS_DOWNLOADING_FAILURE);

		return;
	}

	char md5Text[33] = {'\0'};

	if(ctx->pri->OTA.tOtaUpdateArg.type == OTA_TYPE_NODE_DATA) {

		 CULog("########  OTA_TYPE_NODE_DATA  #######\r\n");
		 rc = caculateFileMD5(OTA_TMP_DATA_FILE, md5Text);
		
	}else if(ctx->pri->OTA.tOtaUpdateArg.type == OTA_TYPE_NODE_ACT) {
		
	   	printf("######## OTA_TYPE_NODE_ACT  #######\r\n");
	     rc = caculateFileMD5(OTA_TMP_ACT_FILE, md5Text);
		
	}else if(ctx->pri->OTA.tOtaUpdateArg.type == OTA_TYPE_NODE_IRRI) {
			
	  	 CULog("######## OTA_TYPE_NODE_IRRI  #######\r\n");
		  rc = caculateFileMD5(OTA_TMP_IRRI_FILE, md5Text);
		  
	}else if(ctx->pri->OTA.tOtaUpdateArg.type == OTA_TYPE_GW_APP) {
	
		  rc = caculateFileMD5(OTA_TMP_FILE, md5Text);
	}
	
#ifndef __WIN__
	if (rc != 0) {
		
		LOGERR("ota file open err!!!");
		goto err;
	}

	if (strcmp(md5Text, s_otaFileMD5) == 0) {
		
		CULog("ota file download update sucess.");


		NetOTAUpdateStatus(ctx, ctx->pri->OTA.tOtaUpdateArg.type, OTA_STATUS_DOWNLOADING_SUCESS);


		if (ctx->pri->OTA.eventOtaHandler) {
			
			ctx->pri->OTA.eventOtaHandler(ctx, 5000, s_otaFileVersion); //5sec after upgrad start
		}

		return;
	}else{
		
		printf("ota file mic calculate error!!!");

		goto err;
	}
#else 

	NetOTAUpdateStatus(ctx, ctx->pri->OTA.tOtaUpdateArg.type, OTA_STATUS_DOWNLOADING_SUCESS);


	if (ctx->pri->OTA.eventOtaHandler) {

		ctx->pri->OTA.eventOtaHandler(ctx, 5000, s_otaFileVersion); //5sec after upgrad start
	}

	return;
#endif
err:
	NetOTAUpdateStatus(ctx, ctx->pri->OTA.tOtaUpdateArg.type, OTA_STATUS_DOWNLOADING_FAILURE);
#ifndef __WIN__
	system("rm -rf /tmp/*");
#endif
} 

static void startGatewayOTA(netCtx_t* ctx, void *arg) {
		 
	EventOTAUpgradeArg_t* notify = (EventOTAUpgradeArg_t*)arg;

	const ConfigInfo_t *gw_config_info = ConfigGetInfo();

	memset(s_otaFileMD5, 0 ,sizeof(s_otaFileMD5));
	memset(s_otaFileVersion, 0, sizeof(s_otaFileVersion));
	
	if (strcmp(gw_config_info->version, notify->version) == 0) {
		
		LOGERR("WARNING:It's the latest version aleady!!!");
		NetOTAUpdateStatus(ctx, OTA_TYPE_GW_APP, OTA_STATUS_UPGRAD_FAILURE);
		return;
	}

	memcpy(s_otaFileMD5, notify->firmware.md5, sizeof(s_otaFileMD5));
	memcpy(s_otaFileVersion, notify->version, sizeof(s_otaFileVersion));

#if M_OPTION_ENABLE_CSLOG >0
	LOG("#### startOTA version<%s>, md5 %s ####", s_otaFileVersion, s_otaFileMD5);
#endif
	NetStartOTADownload(ctx, notify, NULL);
}

static void startNodeOTA(netCtx_t* ctx, void *arg) {

	char* version = NULL;

	EventOTAUpgradeArg_t* notify = (EventOTAUpgradeArg_t*)arg;
	
  	memset(s_otaFileMD5, 0 ,sizeof(s_otaFileMD5));
	memset(s_otaFileVersion, 0, sizeof(s_otaFileVersion));

	memcpy(s_otaFileMD5, notify->firmware.md5, sizeof(s_otaFileMD5));
	memcpy(s_otaFileVersion, notify->version, sizeof(s_otaFileVersion));

	#if M_OPTION_ENABLE_CSLOG >0
	LOG("#### startOTA version %s, md5 %s ####", s_otaFileVersion, s_otaFileMD5);
	#endif
	
	NetStartOTADownload(ctx, notify, NULL);
	
}

static void execRebootSh(void* arg) {

	system("reboot");
}
static void handleReboot(netCtx_t* ctx, void* arg) {

	CULog("Warnning: device will reboot after 5 Seconds");
	CUTaskDelayDo(execRebootSh, 5000, ctx);
}

static void handleHeartbeatResp(netCtx_t* ctx, uint32_t arg) {
	
	CULog("event recv: heartbeat resp");
	ctx->pri->waitHbRespFailCount = 0;
}

static void eventHandler(netCtx_t* ctx, uint8_t evt, void* arg)
{
	uint32_t mid;

	if (evt == EVENT_RECV_UPLINK_RESP) {
		mid  = *(uint32_t*)arg;
		handleUplinkSuccess(mid);

	} else if (evt == EVENT_RECV_DOWNLINK_RESP || evt == EVENT_RECV_OPTCTRL_REQ) {
		
		handleDownLink(arg);
	}
	else if (evt == EVENT_RECV_GW_OTA_NOTIFY) {
		
		startGatewayOTA(ctx, arg);
		
	}else if(evt == EVENT_RECV_NODE_OTA_NOTIFY) {

		startNodeOTA(ctx, arg);
	}
	else if (evt == EVENT_RECV_OTA_DATA) {
	
		handleOTA(ctx,arg);
	}
	else if (evt == EVENT_RECV_GW_REBOOT_NODIFY) {
		
		handleReboot(ctx, arg);
	}
	else if (evt == EVENT_RECV_HEARTBEAT_RESP) {
	
		mid = *(uint32_t*)arg;
		handleHeartbeatResp(ctx, mid);
	}
}

void CSInsertUnupPacket(const char* uid, const char* msg)
{
	UplinkQueueItem_t* item = NULL;
	
	if (!NetCtxServiceIsOnline(g_tCoreService.Ctx)) {
		
		return;
	}

	item = malloc(sizeof(UplinkQueueItem_t));

	if(item) {

		item->jsonStr = CUStringDup(msg);

		if(item->jsonStr) {

				item->sendTime = CUTickMS() - UPLINK_HISTORY_SEND_TIMEOUT - 1;

	            strcpy(item->uid, uid);
				
				if (getUplinkQueueSize(QUEUE_TYPE_HISTORY_UPLINK) < UPLINK_QUEUE_SIZE) {
					
					LOG("insert unup packet");
					CUListAdd(&s_uplinkHistoryList, item);
				}else {

					 free(item->jsonStr);
					 free(item);
			 	}
		}else {

			free(item);
		}
	}else {

		 exit(EXIT_FAILURE);				
	}
	
}

void CSStart(void)
{
    CSLoraInit();

	CUTask_t* task  = CUTaskCreate(taskHandle, 0, 1, NULL, CU_PRIORITYLOW);
    if (!task) {
        LOGERR("Create taskHandle failed.");
        exit(EXIT_FAILURE);
    }
    CUTaskSchdule(task);

    const ConfigInfo_t *pConfig = ConfigGetInfo();
    netCtxPlatformCfg_t platformConfig;
    platformConfig.keepAliveInterval = pConfig->keepaliveInterval;
	
	if (platformConfig.keepAliveInterval < UPLINK_KEEPALVE_MIN_TIME) {
		
		platformConfig.keepAliveInterval = UPLINK_KEEPALVE_MIN_TIME;
	}

    platformConfig.serverUrl = pConfig->serverAddress;
    platformConfig.clientid = pConfig->clientid;
    platformConfig.projectid = pConfig->projectid;
    platformConfig.gatewayid = pConfig->gatewayid_str;

	platformConfig.heartbeatInterval = pConfig->heartbeatInterval;

	if (platformConfig.heartbeatInterval < UPLINK_HB_MIN_TIME) {
		
		platformConfig.heartbeatInterval = UPLINK_HB_MIN_TIME;
	}

    memset(&g_tCoreService, 0,
		sizeof(g_tCoreService));
    g_tCoreService.Ctx = NetCtxServiceCreate();
    if (!g_tCoreService.Ctx) {
        LOGERR("Create NetCtxService failed.");
        exit(EXIT_FAILURE);
    }

	g_tCoreService.Ctx->pri->event_Lock = netCtxLock;
	g_tCoreService.Ctx->pri->event_UnLock = netCtxUnLock;
   
	if (NetCtxSetPlatformCfg(g_tCoreService.Ctx, &platformConfig) != MQTTASYNC_SUCCESS) {
        LOGERR("Cannot initialize MQTT client");
        exit(EXIT_FAILURE);
    }
	NetServiceInitialize(g_tCoreService.Ctx);
	NetOTAServiceInit(g_tCoreService.Ctx);
    NetCtxConnectionManagerStart(g_tCoreService.Ctx);
    NetCtxSetEventHandler(g_tCoreService.Ctx, eventHandler);

    s_taskHdlMonito = MSServiceRegister("cs_taskObserver", THREAD_MAX_COUNT);

    pthread_t pid;
    
	if (pthread_create(&pid, NULL, networkMonitoThread, NULL) != 0) {
        LOGERR("Create nerworkMonitoThread failed.");
    }
    /* Uplink datas list */
    CUListInit(&s_uplinkList);

#if EN_HISTORY_SQLDB > 0
	/*Uplink History datas list*/
	CUListInit(&s_uplinkHistoryList);
#endif
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
