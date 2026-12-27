#pragma once
#include <stdbool.h>

/* Apply the staged gateway firmware archive using the platform upgrade script. */
bool gateway_system_apply_firmware(void);

/* Request an immediate gateway reboot. */
void gateway_system_reboot(void);
