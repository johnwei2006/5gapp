#ifndef GATEWAY_CONFIG_H
#define GATEWAY_CONFIG_H
#include <stdint.h>

typedef struct {
    const char *model_id;
    uint32_t gateway_id;
    const char *device_id;
    const char *project_id;
    const char *gateway_id_text;
    const char *server_address;
    char client_id[64];
    uint16_t server_port;
    uint16_t keep_alive_seconds;
    uint16_t heartbeat_seconds;
    char gps_enabled;
    struct {
        double latitude;
        double longitude;
        double altitude;
    } simulated_gps;

    uint32_t frequency_group;
    char version[24];
	uint8_t data_version[16];
	uint8_t irrigation_version[16];
	uint8_t actuator_version[16];
} gateway_config_t;

/* Load once before starting workers. On failure the previous snapshot survives. */
int gateway_config_load(const char *path, const char *version_path);
const gateway_config_t *gateway_config_get(void);
uint32_t gateway_config_gateway_id(void);
uint32_t gateway_config_frequency_group(void);
uint32_t gateway_config_control_frequency_hz(void);
#endif // !GATEWAY_CONFIG_H
