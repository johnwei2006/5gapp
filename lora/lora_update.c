/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author        Notes
 * 2021-11-02    magnin        the first version
 * 2021-12-20    xuhaichun     modify node id Used for system compability 
*/
#include "../Common.h"
#include "../Config.h"
#include "../Util/crclib/crc8.h"
#include "lora_update.h"
#include "lora_firmware.h"
#include "../netService/NetOTAService.h"

enum f_cmd{
    
    F_CMD_UPDATE_PUSH = 0x0F,   //升级推送帧
    F_CMD_UPDATE_RESP = 0x8F,   //升级回复帧
};

static uint8_t nodeType;                //节点类型
static uint8_t nodeVersion[6];          //节点新固件版本号
static uint8_t nodeNodeVersion[6];      //节点当前固件版本号
static lora_node_t nowNode = NULL;   //当前节点
static uint8_t updateSendEvent;         //节点发送事件

static pthread_mutex_t s_nodeMutexLock = PTHREAD_MUTEX_INITIALIZER;

//获取升级节点类型
enum lora_node_type LORA_UpdateGetNodeType(void)
{
  return (enum lora_node_type)nodeType;
}
//推送升级发送事件
void LORA_UpdatePutSendEvent(void)
{
  updateSendEvent = LORA_UPDATE_EVENT_HAPPENED;
}
//获取升级发送事件
enum lora_update_event LORA_UpdateGetSendEvent(void)
{
  if(updateSendEvent == LORA_UPDATE_EVENT_HAPPENED)
  {
    updateSendEvent = LORA_UPDATE_EVENT_NONE;
    return LORA_UPDATE_EVENT_HAPPENED;
  }
  return LORA_UPDATE_EVENT_NONE;
}
//获取当前升级节点ID
const char *LORA_UpdateGetNowNodeId(void)
{
  static char idStr[20];
  uint8_t id[4];
  if(nowNode == NULL) return NULL;
  for(uint8_t i = 0;i < 4;i ++)
  {
    id[i] = nowNode->nodeID[3 - i];
  }
  sprintf(idStr,"%08X\0",*(uint32_t *)id);
  return idStr;
}
//获取当前软件版本号
const char *LORA_GetNowNodeVersion(void)
{
  static char version[20];
  
  uint16_t *year = (uint16_t *)nodeNodeVersion;
  uint8_t *month = (uint8_t *)&nodeNodeVersion[2];
  uint8_t *day = (uint8_t *)&nodeNodeVersion[3];
  uint8_t *hour = (uint8_t *)&nodeNodeVersion[4];
  uint8_t *minute = (uint8_t *)&nodeNodeVersion[5];
  
  sprintf(version,"%4u%02u%02u%02u%02u\0",*year,*month,*day,*hour,*minute);
  return version;
}
//获取升级软件版本号
const char *LORA_UpdateGetNowNodeVersion(void)
{
  static char version[20];

  uint16_t *year = (uint16_t *)nodeVersion;
  uint8_t *month = (uint8_t *)&nodeVersion[2];
  uint8_t *day = (uint8_t *)&nodeVersion[3];
  uint8_t *hour = (uint8_t *)&nodeVersion[4];
  uint8_t *minute = (uint8_t *)&nodeVersion[5];
  
  sprintf(version,"%04X%02X%02X%02X%02X\0",*year,*month,*day,*hour,*minute);

  return version;
} 
//获取当前更新节点
lora_node_t LORA_UpdateGerNowNode(void)
{
  return nowNode;
}
//设置节点类型
void LORA_UpdateSetNodeType(enum lora_node_type type)
{
    nodeType = type;
}
//设置节点版本号
void LORA_UpdateSetNodeVersion(char *version, void *ctx)
{
  uint16_t *year = (uint16_t *)nodeVersion;
  uint8_t *month = (uint8_t *)&nodeVersion[2];
  uint8_t *day = (uint8_t *)&nodeVersion[3];
  uint8_t *hour = (uint8_t *)&nodeVersion[4];
  uint8_t *minute = (uint8_t *)&nodeVersion[5];
  if(strlen(version) != 12)
  {
    DBG_NODE("version length error:%u",strlen(version));
    return ;
  }
  *year = version[0] - '0';
  *year *= 10;
  *year += version[1] - '0';
  *year *= 10;
  *year += version[2] - '0';
  *year *= 10;
  *year += version[3] - '0';
  
  *month = version[4] - '0';
  *month *= 10;
  *month += version[5] - '0';
  
  *day = version[6] - '0';
  *day *= 10;
  *day += version[7] - '0';
  
  *hour = version[8] - '0';
  *hour *= 10;
  *hour += version[9] - '0';
  
  *minute = version[10] - '0';
  *minute *= 10;
  *minute += version[11] - '0';
 
  DBG_NODE("version %04u%02u%02u%02u%02u",*year,*month,*day,*hour,*minute);
}
//获取当前升级节点
lora_node_t LORA_UpdateGetNowPkg(void)
{
  return nowNode;
}
//设置当前升级的节点
lora_node_t LORA_UpdateSetFirstNode(void)
{
  DBG_NODE("update set first node");
 
  pthread_mutex_lock(&s_nodeMutexLock);
  
  nowNode = Node_GetFirst();
  
  if(nowNode != NULL)
  {
    nowNode->progress = 0;
    nowNode->nowPkt = 1;
    nowNode->state = LORA_NODE_UPDATE_STATE_READY;
  
    NetOTANodeTimerReload();
    
    updateSendEvent = LORA_UPDATE_EVENT_HAPPENED; //立即释放一次
  } 

  pthread_mutex_unlock(&s_nodeMutexLock);
  return nowNode;
}
//设置下一个节点
lora_node_t LORA_UpdateSetNextNode(void)
{
   DBG_NODE("update set next node");

  if(nowNode != NULL) nowNode = nowNode->next;
  if(nowNode != NULL)
  {
    pthread_mutex_lock(&s_nodeMutexLock);

    nowNode->progress = 0;
    nowNode->nowPkt = 1;
    nowNode->state = LORA_NODE_UPDATE_STATE_READY;
    pthread_mutex_unlock(&s_nodeMutexLock);
  }

  return nowNode;
}
//强制完成升级
void LORA_UpdateSetEnd(void)
{
  pthread_mutex_lock(&s_nodeMutexLock);
  nowNode = NULL;
  pthread_mutex_unlock(&s_nodeMutexLock);
}
//创建lora升级下行包
uint8_t LORA_UpdateCreatPushPkt(uint8_t *buffer)
{
  uint16_t cnt = 0;

  uint16_t tatol = LORA_FirmwareGetPkgNumber();
  uint32_t bytes;
  uint8_t *pMlen,*pFlen;
  if(nowNode == NULL)
  {
    return 0;
  }

  //MHDR
  buffer[cnt++] = 0xb0; 

  //MLEN
  pMlen = &buffer[cnt++]; 

  memcpy(&buffer[cnt], nowNode->nodeID, 4);
  //NODE ID
 // *(uint32_t *)&buffer[cnt] = *(uint32_t *)(nowNode->nodeID);
  cnt += 4;
  //GWID
#ifndef __WIN__ 
  uint32_t gwID = htonl(ConfigGetInfoGwId());
#else 
  uint32_t gwID = ConfigGetInfoGwId();
#endif

  memcpy(&buffer[cnt],(uint8_t *)&gwID,4);
  cnt += 4;
  //FCTL
  buffer[cnt++] = 0x00; 
  //FCNT
  buffer[cnt++] = 0x00;
  buffer[cnt++] = 0x00; 

//  //FOPTS
//  buffer[cnt++] = 0x00; 
  //FCMD
  buffer[cnt++] = F_CMD_UPDATE_PUSH; 
  //FLEN
  pFlen = &buffer[cnt++];
  //PAYLOAD
  switch (nodeType) {

  case LORA_NODE_TYPE_ACT:
      DBG_NODE("NODE_INFO: node type(act)\r\n");
      buffer[cnt++] = 1; //TYPE = ACT
      break;

  case LORA_NODE_TYPE_IRRI:
      DBG_NODE("NODE_INFO: node type(irri)\r\n");
      buffer[cnt++] = 2; // TYPE = IRRI
      break;

  case LORA_NODE_TYPE_DATA:
      DBG_NODE("NODE_INFO: node type(data)\r\n");
      buffer[cnt++] = 3; //TYPE = DATA
      break;
  }
  
  //VERSION
  memcpy(&buffer[cnt],nodeVersion,6);
  cnt += 6;
  //TOTAL
//  buffer[cnt++] = tatol >> 8;
//  buffer[cnt++] = tatol & 0xFF;
  bytes = LORA_FirmwareGetSize();
  buffer[cnt++] = (bytes >> 16)& 0xFF;
  buffer[cnt++] = (bytes >> 8) & 0xFF;
  buffer[cnt++] = bytes & 0xFF;
  //NOW
  buffer[cnt++] = nowNode->nowPkt >> 8;
  buffer[cnt++] = nowNode->nowPkt & 0xFF;
  //DATA
  if(nowNode->nowPkt != 0)
  {
    bytes = LORA_FirmwareReadPkg(nowNode->nowPkt,&buffer[cnt]);
    cnt += 128;               //固定128字节
    //*pFlen = 11 + bytes + 1;
    *pFlen = 11 + 128 + 1;
  }
  else
  {
    uint16_t crc16 = LORA_FirmwareGetCRC();
    //返回固件CRC校验
    buffer[cnt++] = crc16 >> 8;
    buffer[cnt++] = crc16 & 0xFF;
    *pFlen = 11 + 2 + 1;
  }
  *pMlen = *pFlen + 13;
  //CS
  buffer[cnt] =  crc8_cyc_cal(0,buffer, cnt);
  cnt ++;
 
  return cnt;
}
//解析升级回复包
int LORA_UpdateResp(uint8_t *buffer,uint8_t length)
{
  uint8_t *payload;
  uint8_t crc;
  
  int state;
  if(buffer[0] != 0x50) //MHDR
  {

  // DBG_NODE("WARNNING:cmd head error %x\r\n", buffer[0]);
    return -1;
  }
  if(length < 20) //回复包长度不能少于20
  {
     DBG_NODE("WARNNING:length error %u\r\n",length);
    return -1;
  }
  //CS
  crc = crc8_cyc_cal(0,buffer, length - 1);
  if(crc != buffer[length -1])
  {
    DBG_NODE("WARNNING: crc check error %02X,%02X\r\n",buffer[length -1],crc);
    return -1;
  }
  if(buffer[1] != length - 3)//MLEN
  {
    DBG_NODE("WARNNING: Mlen error %u\r\n",buffer[1]);
    return -1;
  }

  if (!nowNode) {
    
      return -1;
  }
    
   int rc = memcmp(&buffer[2], nowNode->nodeID, 4);

    if (rc != 0) {

        DBG_NODE("WARNNING: other node id %08X\r\n", *(uint32_t*)&buffer[2]);
    }
#if 0
  if(*(uint32_t *)&buffer[2] != *(uint32_t *)(nowNode->nodeID))//NODEID
  {
    DBG_NODE("WARNNING: other node id %08X\r\n",*(uint32_t *)&buffer[2]);
    return -1;
  }

#endif
  if(buffer[18] != F_CMD_UPDATE_RESP)//FCMD
  {
    DBG_NODE("WARNNING:Fcmd error %02X\r\n",buffer[14]);
    return -1;
  }
  if(buffer[19] != length - 21 && buffer[19] != 9)     //FLen = Payload length
  {
    DBG_NODE(" WARNNING: FLen error %02X\r\n",buffer[20]);
    return -1;
  }
  payload = &buffer[20];
  memcpy(nodeNodeVersion,payload,6);  

  state = payload[6];
  if(state != LORA_NODE_RESP_STATE_SAVE_OK)
  {
    DBG_NODE("resp error,state %u\r\n",state);
    return state;
  }

  pthread_mutex_lock(&s_nodeMutexLock);
 
  if (nowNode) {
    
      nowNode->progress = (float)nowNode->nowPkt * 100 / LORA_FirmwareGetPkgNumber();

      nowNode->nowPkt = (uint16_t)payload[7] << 8 | payload[8];

      DBG_NODE("resp next pkg:%04X\r\n", nowNode->nowPkt);
  }

  pthread_mutex_unlock(&s_nodeMutexLock);

  return state;
}


