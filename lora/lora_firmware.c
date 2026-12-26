/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-11-02     magnin        the first version
 * 2021-12-15     xuhaichun     modify ota node file 
 * 2021-12-16     xuhaichun     modify ota file read and write
*/
#include "../Common.h"
#include "lora_firmware.h"
#include "lora_update.h"
#include "../Util/crclib/crc16.h"

#define LORA_FIRMWARE_CRC_CHECK_BUFFER_SIZE       2048

static uint32_t firmwareSize; //固件大小
static uint16_t firmwarePkgs;  //固件包数
static uint16_t crcValue;
//设置固件大小
void LORA_FirmwareSetSize(uint32_t size)
{
  firmwareSize = size;
  firmwarePkgs = firmwareSize / LORA_FIRMWARE_PACKET_BYTES + ((firmwareSize % LORA_FIRMWARE_PACKET_BYTES)?1:0);
  DBG_IAP("######################## firmwarePkgs   %d ################\r\n",firmwarePkgs );
}
//获取固件大小
uint32_t LORA_FirmwareGetSize(void)
{
  return firmwareSize;
}
//固件包数
uint16_t LORA_FirmwareGetPkgNumber(void)
{
  return firmwarePkgs;
}
//LORA固件擦除
void LORA_FirmwareErase(void)
{
    DBG_IAP("Earse Node App\r\n");
    system("rm -rf /tmp/*");
}
//读取对应lora固件包
uint16_t LORA_FirmwareReadPkg(uint16_t pkg,uint8_t *buffer)
{
    uint16_t size;

    if(firmwarePkgs < pkg) return 0;
    else if(firmwarePkgs == pkg) size = firmwareSize % LORA_FIRMWARE_PACKET_BYTES;
    else size = LORA_FIRMWARE_PACKET_BYTES;
   
    FILE* stream = NULL;
    
    uint8_t node_type  = LORA_UpdateGetNodeType();

    switch (node_type) {
        
    case LORA_NODE_TYPE_ACT:
        stream = fopen(OTA_TMP_ACT_FILE, "r");
        break;
    case LORA_NODE_TYPE_IRRI:
        stream = fopen(OTA_TMP_IRRI_FILE, "r");
        break;
    case LORA_NODE_TYPE_DATA: 
        stream = fopen(OTA_TMP_DATA_FILE, "r");
        break;
    }
  
    if (stream) {
        

        int ret = fseek(stream, --pkg * LORA_FIRMWARE_PACKET_BYTES, SEEK_SET);
        
        if (ret == 0) {
           
            fread(buffer, 1, size, stream);
            
        }
		
        fclose(stream);
    }

    return size;
}
//固件校验CRC
void LORA_FirmwareCheckCRC(void)
{
  FILE* stream = NULL;
  uint8_t buffer[LORA_FIRMWARE_CRC_CHECK_BUFFER_SIZE];
  uint32_t count = 0;
  crcValue = 0xFFFF;

  uint8_t node_type = LORA_UpdateGetNodeType();
  
  switch (node_type) {

  case LORA_NODE_TYPE_ACT:
      stream = fopen(OTA_TMP_ACT_FILE, "r");
      break;
  case LORA_NODE_TYPE_IRRI:
      stream = fopen(OTA_TMP_IRRI_FILE, "r");
      break;
  case LORA_NODE_TYPE_DATA:
      stream = fopen(OTA_TMP_DATA_FILE, "r");
      break;
  }
  
  if (stream) {
   
      while (count < firmwareSize) {

          uint16_t size = (firmwareSize - count >= LORA_FIRMWARE_CRC_CHECK_BUFFER_SIZE) ? LORA_FIRMWARE_CRC_CHECK_BUFFER_SIZE : firmwareSize - count;
      
          int ret = fseek(stream, count, SEEK_SET);

          if (ret == 0) {

              fread(buffer, 1, size, stream);

          }
          crcValue = crc16_cyc_cal(crcValue, buffer, size);
          count += size;
      }

      fclose(stream);
  }
}
uint16_t LORA_FirmwareGetCRC(void)
{
  return crcValue;
}
