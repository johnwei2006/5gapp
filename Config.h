#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    const char *modelid;
    uint32_t gatewayid;
    const char *deviceid;
    const char *projectid;
    const char *gatewayid_str;
    const char *serverAddress;
    const char *clientid;
    uint16_t serverPort;
    uint16_t keepaliveInterval;
    uint16_t heartbeatInterval;
    char enableGPS;
    struct {
        double lat;
        double lon;
        double alt;
    } fakeGPS;

    uint32_t freqgroup;
    uint8_t version[16];
	uint8_t dataversion[16];
	uint8_t irrversion[16];
	uint8_t actversion[16];
} ConfigInfo_t;

#define EXIT_FAIL -1

void ConfigInit(void);
ConfigInfo_t *ConfigGetInfo(void);
uint32_t ConfigGetInfoGwId(void);
uint32_t ConfigGetInfoFreqGroup(void);
uint32_t GetInfoCtrChannelFreq(void);
#endif // !CONFIG_H
