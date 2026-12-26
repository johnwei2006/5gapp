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
APP := main.c Config.c CoreService.c CSLora.c Hisiniops.c MonitoSoftService.c
HISTORY ?= 0
ifeq ($(HISTORY),1)
APP += DBService.c sqlite/sqlite3.c
else ifneq ($(HISTORY),0)
$(error HISTORY must be 0 or 1)
endif
COMMON += -DEN_HISTORY_SQLDB=$(HISTORY)
# Same SX1302 SPI variant as libloragw/Makefile, not the unrelated USB sources.
HAL := spi i2c aux reg sx1250 sx125x sx1302 cal debug hal stts751 gps sx1302_timestamp sx1302_rx
SOURCES := $(APP) $(wildcard Util/*.c Util/crclib/*.c lora/*.c lora_pkt_fwd/*.c \
           mqtt/*.c netService/*.c) $(HAL:%=libloragw/src/loragw_%.c) libtools/src/tinymt32.c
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
	rm -rf output/obj output/tests output/lora-gateway

HOSTFLAGS := -std=gnu99 -g -O1 -pthread $(INCLUDES) -Wall -Werror=implicit-function-declaration
.PHONY: test sanitize
test:
	@mkdir -p output/tests
	$(HOSTCC) $(HOSTFLAGS) $(SAN) tests/config.c Config.c lora_pkt_fwd/parson.c -lm -o output/tests/config
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	cp tests/gateway.json "$$tmp/input.json"; cd "$$tmp"; \
	"$(CURDIR)/output/tests/config" input.json; cmp input.json "$(CURDIR)/tests/gateway.json"

sanitize:
	$(MAKE) test SAN="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
