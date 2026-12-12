# make                      -> desktop build (build/desktop/stickfight)
# make PLATFORM=miyoomini   -> ARM build (run inside the Miyoo Mini toolchain container)
# make package PLATFORM=miyoomini -> dist/App/StickFight ready to copy to the SD card
PLATFORM ?= desktop
BUILD    := build/$(PLATFORM)
BIN      := $(BUILD)/stickfight
CC       := $(CROSS_COMPILE)gcc

SDL_CFLAGS := $(shell sdl-config --cflags 2>/dev/null)
SDL_LIBS   := $(shell sdl-config --libs 2>/dev/null || echo -lSDL)
CFLAGS  := -O2 -Wall -Wextra -std=gnu11 $(SDL_CFLAGS)
LDLIBS  := $(SDL_LIBS) -lm

ifeq ($(PLATFORM),miyoomini)
CFLAGS += -DROTATE180=1 -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard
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
