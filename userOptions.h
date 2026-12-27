#ifndef USER_OPTIONS_H
#define USER_OPTIONS_H

/* Log switch used by legacy Util modules. */
#define ENABLE_UTIL_LOG 1

/* Dynamic memory check. */
#define ENABLE_MEMORY_DEBUG 1

/* Control packets with ActWave preamble take priority in the downlink queue. */
#define ENABLE_ACTWAVE_PRIORITY 1

#ifndef ENABLE_HISTORY_SQLITE
#define ENABLE_HISTORY_SQLITE 0
#endif

#define SOFTWARE_WATCHDOG_TIMEOUT_MS 1000

#endif
