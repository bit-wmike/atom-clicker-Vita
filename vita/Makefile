# Atom Clicker (PS Vita port) - build: make TARGET=host | make TARGET=vita vpk | make sim
TARGET ?= host
VERSION := $(shell cat VERSION)
SRC := src/app.c src/game.c src/late.c src/extdata.c src/gamedata.c src/num.c src/scene.c src/draw.c src/font.c src/audio.c src/stb_vorbis_impl.c
CFLAGS_COMMON := -O2 -std=gnu11 -Wall -Wno-unused-function -Wno-format-truncation -DVERSION_STR=\"$(VERSION)\"

ifeq ($(TARGET),host)
BUILD ?= build/host
CC := gcc
CFLAGS := $(CFLAGS_COMMON) -g
OBJ := $(patsubst %.c,$(BUILD)/%.o,$(SRC) platform/host/main_host.c)
all: $(BUILD)/atomclicker_host
$(BUILD)/atomclicker_host: $(OBJ)
	$(CC) -o $@ $^ -lm
sim: $(BUILD)/sim
$(BUILD)/sim: tools/sim.c src/game.c src/late.c src/extdata.c src/gamedata.c src/num.c src/game.h src/gamedata.h src/extdata.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -Wall -o $@ tools/sim.c src/game.c src/late.c src/extdata.c src/gamedata.c src/num.c -lm
else
BUILD ?= build/vita
CC := arm-vita-eabi-gcc
CFLAGS := $(CFLAGS_COMMON) -g -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DVITA
LIBS := -lvita2d -lSceDisplay_stub -lSceGxm_stub -lSceSysmodule_stub -lSceCtrl_stub -lSceTouch_stub \
        -lSceAudio_stub -lScePower_stub -lSceAppUtil_stub -lSceAppMgr_stub -lSceCommonDialog_stub \
        -lSceKernelThreadMgr_stub -lSceRtc_stub -lScePgf_stub -lSceLibKernel_stub -lSceIofilemgr_stub \
        -lpthread -lm -lc
OUT := $(BUILD)/atomclicker_vita.elf
OBJ := $(patsubst %.c,$(BUILD)/%.o,$(SRC) platform/vita/main_vita.c)
all: $(OUT)
$(OUT): $(OBJ)
	$(CC) -Wl,-q -T platform/vita/vita.ld -o $@ $^ $(LIBS)
include platform/vita/vpk.mk
endif

# game tables from the original's TypeScript data (data/gamedata.json is dumped by tools/dump_data.ts)
src/gamedata.c src/gamedata.h: data/gamedata.json tools/gen_tables.py
	python3 tools/gen_tables.py data/gamedata.json src/gamedata.c src/gamedata.h

# sprite atlas from the original's SVG icons and the Kenney particles (generated, not committed)
assets/atlas.raw src/atlas.h: tools/make_atlas.py
	python3 tools/make_atlas.py .. assets/atlas.raw src/atlas.h
src/extdata.c src/extdata.h: data/ext.json tools/gen_ext.py tools/de_ext.py
	python3 tools/gen_ext.py data/ext.json src/extdata.c src/extdata.h
$(OBJ): src/atlas.h src/gamedata.h src/extdata.h src/game.h

# LiveArea art (committed; regenerate with: make art)
art:
	python3 tools/make_art.py .. platform/vita/sce_sys

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build
.PHONY: all clean sim vpk art
