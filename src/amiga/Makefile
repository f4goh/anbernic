TARGET = amiga

FRONTEND_SRC = \
	main.c \
	amiga_config.c \
	config_menu.c \
	input_sdl2.c \
	video_sdl2.c \
	audio_sdl2.c \
	uae_stubs.c

UAE_SRC = \
	uae_core/main.c \
	uae_core/newcpu.c \
	uae_core/memory.c \
	uae_core/cpuemu.c \
	uae_core/cpustbl.c \
	uae_core/cpudefs.c \
	uae_core/readcpu.c \
	uae_core/custom.c \
	uae_core/cia.c \
	uae_core/serial.c \
	uae_core/blitter.c \
	uae_core/blitfunc.c \
	uae_core/blittable.c \
	uae_core/autoconf.c \
	uae_core/ersatz.c \
	uae_core/filesys.c \
	uae_core/hardfile.c \
	uae_core/keybuf.c \
	uae_core/expansion.c \
	uae_core/zfile.c \
	uae_core/fpp.c \
	uae_core/gfxutil.c \
	uae_core/traps.c \
	uae_core/gayle.c \
	uae_core/rommgr.c \
	uae_core/disk.c \
	uae_core/audio.c \
	uae_core/drawing.c \
	uae_core/inputdevice.c \
	uae_core/uaelib.c \
	uae_core/uaeexe.c \
	uae_core/missing.c \
	uae_core/fsusage.c \
	uae_core/cfgfile.c \
	uae_core/native2amiga.c \
	uae_core/fsdb.c \
	uae_core/fsdb_unix.c \
	uae_core/identify.c \
	uae_core/timemgr.c \
	uae_core/crc32.c \
	uae_core/savestate.c \
	uae_core/writelog.c \
	uae_core/hotkeys.c \
	uae_core/sinctable.c \
	uae_core/rawkeys.c \
	uae_core/keymap/keymap.c \
	uae_core/keymap/x11pc_rawkeys.c \
	uae_core/md-support.c

SRC = $(FRONTEND_SRC) $(UAE_SRC)

COMMON_INC = -I. -Iuae_core -Iuae_core/include
COMMON_DEFS = -DNO_MAIN_IN_MAIN_C -DUSE_SDL -DUSE_SDL_SOUND -DKMOD_LMETA=KMOD_LGUI -DKMOD_RMETA=KMOD_RGUI
UAE_WARN = -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function -Wno-format -Wno-pointer-sign -Wno-implicit-function-declaration -Wno-int-conversion

# --- Configuration PC (x86_64) ---
CC_PC = gcc
CFLAGS_PC = -Wall -O2 -g -DPLATFORM_PC $(COMMON_DEFS) $(COMMON_INC) $(UAE_WARN) \
	$(shell pkg-config --cflags sdl2)
LIBS_PC = $(shell pkg-config --libs sdl2) -lm -lpthread
OBJ_PC = $(patsubst %.c,obj/pc/%.o,$(SRC))

# --- Configuration Anbernic RG40XX H (ARM64) ---
CC_ARM64 = aarch64-linux-gnu-gcc
SDL2_ARM64 = ../../SDL2-SDK-arm64
CFLAGS_ARM64 = -Wall -O2 -fsigned-char -fno-strict-aliasing -march=armv8-a -mtune=cortex-a53 -DPLATFORM_ANBERNIC $(COMMON_DEFS) $(COMMON_INC) $(UAE_WARN) \
	-I$(SDL2_ARM64)/include -I$(SDL2_ARM64)/include/SDL2
LIBS_ARM64 = -L$(SDL2_ARM64)/lib -lSDL2 -lm -lpthread
OBJ_ARM64 = $(patsubst %.c,obj/arm64/%.o,$(SRC))

.PHONY: all pc arm64 clean

all: pc arm64

pc: $(TARGET)-pc

arm64: $(TARGET)-arm64

$(TARGET)-pc: $(OBJ_PC)
	$(CC_PC) $(OBJ_PC) $(LIBS_PC) -o $@

obj/pc/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC_PC) $(CFLAGS_PC) -c $< -o $@

$(TARGET)-arm64: $(OBJ_ARM64)
	$(CC_ARM64) $(OBJ_ARM64) $(LIBS_ARM64) -o $@

obj/arm64/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC_ARM64) $(CFLAGS_ARM64) -c $< -o $@

clean:
	rm -rf $(TARGET)-pc $(TARGET)-arm64 obj
