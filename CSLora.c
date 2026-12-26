/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-3-3     XuHaiChun       the first version
 * 2021-4-23    XuZhenXing      Cleanup for codes
 * 2023-12-28   XuHaiChun       Modify downlink list and actwave control priority
 * 2024-01-08   XuHaiChun       Modify common list 
 */
#include "CSLora.h"
#include "userOptions.h"
#include "CoreService.h"
#include "CoreServiceInternal.h"

#define  IRRWAVE_PREAMBLE           314
#define  ACTWAVE_PREAMBLE           8

typedef enum {
    UPDATE_TYPE_RF_CONF,
    UPDATE_TYPE_IF_CONF,
    UPDATE_TYPE_COORD,
    UPDATE_TYPE_PACKET,
    UPDATE_TYPE_PACKETACK,
} UpdateType_t;

typedef struct {
    UpdateType_t type;
    int index;
    struct lgw_conf_rxrf_s rfconf;
    struct lgw_conf_rxif_s ifconf;
    struct coord_s coord;
    char* str;
} UpdateInfo_t;

typedef struct TxpkListItem_st {
    char* str;
    struct list_head list;
} TxpkListItem_t;

static   TxpkListItem_t  s_txpkList;
static   pthread_mutex_t s_txpkListLock = PTHREAD_MUTEX_INITIALIZER;  

static void updateInMain(UpdateInfo_t* info)
{
    if (info->type == UPDATE_TYPE_PACKET) {
        CSUplinkQueueInsert(info->str);
        free(info->str);
    }
    
    free(info);
}

void CSLoraLPFSend(const char* str)
{
#if M_OPTION_ENABLE_CSLOG > 0
    LOG("recv: %s", str);
#endif

    UpdateInfo_t* info = NULL;

    info = malloc(sizeof(UpdateInfo_t));
    if (info) {
        memset(info, 0, sizeof(UpdateInfo_t));

        info->type = UPDATE_TYPE_PACKET;
        info->str = malloc(strlen(str) + 1);

        if (info->str) {
            memset(info->str, 0, strlen(str) + 1);
            strncpy(info->str, str, strlen(str));

            CUTaskDelayDo(updateInMain, 0, info);
        } else {
            free(info);
            info = NULL;
        }
    } else {
        exit(EXIT_FAILURE);
    }
}

void CSLoraLPFAddTxpk(const char* str)
{
    uint16_t preamble = 0;
  
    JSON_Value* root_val = NULL;
    JSON_Object* txpk_obj = NULL;
    JSON_Value* val = NULL;

    TxpkListItem_t* item = (TxpkListItem_t *)malloc(sizeof(TxpkListItem_t));

    if (item) {
        item->str = CUStringDup(str);

#if M_OPTION_ENABLE_CSLOG > 0
        LOG("txpk:%s", item->str);
#endif 
        if (item->str) {
#if EN_ACT_PRIORITY > 0
           /* analysis node control type and actwave insert into list head*/
			root_val = json_parse_string_with_comments(item->str);

			if (root_val == NULL) {
         
                LOGERR("WARNING: [txpk] invalid JSON, exec aborted"); 	
              
                goto err;
           
       	    }

            txpk_obj = json_value_get_object(root_val);
           
            if (txpk_obj == NULL) { 
                
                goto err;
            }

            val = json_object_get_value(txpk_obj, "prea");

            if (val != NULL) {
               
                preamble = (int)json_value_get_number(val);
            }

            json_value_free(root_val);

            pthread_mutex_lock(&s_txpkListLock);
            
            if (preamble == ACTWAVE_PREAMBLE) {
                
                list_add(&item->list, &s_txpkList.list); 
            }
            else {
                list_add_tail(&item->list, &s_txpkList.list);
            }

            pthread_mutex_unlock(&s_txpkListLock);
#else 
            pthread_mutex_lock(&s_txpkListLock);
            list_add_tail(&item->list, &s_txpkList.list);
            pthread_mutex_unlock(&s_txpkListLock);
#endif

        } else {
            free(item);
        }
        
        return;
    }
err:
    if (root_val) {
        json_value_free(root_val);
    }
    
    free(item->str);
    free(item);
}

void CSLoraLPFUpdateRFConf(int index, struct lgw_conf_rxrf_s* rfconf)
{
    UpdateInfo_t* info = malloc(sizeof(UpdateInfo_t));

    if (info) {
        info->type = UPDATE_TYPE_RF_CONF;
        info->rfconf = *rfconf;
        info->index = index;

        CUTaskDelayDo(updateInMain, 0, info);
    }
}

int CSLoraLPFRecv(unsigned char *data, int len)
{
    if (list_empty(&s_txpkList.list)) {
        CUSleepMS(1);
        return -1;
    }

    TxpkListItem_t* item = list_first_entry(&s_txpkList.list, TxpkListItem_t, list);
    
    if (!item) return -1;
    /*
        Bytes | Function
            :------ : | -------------------------------------------------------------------- -
            0 | protocol version = 2
            1 - 2 | random token
            3 | PULL_RESP identifier 0x03
            4 - end | JSON object, starting with{, ending with}, see section 6
    */
    printf("lora TX\r\n");
    data[0] = 2;
    data[1] = 0;
    data[2] = 0;
    data[3] = 3;

    g_tCoreService.downCount++;
    sprintf(data + 4, "{\"txpk\":%s}", item->str);
  
    pthread_mutex_lock(&s_txpkListLock);
    
    if (item) {
      
        list_del(&item->list);
    }

    free(item->str);
    free(item);

    pthread_mutex_unlock(&s_txpkListLock);

    return strlen(data + 4) + 4;
}

uint8_t CSLoraMessageType(const char * msg) {
   
    uint8_t payload[256];

    JSON_Value* root_val = NULL;
    JSON_Object* json_object = NULL;

    uint8_t ret = WAVE_MESSAGE_INVAILD;

    root_val = json_parse_string_with_comments(msg);
    
    if (root_val) {
            
        json_object = json_value_get_object(root_val);
        char *paylod_str = json_object_get_string(json_object, "data");
        
        uint8_t size = b64_to_bin(paylod_str, strlen(paylod_str), payload, sizeof(payload));
        
        if (size > 0) {
            
            if (( WAVE_MESSAGE_UNCONFIRM == payload[0] ) &&  ( ( ( payload[10] >> 5 ) & 0x01 ) != 0x01 ) ) {
                
                ret = WAVE_MESSAGE_UNCONFIRM;
            }
        }
 
    }

    json_value_free(root_val);
  
    return ret;
}

void CSLoraInit(void)
{
    INIT_LIST_HEAD(&s_txpkList.list);
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
