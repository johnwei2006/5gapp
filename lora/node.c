/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-11-4     magnin      		the first version
*/
#include "node.h"
#include <stdio.h>

static struct lora_node headNode;

//获取首个节点
lora_node_t Node_GetFirst(void)
{
  return headNode.next;
}
//获取结束节点
lora_node_t Node_GetEnd(void)
{
  lora_node_t node = &headNode;
  while(node->next != NULL)
  {
    node = node->next;
  }
  return node;
}
//添加节点到列表
lora_node_t Node_Add2List(const char *nodeId)
{
  uint8_t id[4];
  lora_node_t end;
  lora_node_t node = (lora_node_t)malloc(sizeof(struct lora_node));
 
  if(node == NULL || nodeId == NULL)
  {
    DBG_NODE("add error");
    return NULL;
  }

  end = Node_GetEnd();
  end->next = node;
  node->index = end->index + 1;
  node->nowPkt = 1;
  node->progress = 0;
  node->state = LORA_NODE_UPDATE_STATE_READY;
  node->next = NULL;
  sscanf(nodeId,"%x",(uint32_t *)id);
  for(uint8_t i = 0;i < 4;i ++)
  {
    node->nodeID[i] = id[3 - i];
  }
  DBG_NODE("Add:%u",node->index);
  return node;
}
//按照ID删除节点
lora_node_t Node_RemoveByID(uint8_t *id)
{
  lora_node_t resNode = NULL;
  lora_node_t node = &headNode;
  while(node->next != NULL)
  {
    uint32_t *p = (uint32_t *)node->next->nodeID;
    if(*p == *(uint32_t *)id)
    {
      resNode = node->next;
      node->next = node->next->next;
      DBG_NODE("remove:%u",resNode->index);
      free(resNode); //释放节点
      resNode = node->next;
      break;
    }
    node = node->next;
  }
  return resNode;
}
//按照索引删除节点
lora_node_t Node_RemoveByIndex(uint8_t index)
{
  lora_node_t resNode = NULL;
  lora_node_t node = &headNode;
  while(node->next != NULL)
  {
    if(node->next->index == index)
    {
      resNode = node->next;
      node->next = node->next->next;
      DBG_NODE("remove:%u",resNode->index);
      free(resNode); //释放节点
      resNode = node->next;
      break;
    }
    node = node->next;
  }
  return resNode;
}
//清除链表
void Node_ClearList(void)
{
  lora_node_t node = &headNode;
 
  while(node->next != NULL)
  {
    lora_node_t pNode = node->next;

    node->next = pNode->next;
    DBG_NODE("Clear free:%u",pNode->index);
    free(pNode);
  }
}
//按照ID获取节点
lora_node_t Node_GetByID(uint8_t *id)
{
  lora_node_t node = headNode.next;
  while(node != NULL)
  {
    uint32_t *p = (uint32_t *)node->nodeID;
    printf(" ID:  %x", *p);
    if(*p == *(uint32_t *)id)
    {
      return node;
    }
    node = node->next;
  }
  return NULL;
}
//按照索引获取节点
lora_node_t Node_GetByIndex(uint8_t index)
{
  lora_node_t node = headNode.next;
  while(node != NULL)
  {
    if(node->next->index == index)
    {
      return node;
    }
    node = node->next;
  }
  return NULL;
}

//打印lora节点
void Node_Print(void)
{
  lora_node_t node = headNode.next;
  DBG_NODE("print start-------------->\r\n");
  while(node != NULL)
  {
    DBG_NODE("index:%u\r\n",node->index);
    DBG_NODE("node id:%02X%02X%02X%02X\r\n",node->nodeID[0],node->nodeID[1],node->nodeID[2],node->nodeID[3]);
    DBG_NODE("now packet:%u\r\n",node->nowPkt);
    DBG_NODE("now progress:%u\r\n",(uint32_t)node->progress);
    DBG_NODE("now state:%u\r\n",node->state);
    node = node->next;
  }
}
