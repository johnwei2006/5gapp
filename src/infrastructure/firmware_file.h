#ifndef FIRMWARE_FILE_H
#define FIRMWARE_FILE_H
#include <stddef.h>

const char *firmware_file_path(unsigned type);
/* Publish only a complete, verified download. Keep a previous file on failure. */
int firmware_file_store(const char *path, const void *bytes, size_t size, const char *expected);
#endif
