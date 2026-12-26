/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: CUList.H
 * License-Identifier: 
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-25     XuHaiChun      the first version
 */
#ifndef CU_LIST_H
#define CU_LIST_H

#define CULIST_ENTRY(type) \
type *next;type *prev

#define CUListInit(list) \
(list)->next = (list); \
(list)->prev = (list);

#define CUListFirst(list) ((list)->next == (list) ? NULL : (list)->next)
#define CUListLast(list) ((list)->prev == (list) ? NULL : (list)->prev)

#define CUListAdd(list, node) \
node->next = (list);\
(list)->prev->next = node;\
node->prev = (list)->prev;\
(list)->prev = node; \

#define CUListDel(node) \
(node)->prev->next = (node)->next;\
(node)->next->prev = (node)->prev;

#define _CU_LIST_TMP_NODE(node, line) node##line

#define CU_LIST_TMP_NODE(node, line) _CU_LIST_TMP_NODE(node, line)

#if 1
#define CUListForeach(list, node) \
void *CU_LIST_TMP_NODE(node, __LINE__); \
for(node = (list)->next, CU_LIST_TMP_NODE(node, __LINE__) = node->next; node != (list); node = CU_LIST_TMP_NODE(node, __LINE__), CU_LIST_TMP_NODE(node, __LINE__) = node->next)
#else
#define CUListForeach(list, node) \
for(node = (list)->next; node != (list); node = node->next)
#endif

#endif // CU_LIST_H
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
