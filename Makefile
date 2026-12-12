# make                      -> desktop build (build/desktop/stickfight)
# make PLATFORM=miyoomini   -> ARM build (run inside the Miyoo Mini toolchain container)
# make package PLATFORM=miyoomini -> dist/App/StickFight ready to copy to the SD card
PLATFORM ?= desktop
BUILD    := build/$(PLATFORM)
BIN      := $(BUILD)/stickfight

ifeq ($(PLATFORM),miyoomini)
# The toolchain container only exports these from ~/.bashrc (interactive shells),
# so set them here for non-interactive `docker run`.
TC_ROOT      ?= /opt/miyoomini-toolchain
CROSS_COMPILE ?= $(TC_ROOT)/usr/bin/arm-linux-gnueabihf-
PREFIX       ?= $(TC_ROOT)/usr/arm-linux-gnueabihf/sysroot/usr
CC           := $(CROSS_COMPILE)gcc
CFLAGS  := -O2 -Wall -Wextra -std=gnu11 -DROTATE180=1 -march=armv7-a -mtune=cortex-a7 \
           -mfpu=neon-vfpv4 -mfloat-abi=hard -I$(PREFIX)/include -I$(PREFIX)/include/SDL
LDLIBS  := -L$(PREFIX)/lib -lSDL -lm
else
CC      := $(CROSS_COMPILE)gcc
CFLAGS  := -O2 -Wall -Wextra -std=gnu11 $(shell sdl-config --cflags 2>/dev/null)
LDLIBS  := $(shell sdl-config --libs 2>/dev/null || echo -lSDL) -lm
endif

all: $(BIN)
$(BIN): src/main.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

package: $(BIN)
	rm -rf dist && mkdir -p dist
	cp -r package/App dist/App
	cp $(BIN) dist/App/StickFight/stickfight
	chmod +x dist/App/StickFight/stickfight dist/App/StickFight/launch.sh

clean:
	rm -rf build dist
.PHONY: all package clean
