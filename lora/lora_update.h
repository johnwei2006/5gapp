#ifndef __LORA_UPDATE_H
#define __LORA_UPDATE_H
#include "../Common.h"
#include "node.h"


#define LORA_UPDATE_SEND_SECOND       7500       //LORA升级发包间隔秒数

#define LORA_UPDATE_SEND_REPEAT       10      //LORA升级发包重试次数

enum lora_update_event{
  LORA_UPDATE_EVENT_NONE,
  LORA_UPDATE_EVENT_HAPPENED,
};

enum lora_node_type{
  LORA_NODE_TYPE_ACT  = 8,
  LORA_NODE_TYPE_IRRI = 9,
  LORA_NODE_TYPE_DATA = 10
};

enum lora_node_resp_state{
  LORA_NODE_RESP_STATE_SAVE_OK,       //存储成功
  LORA_NODE_RESP_STATE_REPEAT,        //升级包重复
  LORA_NODE_RESP_STATE_LAST_VERSION,  //已经更新为最新版本
  LORA_NODE_RESP_STATE_TYPE_ERROR,    //固件类型与节点类型不符合
  LORA_NODE_RESP_STATE_CHECK_ERROR,   //校验码错误
  LORA_NODE_RESP_STATE_PKG_ERROR,     //校验码错误
  LORA_NODE_RESP_STATE_WRITE_ERROR,   //校验码错误
};

void LORA_UpdateSetNodeVersion(char* version, void* ctx);

enum lora_node_type LORA_UpdateGetNodeType(void);
void LORA_UpdateSetNodeType(enum lora_node_type type);

void LORA_UpdatePutSendEvent(void);
enum lora_update_event LORA_UpdateGetSendEvent(void);

const char *LORA_GetNowNodeVersion(void);
const char *LORA_UpdateGetNowNodeVersion(void);
const char *LORA_UpdateGetNowNodeId(void);
lora_node_t LORA_UpdateGerNowNode(void);
lora_node_t LORA_UpdateSetFirstNode(void);
lora_node_t LORA_UpdateSetNextNode(void);
void LORA_UpdateSetEnd(void);

lora_node_t LORA_UpdateGetNowPkg(void);

uint8_t LORA_UpdateCreatPushPkt(uint8_t *buffer);
int LORA_UpdateResp(uint8_t *buffer,uint8_t length);

#endif
