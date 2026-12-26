#ifndef __LORA_FIRMWARE_H
#define __LORA_FIRMWARE_H

#include "../Common.h"
#include "../netService/NetCtxUserOption.h"

#define LORA_FIRMWARE_PACKET_BYTES        128 //固件单包字节数

#define NODE_TYPE_DATAWAVE       8
#define NODE_TYPE_ACTWAVE        9
#define NODE_TYPE_IRRIWAVE       10

void LORA_FirmwareSetSize(uint32_t size);
uint32_t LORA_FirmwareGetSize(void);
uint16_t LORA_FirmwareGetPkgNumber(void);
void LORA_FirmwareErase(void);
uint16_t LORA_FirmwareReadPkg(uint16_t pkg,uint8_t *buffer);
void LORA_FirmwareCheckCRC(void);
uint16_t LORA_FirmwareGetCRC(void);
#endif

