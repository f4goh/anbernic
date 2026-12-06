/*
 * Stockage et application de la configuration emulatoreur (oric.cfg)
 */

#ifndef ORIC_CONFIG_STORE_H
#define ORIC_CONFIG_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ORIC_CFG_FILENAME "oric.cfg"

typedef struct {
    bool    microdisc_mode;
    bool    azerty_kbd;
    bool    audio_mute;
    uint8_t audio_volume;    /* 25, 50, 75, 100 */
    bool    audio_dc_filter;
    uint8_t video_palette;   /* 0=RGB, 1=Vert, 2=Ambre, 3=Mono */
    uint8_t pad_preset;      /* 0=Perso, 1=Fleches, 2=ZQSD, 3=WASD, 4=IJKL */
    uint8_t pad_col[PAD_BTN_COUNT];
    uint8_t pad_row[PAD_BTN_COUNT];
    uint8_t uart_mode;       /* PC: 0=OFF, 1=/dev/ttyUSB0, 2=/dev/ttyACM0, 3=custom */
    char    uart_dev[64];
    char    keyboard_dev[64];
} OricConfig;

void        config_set_defaults(OricConfig *cfg);
void        config_parse_text(const char *txt, size_t len, OricConfig *cfg);
size_t      config_format_text(const OricConfig *cfg, char *out, size_t cap);

OricConfig *config_get(void);
bool        config_load(void);
bool        config_save(void);
void        config_apply(const OricConfig *cfg);

#ifdef __cplusplus
}
#endif

#endif /* ORIC_CONFIG_STORE_H */
