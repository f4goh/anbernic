/*
 * Oric Atmos Emulator for Linux PC & Anbernic RG40XX H (ARM64 / muOS)
 * Configuration materielle et carte memoire Oric
 */

#ifndef ORIC_CONFIG_H
#define ORIC_CONFIG_H

/* --------------------------------------------------------------------------
 * Horloge et memoire Oric Atmos
 * -------------------------------------------------------------------------- */
#define ORIC_CLOCK_FREQ         1000000UL
#define ORIC_AY38910_CLOCK      1000000UL

#define ORIC_RAM_START          0x0000U
#define ORIC_RAM_SIZE           0xC000U   /* 48 Ko RAM : 0x0000 - 0xBFFF */
#define ORIC_ROM_START          0xC000U
#define ORIC_ROM_SIZE           0x4000U   /* 16 Ko ROM : 0xC000 - 0xFFFF */

#define ORIC_IO_START           0x0300U
#define ORIC_IO_END             0x0400U   /* Plage I/O complete 0x0300 - 0x03FF */
#define ORIC_ACIA_START         0x031CU
#define ORIC_ACIA_END           0x0320U   /* ACIA 6551 : 0x031C - 0x031F */

#define ORIC_SCREEN_ADDR        0xBB80U
#define ORIC_HIRES_ADDR         0xA000U
#define ORIC_SCREEN_COLS        40U
#define ORIC_SCREEN_ROWS        28U
#define ORIC_MONITOR_SIZE       (ORIC_SCREEN_COLS * ORIC_SCREEN_ROWS) /* 1120 octets */

#define ORIC_SCREEN_WIDTH       240U
#define ORIC_SCREEN_HEIGHT      224U

/* Audio SDL2 */
#define SAMPLE_FREQUENCY        48000U

/* Limites stockage et mapping manette Anbernic (14 entrees) */
#define SD_MAX_FILENAME_LEN     48U
#define SD_MAX_LIST_FILES       64U
#define PAD_BTN_COUNT           14U

/* Compatibilite macros RP2350 -> GCC Linux */
#ifndef __not_in_flash_func
#define __not_in_flash_func(fn) fn
#endif
#ifndef __aligned
#define __aligned(x) __attribute__((aligned(x)))
#endif

#endif /* ORIC_CONFIG_H */
