#ifndef CONFIG_H
#define CONFIG_H
#include <stdint.h>

typedef struct {
    const char *modelid;
    uint32_t gatewayid;
    const char *deviceid;
    const char *projectid;
    const char *gatewayid_str;
    const char *serverAddress;
    char clientid[64];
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
    char version[24];
	uint8_t dataversion[16];
	uint8_t irrversion[16];
	uint8_t actversion[16];
} ConfigInfo_t;

/* Load once before starting workers. On failure the previous snapshot survives. */
int ConfigLoad(const char *path, const char *version_path);
const ConfigInfo_t *ConfigGetInfo(void);
uint32_t ConfigGetInfoGwId(void);
uint32_t ConfigGetInfoFreqGroup(void);
uint32_t GetInfoCtrChannelFreq(void);
#endif // !CONFIG_H
