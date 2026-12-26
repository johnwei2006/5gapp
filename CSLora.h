#ifndef CSLORA_H
#define CSLORA_H
#include "CoreService.h"
#include "Util/json.h"
#include "loragw_hal.h"
#include "loragw_gps.h"
#include "loragw_aux.h"
#include "loragw_reg.h"

#define  WAVE_MESSAGE_UNCONFIRM   0x40
#define  WAVE_MESSAGE_INVAILD     0x00

void CSLoraLPFSend(const char* str);
void CSLoraLPFAddTxpk(const char* str);
int CSLoraLPFRecv(unsigned char* data, int len);
void CSLoraLPFGetRXTXCount(int* rxnb, int* rxok, int* txok, int* rxbad, int* rxnocrc);
void CSLoraLPFUpdateRFConf(int index, struct lgw_conf_rxrf_s* rfconf);
uint8_t CSLoraMessageType(const char* msg);
void CSLoraInit(void);

#endif // !CSLORA_H
