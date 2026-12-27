#include "src/infrastructure/firmware_file.h"
#include "Util/MD5.h"
#include "src/infrastructure/network_options.h"
#include "src/interface/firmware_request.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *firmware_file_path(unsigned type)
{
    switch (type) {
    case FIRMWARE_TYPE_GATEWAY_APP: return OTA_TMP_FILE;
    case FIRMWARE_TYPE_NODE_ACT: return OTA_TMP_ACT_FILE;
    case FIRMWARE_TYPE_NODE_IRRIGATION: return OTA_TMP_IRRI_FILE;
    case FIRMWARE_TYPE_NODE_DATA: return OTA_TMP_DATA_FILE;
    default: return NULL;
    }
}

int firmware_file_store(const char *path, const void *bytes, size_t size, const char *expected)
{
    if (!path || !bytes || !size || !expected || strlen(expected) != 32) {
        return -1;
    }
    char tmp[256], digest[33];
    int n = snprintf(tmp, sizeof(tmp), "%s.XXXXXX", path);
    if (n < 0 || (size_t)n >= sizeof(tmp)) {
        return -1;
    }
    int fd = mkstemp(tmp);
    if (fd < 0) {
        return -1;
    }
    FILE *fp = fdopen(fd, "wb");
    if (fp) {
        bool ok = fwrite(bytes, 1, size, fp) == size && fflush(fp) == 0 && fsync(fd) == 0;
        if (fclose(fp) == 0 && ok && caculateFileMD5(tmp, digest) == 0 &&
            strcmp(expected, digest) == 0 && rename(tmp, path) == 0) {
            return 0;
        }
    } else {
        close(fd);
    }
    if (unlink(tmp) != 0) {
        perror("Cannot remove OTA staging file");
    }
    return -1;
}
