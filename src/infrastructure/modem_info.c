#include "modem_info.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

bool modem_info_read_identity(const char *path, char *value, size_t capacity)
{
    if (!path || !value || !capacity || capacity > INT_MAX) {
        return false;
    }
    value[0] = '\0';
    FILE *file = fopen(path, "r");
    if (!file) {
        return false;
    }
    bool ok = fgets(value, (int)capacity, file) != NULL;
    fclose(file);
    if (!ok) {
        value[0] = '\0';
        return false;
    }
    value[strcspn(value, "\r\n")] = '\0';
    return *value != '\0';
}
