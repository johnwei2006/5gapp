/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe:
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-1-19     XuHaiChun      the first version
 * 2021-5-25     XuZhenXing     Update ConfigInit function
 * 2023-12-13    XuHaiChun      Update Clientid config function
 * 2023-12-23    XuHaiChun      Add gateway heartbeat config
 * 2024-11-14    XuhaiChun      Add some log use for hb and keepalive 
 */
#include "Config.h"
#include "parson.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Index is the frequency group sent to the platform. Keep the wire order. */
static const struct {
    uint32_t radio0, radio1, control;
} groups[] = {
    {470600000, 471400000, 476700000},
    {472200000, 473000000, 476700000},
    {473800000, 474600000, 478700000},
    {475400000, 476200000, 477100000},
    {486200000, 487000000, 483900000},
    {487800000, 488600000, 489500000},
    {479000000, 479800000, 478500000},
    {480800000, 481600000, 480300000},
    {482600000, 483400000, 482100000},
    {484400000, 485200000, 485700000},
};

static ConfigInfo_t current;
/* Owns all borrowed strings in current. No getter performs I/O. */
static JSON_Value *document;

static int interval(const JSON_Object *gw, const char *key, uint16_t *out)
{
    const JSON_Value *value = json_object_get_value(gw, key);
    if (!value) {
        return 0; /* CSStart applies the protocol minimum. */
    }
    double n = json_value_get_number(value);
    if (json_value_get_type(value) != JSONNumber || !isfinite(n) ||
        n < 0 || n > UINT16_MAX || n != floor(n)) {
        return -1;
    }
    *out = (uint16_t)n;
    return 0;
}

static int gps_config(const JSON_Object *gw, ConfigInfo_t *cfg)
{
    const JSON_Value *enable = json_object_get_value(gw, "enableGPS");
    if (json_value_get_type(enable) == JSONBoolean) {
        cfg->enableGPS = json_value_get_boolean(enable);
    } else if (enable) {
        double n = json_value_get_number(enable);
        if (json_value_get_type(enable) != JSONNumber || (n != 0 && n != 1)) {
            return -1;
        }
        cfg->enableGPS = (char)n;
    }

    if (!json_object_get_value(gw, "fakeGPS")) {
        return 0;
    }
    const JSON_Array *gps = json_object_get_array(gw, "fakeGPS");
    if (json_array_get_count(gps) != 3) {
        return -1;
    }
    for (size_t i = 0; i < 3; ++i) {
        if (json_value_get_type(json_array_get_value(gps, i)) != JSONNumber ||
            !isfinite(json_array_get_number(gps, i))) {
            return -1;
        }
    }
    cfg->fakeGPS.lat = json_array_get_number(gps, 0);
    cfg->fakeGPS.lon = json_array_get_number(gps, 1);
    cfg->fakeGPS.alt = json_array_get_number(gps, 2);
    return fabs(cfg->fakeGPS.lat) <= 90 && fabs(cfg->fakeGPS.lon) <= 180 ? 0 : -1;
}

static const char *parse_config(JSON_Object *root, ConfigInfo_t *cfg)
{
    const JSON_Object *gw = json_object_get_object(root, "gwConf");
    if (!gw) {
        return "gwConf";
    }
    cfg->modelid = json_object_get_string(gw, "modelid");
    cfg->deviceid = json_object_get_string(gw, "deviceid");
    cfg->projectid = json_object_get_string(gw, "projectid");
    cfg->gatewayid_str = json_object_get_string(gw, "gatewayid");
    cfg->serverAddress = json_object_get_string(gw, "serverAddress");

    if (!cfg->projectid || !*cfg->projectid || strpbrk(cfg->projectid, "/+# \r\n\t")) {
        return "gwConf.projectid";
    }
    if (!cfg->serverAddress || !*cfg->serverAddress || strpbrk(cfg->serverAddress, " \r\n\t")) {
        return "gwConf.serverAddress";
    }
    const char *id = cfg->gatewayid_str;
    if (id && id[0] == '0' && (id[1] == 'x' || id[1] == 'X')) {
        id += 2;
    }
    if (!id || !*id || strlen(id) > 16 || id[strspn(id, "0123456789abcdefABCDEF")]) {
        return "gwConf.gatewayid";
    }
    /* MQTT uses the full text; the radio header carries only the low 32 bits. */
    cfg->gatewayid = (uint32_t)strtoull(id, NULL, 16);
    if (strlen(cfg->gatewayid_str) + strlen(cfg->projectid) + 3 >= sizeof(cfg->clientid)) {
        return "clientid (gatewayid + projectid too long)";
    }
    if (interval(gw, "keepaliveInterval", &cfg->keepaliveInterval)) {
        return "gwConf.keepaliveInterval";
    }
    if (interval(gw, "heartbeatInterval", &cfg->heartbeatInterval)) {
        return "gwConf.heartbeatInterval";
    }
    if (gps_config(gw, cfg)) {
        return "gwConf.enableGPS or fakeGPS";
    }

    const JSON_Object *radio = json_object_get_object(root, "SX130x_conf");
    if (!radio) {
        return "SX130x_conf";
    }
    double f0 = json_object_dotget_number(radio, "radio_0.freq");
    double f1 = json_object_dotget_number(radio, "radio_1.freq");
    for (size_t i = 0; i < sizeof(groups) / sizeof(groups[0]); ++i) {
        if (f0 == groups[i].radio0 && f1 == groups[i].radio1) {
            cfg->freqgroup = i;
            return NULL;
        }
    }
    return "SX130x_conf radio_0.freq / radio_1.freq (unsupported pair)";
}

static int read_version(const char *path, ConfigInfo_t *cfg)
{
    FILE *fp = fopen(path, "r");
    if (!fp) {
        return errno == ENOENT ? 0 : -1;
    }
    int c;
    do {
        c = fgetc(fp);
    } while (isspace(c));
    size_t n = 0;
    while (c != EOF && !isspace(c) && n < sizeof(cfg->version) - 1) {
        if (!isprint(c) || c == '"' || c == '\\') {
            break;
        }
        cfg->version[n++] = (char)c;
        c = fgetc(fp);
    }
    int valid = n > 0 && (c == EOF || isspace(c)) && !ferror(fp);
    return fclose(fp) == 0 && valid ? 0 : -1;
}

int ConfigLoad(const char *path, const char *version_path)
{
    JSON_Value *next = json_parse_file_with_comments(path);
    ConfigInfo_t cfg = {0};
    const char *error = next ? parse_config(json_value_get_object(next), &cfg) : "JSON file";
    if (error) {
        fprintf(stderr, "%s: missing or invalid %s\n", path, error);
        json_value_free(next);
        return -1;
    }
    if (read_version(version_path, &cfg)) {
        fprintf(stderr, "%s: unreadable or invalid version\n", version_path);
        json_value_free(next);
        return -1;
    }

    srand((unsigned)time(NULL));
    snprintf(cfg.clientid, sizeof(cfg.clientid), "%s%s%02u",
             cfg.gatewayid_str, cfg.projectid, (unsigned)(rand() & 255));
    json_value_free(document);
    document = next;
    current = cfg;
    return 0;
}

const ConfigInfo_t *ConfigGetInfo(void) { return &current; }
uint32_t ConfigGetInfoGwId(void) { return current.gatewayid; }
uint32_t ConfigGetInfoFreqGroup(void) { return current.freqgroup; }
uint32_t GetInfoCtrChannelFreq(void) { return groups[current.freqgroup].control; }
