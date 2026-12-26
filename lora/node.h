#ifndef __NODE_H
#define __NODE_H
#include "../Common.h"

typedef enum{ 
  LORA_NODE_TYPE_ACTWAVE  = 1,
  LORA_NODE_TYPE_IRRIWAVE = 2,
  LORA_NODE_TYPE_DATAWAVE = 3,
}lora_node_type_t;

typedef enum{
  LORA_NODE_UPDATE_STATE_READY,
  LORA_NODE_UPDATE_STATE_ING,
  LORA_NODE_UPDATE_STATE_OK,
  LORA_NODE_UPDATE_STATE_TIMEOUT,
  LORA_NODE_UPDATE_STATE_OFFLINE,
}lora_node_update_state_t;

typedef struct lora_node{
  uint8_t index;
  uint8_t nodeID[4];      //节点ID
  uint16_t nowPkt;        //当前包
  float progress;       //升级进度
  uint8_t state;          //升级状态
  struct lora_node *next;
}*lora_node_t;

lora_node_t Node_GetFirst(void);
lora_node_t Node_GetEnd(void);
lora_node_t Node_Add2List(const char *nodeId);
lora_node_t Node_RemoveByID(uint8_t *id);
lora_node_t Node_RemoveByIndex(uint8_t index);
void Node_ClearList(void);
lora_node_t Node_GetByID(uint8_t *id);
lora_node_t Node_GetByIndex(uint8_t index);
void Node_Print(void);
#endif
