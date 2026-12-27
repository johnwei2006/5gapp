#ifndef GATEWAY_WATCHDOG_H
#define GATEWAY_WATCHDOG_H
#include <stdint.h>
#include <stdbool.h>

/* Threads name for monitor soft service */
/*
 * total ten threads in the system, create thread use pthread_creat function.
 * main, DeamonmIdleTask, NetworkMonitoThread
 * lpf_main, thread_up, thread_down, thread_jit
 * LogThread, sqlite3 and mqtt_thread.
 * But DeamonmIdleTask don't handle for soft watchdog,
 * if this thread is abnormal, the system will watchdog reboot as well.
 * Setting hardware watchdog timeout for 8s.
 */
#define WATCHDOG_OBSERVER_GATEWAY_APPLICATION   "cs_taskObserver"
#define WATCHDOG_OBSERVER_LPF_MAIN              "lpf_main"
#define WATCHDOG_OBSERVER_THREAD_UP             "thread_up"
#define WATCHDOG_OBSERVER_THREAD_DOWN           "thread_down"
#define WATCHDOG_OBSERVER_THREAD_JIT            "thread_jit"
#define WATCHDOG_OBSERVER_LOG                   "log"
#define WATCHDOG_SCAN_INTERVAL_MS               100
#define WATCHDOG_OBSERVER_TIMEOUT_COUNT         (8000 / WATCHDOG_SCAN_INTERVAL_MS)

#define KEEPALIVE_GPIO_PATH     "/sys/class/gpio/gpio194"
#define KEEPALIVE_GPIO_EXPORT 	"echo 194 > /sys/class/gpio/export"
#define KEEPALIVE_GPIO_UNEXPORT "echo 194 > /sys/class/gpio/unexport"
#define KEEPALIVE_GPIO_OUT      "echo out > /sys/class/gpio/gpio194/direction"
#define KEEPALIVE_GPIO_HIGH     "echo  1 > /sys/class/gpio/gpio194/value"
#define KEEPALIVE_GPIO_LOW      "echo  0 > /sys/class/gpio/gpio194/value"
#ifdef __WIN__
#define KEEPALIVE_GPIO_LEVEL(x) ((void)(x))
#else
#define KEEPALIVE_GPIO_LEVEL(x) \
do { \
	if(x) { \
		system(KEEPALIVE_GPIO_HIGH); \
	}else { \
		system(KEEPALIVE_GPIO_LOW); \
	} \
}while(0);
#endif

int     gateway_watchdog_feed(void* arg);
void*   gateway_watchdog_register(const char* name, uint8_t timeout_count);
bool gateway_watchdog_initialize(void);

#endif//!@__MONITOSERVICE_H
