#ifndef OTA_FILE_H
#define OTA_FILE_H
#include <stddef.h>

const char *OtaPath(unsigned type);
/* Publish only a complete, verified download. Keep a previous file on failure. */
int OtaStore(const char *path, const void *bytes, size_t size, const char *expected);
#endif
