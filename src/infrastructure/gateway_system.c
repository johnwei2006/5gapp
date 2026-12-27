#include "gateway_system.h"
#include "src/infrastructure/network_options.h"

#ifndef __WIN__
#include <stdlib.h>
#endif

bool gateway_system_apply_firmware(void)
{
#ifndef __WIN__
    return system(GATEWAY_FIRMWARE_APPLY_COMMAND) == 0;
#else
    return false;
#endif
}

void gateway_system_reboot(void)
{
#ifndef __WIN__
    (void)system("reboot");
#endif
}
