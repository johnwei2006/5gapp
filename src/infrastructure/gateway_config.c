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
#include "src/infrastructure/gateway_config.h"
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

static gateway_config_t current;
/* Owns all borrowed strings in current. No getter performs I/O. */
static JSON_Value *document;

static int interval(const JSON_Object *gateway, const char *key, uint16_t *out)
{
    const JSON_Value *value = json_object_get_value(gateway, key);
    if (!value) {
        return 0; /* The platform session applies the protocol minimum. */
    }
    double n = json_value_get_number(value);
    if (json_value_get_type(value) != JSONNumber || !isfinite(n) ||
        n < 0 || n > UINT16_MAX || n != floor(n)) {
        return -1;
    }
    *out = (uint16_t)n;
    return 0;
}

static int gps_config(const JSON_Object *gateway, gateway_config_t *config)
{
    const JSON_Value *enable = json_object_get_value(gateway, "enableGPS");
    if (json_value_get_type(enable) == JSONBoolean) {
        config->gps_enabled = json_value_get_boolean(enable);
    } else if (enable) {
        double n = json_value_get_number(enable);
        if (json_value_get_type(enable) != JSONNumber || (n != 0 && n != 1)) {
            return -1;
        }
        config->gps_enabled = (char)n;
    }

    if (!json_object_get_value(gateway, "fakeGPS")) {
        return 0;
    }
    const JSON_Array *gps = json_object_get_array(gateway, "fakeGPS");
    if (json_array_get_count(gps) != 3) {
        return -1;
    }
    for (size_t i = 0; i < 3; ++i) {
        if (json_value_get_type(json_array_get_value(gps, i)) != JSONNumber ||
            !isfinite(json_array_get_number(gps, i))) {
            return -1;
        }
    }
    config->simulated_gps.latitude = json_array_get_number(gps, 0);
    config->simulated_gps.longitude = json_array_get_number(gps, 1);
    config->simulated_gps.altitude = json_array_get_number(gps, 2);
    return fabs(config->simulated_gps.latitude) <= 90 && fabs(config->simulated_gps.longitude) <= 180 ? 0 : -1;
}

static const char *parse_config(JSON_Object *root, gateway_config_t *config)
{
    const JSON_Object *gateway = json_object_get_object(root, "gwConf");
    if (!gateway) {
        return "gwConf";
    }
    config->model_id = json_object_get_string(gateway, "modelid");
    config->device_id = json_object_get_string(gateway, "deviceid");
    config->project_id = json_object_get_string(gateway, "projectid");
    config->gateway_id_text = json_object_get_string(gateway, "gatewayid");
    config->server_address = json_object_get_string(gateway, "serverAddress");

    if (!config->project_id || !*config->project_id || strpbrk(config->project_id, "/+# \r\n\t")) {
        return "gwConf.projectid";
    }
    if (!config->server_address || !*config->server_address || strpbrk(config->server_address, " \r\n\t")) {
        return "gwConf.serverAddress";
    }
    const char *id = config->gateway_id_text;
    if (id && id[0] == '0' && (id[1] == 'x' || id[1] == 'X')) {
        id += 2;
    }
    if (!id || !*id || strlen(id) > 16 || id[strspn(id, "0123456789abcdefABCDEF")]) {
        return "gwConf.gatewayid";
    }
    /* MQTT uses the full text; the radio header carries only the low 32 bits. */
    config->gateway_id = (uint32_t)strtoull(id, NULL, 16);
    if (strlen(config->gateway_id_text) + strlen(config->project_id) + 3 >= sizeof(config->client_id)) {
        return "clientid (gatewayid + projectid too long)";
    }
    if (interval(gateway, "keepaliveInterval", &config->keep_alive_seconds)) {
        return "gwConf.keepaliveInterval";
    }
    if (interval(gateway, "heartbeatInterval", &config->heartbeat_seconds)) {
        return "gwConf.heartbeatInterval";
    }
    if (gps_config(gateway, config)) {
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
            config->frequency_group = i;
            return NULL;
        }
    }
    return "SX130x_conf radio_0.freq / radio_1.freq (unsupported pair)";
}

static int read_version(const char *path, gateway_config_t *config)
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
    while (c != EOF && !isspace(c) && n < sizeof(config->version) - 1) {
        if (!isprint(c) || c == '"' || c == '\\') {
            break;
        }
        config->version[n++] = (char)c;
        c = fgetc(fp);
    }
    int valid = n > 0 && (c == EOF || isspace(c)) && !ferror(fp);
    return fclose(fp) == 0 && valid ? 0 : -1;
}

int gateway_config_load(const char *path, const char *version_path)
{
    JSON_Value *next = json_parse_file_with_comments(path);
    gateway_config_t config = {0};
    const char *error = next ? parse_config(json_value_get_object(next), &config) : "JSON file";
    if (error) {
        fprintf(stderr, "%s: missing or invalid %s\n", path, error);
        json_value_free(next);
        return -1;
    }
    if (read_version(version_path, &config)) {
        fprintf(stderr, "%s: unreadable or invalid version\n", version_path);
        json_value_free(next);
        return -1;
    }

    srand((unsigned)time(NULL));
    snprintf(config.client_id, sizeof(config.client_id), "%s%s%02u",
             config.gateway_id_text, config.project_id, (unsigned)(rand() & 255));
    json_value_free(document);
    document = next;
    current = config;
    return 0;
}

const gateway_config_t *gateway_config_get(void) { return &current; }
uint32_t gateway_config_gateway_id(void) { return current.gateway_id; }
uint32_t gateway_config_frequency_group(void) { return current.frequency_group; }
uint32_t gateway_config_control_frequency_hz(void) { return groups[current.frequency_group].control; }
