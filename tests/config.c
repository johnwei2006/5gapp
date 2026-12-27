#include "src/infrastructure/gateway_config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void write_file(const char *name, const char *data)
{
    FILE *fp = fopen(name, "w");
    assert(fp && fputs(data, fp) >= 0 && fclose(fp) == 0);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    write_file("VERSION", "1.2.3\n");
    assert(gateway_config_load(argv[1], "VERSION") == 0);
    const gateway_config_t *cfg = gateway_config_get();
    assert(strcmp(cfg->gateway_id_text, "102c53dd001") == 0);
    assert(gateway_config_gateway_id() == 0xc53dd001);
    assert(strncmp(cfg->client_id, "102c53dd001example", strlen("102c53dd001example")) == 0);
    assert(strcmp(cfg->version, "1.2.3") == 0);
    assert(cfg->simulated_gps.latitude == 31 && cfg->simulated_gps.longitude == 121);
    assert(cfg->heartbeat_seconds == 120 && cfg->keep_alive_seconds == 60);
    assert(gateway_config_frequency_group() == 1 && gateway_config_control_frequency_hz() == 476700000);

    const char *bad[] = {
        "{}", "not json", "{} trailing", "{\"gwConf\":{}}",
#define GW "{\"gwConf\":{\"projectid\":\"abc\",\"serverAddress\":\"localhost\","
#define RADIO "},\"SX130x_conf\":{\"radio_0\":{\"freq\":470600000},\"radio_1\":{\"freq\":471400000}}}"
        GW "\"gatewayid\":\"123xyz\"" RADIO,
        GW "\"gatewayid\":\"0x\"" RADIO,
        GW "\"gatewayid\":\"1\",\"heartbeatInterval\":65536" RADIO,
        GW "\"gatewayid\":\"1\",\"keepaliveInterval\":2.5" RADIO,
        GW "\"gatewayid\":\"1\",\"fakeGPS\":[0,181,0]" RADIO,
        GW "\"gatewayid\":\"1\",\"enableGPS\":\"false\"" RADIO,
        GW "\"gatewayid\":\"1\"},\"SX130x_conf\":{}}",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        write_file("bad.json", bad[i]);
        assert(gateway_config_load("bad.json", "VERSION") != 0);
        assert(strcmp(gateway_config_get()->project_id, "example") == 0);
        assert(gateway_config_frequency_group() == 1);
    }
    write_file("VERSION", "123456789012345678901234");
    assert(gateway_config_load(argv[1], "VERSION") != 0);
    assert(strcmp(gateway_config_get()->version, "1.2.3") == 0);
    assert(unlink("VERSION") == 0);
    write_file("good.json", GW "\"gatewayid\":\"0xAB\"" RADIO);
    assert(gateway_config_load("good.json", "VERSION") == 0);
    assert(gateway_config_gateway_id() == 0xab && gateway_config_frequency_group() == 0);
    assert(gateway_config_get()->version[0] == '\0');
    puts("PASS config: identifiers, timing, GPS, frequencies, version, rollback");
}
