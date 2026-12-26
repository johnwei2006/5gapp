#ifndef LORA_FIRMWARE_H
#define LORA_FIRMWARE_H
#include <stdbool.h>
#include <stdint.h>
#define LORA_FIRMWARE_PACKET_BYTES 128

bool LORA_FirmwareOpen(const char *path);
void LORA_FirmwareClose(void);
uint32_t LORA_FirmwareGetSize(void);
uint16_t LORA_FirmwareGetPkgNumber(void);
uint16_t LORA_FirmwareReadPkg(uint16_t pkg, uint8_t *buffer);
uint16_t LORA_FirmwareGetCRC(void);
#endif
