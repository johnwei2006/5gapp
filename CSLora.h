#ifndef CSLORA_H
#define CSLORA_H
#include <stdbool.h>
#include <stdint.h>

#define WAVE_MESSAGE_UNCONFIRM 0x40
#define WAVE_MESSAGE_INVAILD   0x00
#define CS_DOWNLINK_CAPACITY   1000 /* Includes binary header and trailing NUL. */
#define CS_DOWNLINK_LIMIT      200

void CSLoraLPFSend(const char *str);
bool CSLoraLPFAddTxpk(const char *str);
/* Only tracked packets advance this handoff marker, not ordinary traffic. */
bool CSLoraEnqueueTracked(const char *str, uint64_t *receipt);
uint64_t CSLoraLastReceipt(void);
/* Returns wire length excluding NUL. On -1 neither dst nor the queue changes. */
int CSLoraLPFRecv(unsigned char *dst, int capacity);
uint32_t CSLoraDownCount(void);
void CSLoraLPFGetRXTXCount(int *rxnb, int *rxok, int *txok, int *rxbad, int *rxnocrc);
uint8_t CSLoraMessageType(const char *msg);

#endif
