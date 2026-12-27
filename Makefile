# GNU Make. Keep host checks independent of the gateway toolchain.
CROSS_COMPILE ?= arm-linux-
ifeq ($(origin CC),default)
CC := $(CROSS_COMPILE)gcc
endif
HOSTCC ?= cc
CFLAGS ?= -O2 -g
INCLUDES := -I. -Imqtt -Ilora_pkt_fwd/inc -Ilibtools/inc -Ilibloragw/inc -Ilibhttp/inc
COMMON := -std=gnu99 -pthread $(INCLUDES)
TARGET := output/lora-gateway
GHTTP ?= libhttp/libghttp.a
RADIO_SOURCES := src/service/uplink_service.c src/service/downlink_service.c \
                 src/transport/downlink_queue.c src/protocol/lora_packet_codec.c
APP := main.c $(wildcard src/application/*.c src/transport/*.c src/protocol/*.c \
       src/infrastructure/*.c) $(filter-out src/service/history_service.c,$(wildcard src/service/*.c))
HISTORY ?= 0
ifeq ($(HISTORY),1)
APP += src/storage/history_database.c src/service/history_service.c sqlite/sqlite3.c
else ifneq ($(HISTORY),0)
$(error HISTORY must be 0 or 1)
endif
COMMON += -DENABLE_HISTORY_SQLITE=$(HISTORY)
# Same SX1302 SPI variant as libloragw/Makefile, not the unrelated USB sources.
HAL := spi i2c aux reg sx1250 sx125x sx1302 cal debug hal stts751 gps sx1302_timestamp sx1302_rx
UTIL_SOURCES := Util/CULog.c Util/CUTask.c Util/CommonUtil.c Util/json.c Util/MD5.c \
                Util/SoftdWdg.c Util/crclib/crc8.c Util/crclib/crc16.c
SOURCES := $(APP) $(UTIL_SOURCES) $(wildcard lora/*.c lora_pkt_fwd/*.c mqtt/*.c) \
           $(HAL:%=libloragw/src/loragw_%.c) libtools/src/tinymt32.c
OBJECTS := $(patsubst %.c,output/obj/%.o,$(SOURCES))

.PHONY: all clean
.DELETE_ON_ERROR:
all: $(TARGET)

$(TARGET): $(OBJECTS) $(GHTTP) Makefile
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(GHTTP) -pthread -lrt -lm -ldl $(LDLIBS)

# Make does not otherwise notice compiler/feature switches between invocations.
.PHONY: FORCE
output/obj/flags: FORCE
	@mkdir -p $(@D)
	@printf '%s\n' '$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(GHTTP) $(LDFLAGS) $(LDLIBS)' > $@.tmp
	@cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@

output/obj/%.o: %.c Makefile output/obj/flags
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

clean:
	rm -rf output/obj output/tests output/lora-gateway output/bridge output/state

HOSTFLAGS := -std=gnu99 -g -O1 -pthread $(INCLUDES) -Wall -Werror=implicit-function-declaration
QUEUE_TEST := tests/queues.c src/service/heartbeat_service.c $(RADIO_SOURCES) Util/CUTask.c Util/CommonUtil.c \
              Util/json.c Util/MD5.c lora/lora_firmware.c Util/crclib/crc16.c \
              lora_pkt_fwd/base64.c lora_pkt_fwd/parson.c src/infrastructure/firmware_file.c
.PHONY: test sanitize
test:
	@sh tests/layers.sh
	@mkdir -p output/tests
	$(HOSTCC) $(HOSTFLAGS) $(SAN) tests/config.c src/infrastructure/gateway_config.c lora_pkt_fwd/parson.c -lm -o output/tests/config
	$(HOSTCC) $(HOSTFLAGS) $(SAN) $(QUEUE_TEST) -lm -o output/tests/queues
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	cp tests/gateway.json "$$tmp/input.json"; cd "$$tmp"; \
	"$(CURDIR)/output/tests/config" input.json; cmp input.json "$(CURDIR)/tests/gateway.json"; \
	"$(CURDIR)/output/tests/queues"

sanitize:
	$(MAKE) test SAN="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"

# Integration harness: same ARM objects as production except the hardware entry point.
BRIDGE_OBJS := $(filter-out output/obj/main.o,$(OBJECTS)) output/obj/tests/bridge.o
WRAPS := system ntp_service_initialize gateway_watchdog_register gateway_watchdog_feed MQTTAsync_sendMessage
output/bridge: $(BRIDGE_OBJS) $(GHTTP) Makefile
	$(CC) $(LDFLAGS) -o $@ $(BRIDGE_OBJS) $(GHTTP) -pthread -lrt -lm -ldl \
		$(foreach f,$(WRAPS),-Wl,--wrap=$(f)) $(LDLIBS)

-include output/obj/tests/bridge.d

STATE_OBJS := $(filter-out output/obj/main.o,$(OBJECTS)) output/obj/tests/state.o
STATE_WRAPS := MQTTAsync_create MQTTAsync_connect MQTTAsync_setCallbacks MQTTAsync_subscribe \
               MQTTAsync_free MQTTAsync_freeMessage CUTickMS system firmware_file_path http_get http_request_destroy MQTTAsync_sendMessage
ifeq ($(HISTORY),1)
output/state: $(STATE_OBJS) $(GHTTP) Makefile
	$(CC) $(LDFLAGS) -o $@ $(STATE_OBJS) $(GHTTP) -pthread -lrt -lm -ldl \
		$(foreach f,$(STATE_WRAPS),-Wl,--wrap=$(f)) $(LDLIBS)
endif
-include output/obj/tests/state.d
