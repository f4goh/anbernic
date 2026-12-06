# Nom du programme
TARGET = oric

# Sources
SRC = \
	main.c \
	bus.c \
	ula.c \
	video.c \
	audio.c \
	emu2149.c \
	via6522.c \
	vrEmu6502.c \
	acia6551.c \
	acia6551_uart.c \
	microdisc.c \
	microdisc_rom.c \
	tape.c \
	monitor.c \
	woz_asm.c \
	config_menu.c \
	config_store.c \
	oric_keyboard.c \
	input.c \
	input_kbd.c \
	platform_hal.c \
	rom.c \
	charset.c

#==========================
# Compilation PC (SDL2)
#==========================

CC_PC = gcc

CFLAGS_PC = -Wall -O2 -DPLATFORM_PC -include config.h \
	$(shell pkg-config --cflags sdl2)

LIBS_PC = $(shell pkg-config --libs sdl2)

pc:
	$(CC_PC) $(SRC) $(CFLAGS_PC) $(LIBS_PC) -o $(TARGET)-pc

#==========================
# Compilation ARM64 (Anbernic RG40XX H)
#==========================

CC_ARM64 = aarch64-linux-gnu-gcc

SDL2_ARM64 = ../../SDL2-SDK-arm64

CFLAGS_ARM64 = -Wall -O3 -march=armv8-a -mtune=cortex-a53 -DPLATFORM_ANBERNIC -include config.h \
	-I$(SDL2_ARM64)/include

LIBS_ARM64 = \
	-L$(SDL2_ARM64)/lib \
	-lSDL2

arm64:
	$(CC_ARM64) $(SRC) $(CFLAGS_ARM64) $(LIBS_ARM64) -o $(TARGET)-arm64

#==========================
# Nettoyage
#==========================

clean:
	rm -f $(TARGET)-pc $(TARGET)-arm64
