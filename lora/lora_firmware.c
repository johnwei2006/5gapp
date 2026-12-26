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
#include "../Util/crclib/crc16.h"

#include <sys/stat.h>

/* Pin the same file for CRC and packet reads. A later rename must not splice
 * bytes from another release into an ongoing node transfer. */
static FILE *image;
static uint32_t bytes;
static uint16_t crc;

void LORA_FirmwareClose(void)
{
    if (image) {
        fclose(image);
        image = NULL;
    }
    bytes = 0;
    crc = 0;
}

bool LORA_FirmwareOpen(const char *path)
{
    LORA_FirmwareClose();
    image = path ? fopen(path, "rb") : NULL;
    struct stat st;
    if (!image || fstat(fileno(image), &st) || !S_ISREG(st.st_mode) ||
        st.st_size <= 0 || st.st_size > UINT16_MAX * LORA_FIRMWARE_PACKET_BYTES) {
        LORA_FirmwareClose();
        return false;
    }

    bytes = (uint32_t)st.st_size;
    crc = 0xffff;
    uint8_t buffer[2048];
    for (uint32_t left = bytes; left > 0;) {
        size_t size = left < sizeof(buffer) ? left : sizeof(buffer);
        if (fread(buffer, 1, size, image) != size) {
            LORA_FirmwareClose();
            return false;
        }
        crc = crc16_cyc_cal(crc, buffer, size);
        left -= size;
    }
    return true;
}

uint32_t LORA_FirmwareGetSize(void) { return bytes; }
uint16_t LORA_FirmwareGetCRC(void) { return crc; }

uint16_t LORA_FirmwareGetPkgNumber(void)
{
    return (bytes + LORA_FIRMWARE_PACKET_BYTES - 1) / LORA_FIRMWARE_PACKET_BYTES;
}

uint16_t LORA_FirmwareReadPkg(uint16_t pkg, uint8_t *buffer)
{
    if (!buffer || !image || !pkg || pkg > LORA_FirmwareGetPkgNumber()) {
        return 0;
    }
    uint32_t offset = (pkg - 1u) * LORA_FIRMWARE_PACKET_BYTES;
    size_t size = bytes - offset;
    if (size > LORA_FIRMWARE_PACKET_BYTES) {
        size = LORA_FIRMWARE_PACKET_BYTES;
    }
    if (fseek(image, offset, SEEK_SET) || fread(buffer, 1, size, image) != size) {
        return 0;
    }
    memset(buffer + size, 0, LORA_FIRMWARE_PACKET_BYTES - size);
    return (uint16_t)size;
}
