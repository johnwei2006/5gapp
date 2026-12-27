#ifndef MODEM_INFO_H
#define MODEM_INFO_H

#include <stddef.h>
#include <stdbool.h>

#define MODEM_IDENTITY_IMEI_PATH  "./f03xx/imei"
#define MODEM_IDENTITY_ICCID_PATH "./f03xx/iccid"

bool modem_info_read_identity(const char *path, char *value, size_t capacity);

#endif
