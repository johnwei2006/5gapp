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
#include "Common.h"
#include "Config.h"

#define CONFIG_FILE_PATH "global_conf.json"
#define GATEWAY_CONF_KEY "gwConf"
#define CONF_MODELID "modelid"
#define CONF_DEVICEID "deviceid"
#define CONF_PROJECTID "projectid"
#define CONF_GATEWAYID "gatewayid"
#define CONF_SERVERADDRESS "serverAddress"
#define CONF_CLIENTID "clientid"
#define CONF_KEEPALIVEINTERVAL  "keepaliveInterval"
#define CONF_HEARTBEATINTERVAL  "heartbeatInterval"
#define CONF_ENABLE_GPS "enableGPS"
#define CONF_FAKE_GPS "fakeGPS"
#define SX130X_CONF_KEY "SX130x_conf"
#define SX130X_RADIO0_FREQ "radio_0.freq"
#define SX130X_RADIO1_FREQ "radio_1.freq"

#define LORA_FREQ_GROUP_NUM     10
#define LORA_RADIO_NUM          2

uint32_t radio_freq_group[LORA_FREQ_GROUP_NUM][LORA_RADIO_NUM] = {
    {470600000, 471400000},
    {472200000, 473000000},
    {473800000, 474600000},
    {475400000, 476200000},
    {486200000, 487000000},
    {487800000, 488600000},
    {479000000, 479800000},
    {480800000, 481600000},
    {482600000, 483400000},
    {484400000, 485200000},
};
//TODO
uint32_t  radio_freqctrl_channel[10] = { 476700000 , 476700000 ,478700000 ,477100000 ,483900000, 489500000, 478500000, 480300000 ,482100000 ,485700000 };

static ConfigInfo_t s_configInfo;
static char s_clientId_buf[64];

void ConfigInit(void)
{
	FILE *fp = NULL;
	char buf[100];
    uint32_t radio0;
    uint32_t radio1;
    /* Parse config files */
    JSON_Value *json = json_parse_file_with_comments(CONFIG_FILE_PATH);
    if (json == NULL) {
        LOGERR("Config file parse fail.");
        exit(EXIT_FAIL);
    }
    /* Get gwConfig json object */
    JSON_Object *conf = json_object_get_object(json_value_get_object(json), GATEWAY_CONF_KEY);
    if (conf == NULL) {
        LOGERR("Config file does not have %s.", GATEWAY_CONF_KEY);
        return;
    }

    const char *str = json_object_get_string(conf, CONF_MODELID);
    if (str != NULL) {
        s_configInfo.modelid = CUStringDup(str);

        //free(s_configInfo.modelid);
        LOG("modelid = %s", s_configInfo.modelid);
    }

    str = json_object_get_string(conf, CONF_DEVICEID);
    if (str != NULL) {
        s_configInfo.deviceid = CUStringDup(str);
        LOG("deviceid = %s", s_configInfo.deviceid);
    }

    str = json_object_get_string(conf, CONF_PROJECTID);
    if (str != NULL) {
        s_configInfo.projectid = CUStringDup(str);
        LOG("projectid = %s", s_configInfo.projectid);
    }

    str = json_object_get_string(conf, CONF_GATEWAYID);
    if (str != NULL) {
        s_configInfo.gatewayid_str = CUStringDup(str);
        if (sscanf(s_configInfo.gatewayid_str, "%x", &s_configInfo.gatewayid) < 0)
            exit(EXIT_FAIL);
        LOG("gatewayid_str = %s, gatewayid: 0x%x", s_configInfo.gatewayid_str, s_configInfo.gatewayid);
    }

    str = json_object_get_string(conf, CONF_SERVERADDRESS);
    if (str != NULL) {
        s_configInfo.serverAddress = CUStringDup(str);
        //LOG("serverAddress = %s", s_configInfo.serverAddress);
    } else {
        LOG("Getting serverAddress configuration failed");
        exit(EXIT_FAIL);
    }
    s_configInfo.keepaliveInterval = (uint16_t)json_object_get_number(conf, CONF_KEEPALIVEINTERVAL);
    LOG("CFG-INFO:keepaliveInterval = %d", s_configInfo.keepaliveInterval);
    s_configInfo.heartbeatInterval = (uint16_t)json_object_get_number(conf, CONF_HEARTBEATINTERVAL);
    LOG("CFG-INFO:heartbeatInterval = %d", s_configInfo.heartbeatInterval);
    s_configInfo.enableGPS = (char)json_object_get_number(conf, CONF_ENABLE_GPS);
    LOG("enableGPS = %d", s_configInfo.enableGPS);

    JSON_Array *fakeGPSArr = json_object_get_array(conf, CONF_FAKE_GPS);
    if (fakeGPSArr) {
        s_configInfo.fakeGPS.lat = json_array_get_number(fakeGPSArr, 0);
        s_configInfo.fakeGPS.lon = json_array_get_number(fakeGPSArr, 1);
        s_configInfo.fakeGPS.alt = json_array_get_number(fakeGPSArr, 2);
        LOG("fake gps,lat=%lf lon=%lf alt=%lf",
            s_configInfo.fakeGPS.lat,
            s_configInfo.fakeGPS.lon,   
            s_configInfo.fakeGPS.alt);
    }
  
    /* Get SX130x_config json object */
    JSON_Object *sx130x_conf = json_object_get_object(json_value_get_object(json), SX130X_CONF_KEY);
    if (sx130x_conf == NULL) {
        LOGERR("SX130x Config object does not have %s.", SX130X_CONF_KEY);
        exit(EXIT_FAIL);
    }
    /* Get SX130x_config radio.0_1 freq value and computing freqgroup value */
    radio0 = (uint32_t)json_object_dotget_number(sx130x_conf, SX130X_RADIO0_FREQ);
    radio1 = (uint32_t)json_object_dotget_number(sx130x_conf, SX130X_RADIO1_FREQ);
    for (int i = 0; i < LORA_FREQ_GROUP_NUM; i++) {
        if ((radio0 == radio_freq_group[i][0]) && (radio1 == radio_freq_group[i][1])) {
            s_configInfo.freqgroup = i;
            break;
        }
    }

    json_value_free(json);

    /* Read App VERSION */
    fp = fopen("VERSION", "r");

	if (fp) {

	    memset(buf,0, sizeof(buf));
        fread(buf, 1, 100, fp);
        LOG("read VERSION %s\r\n", s_configInfo.version);
        int rc = sscanf(buf, "%s", s_configInfo.version);
        fclose(fp);
    }
	
}

static void gw_clientid_generate(void) {
    
    JSON_Value* json = json_parse_file_with_comments(CONFIG_FILE_PATH);
    if (json == NULL) {
        LOGERR("Config file parse fail.");
        return;
    }

    JSON_Object* conf = json_object_get_object(json_value_get_object(json), GATEWAY_CONF_KEY);
    if (conf == NULL) {
        LOGERR("Config file does not have %s.", GATEWAY_CONF_KEY);
        return;
    }

    srand((unsigned)time(NULL));
    sprintf(s_clientId_buf, "%s%s%02d", s_configInfo.gatewayid_str, s_configInfo.projectid, (uint8_t)rand());
    s_configInfo.clientid = s_clientId_buf;
   
    LOG("clientid = %s", s_configInfo.clientid);

    json_object_set_string(conf, CONF_CLIENTID, s_configInfo.clientid);
    
    json_serialize_to_file_pretty(json, CONFIG_FILE_PATH);
 
    json_value_free(json);
}

ConfigInfo_t *ConfigGetInfo(void)
{
    static uint8_t cilentid_generate_flag = false;

    if (!cilentid_generate_flag) {
        
        cilentid_generate_flag = true;
        gw_clientid_generate();
    }
  
    return &s_configInfo;
}

uint32_t ConfigGetInfoGwId(void)
{
    return s_configInfo.gatewayid;
}

uint32_t ConfigGetInfoFreqGroup(void)
{
    return s_configInfo.freqgroup;
}

uint32_t GetInfoCtrChannelFreq(void) {

    uint32_t freqgroup = ConfigGetInfoFreqGroup();
    
    return radio_freqctrl_channel[freqgroup];
}

/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
