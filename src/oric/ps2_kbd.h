/*
 * Types et utilitaires clavier PS/2 Set-2 pour Oric Atmos
 */

#ifndef PS2_KBD_H
#define PS2_KBD_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t code;      /* Scancode PS/2 Set-2 */
    bool    extended;  /* Prefixe 0xE0 */
    bool    pressed;   /* true = appui, false = relachement */
    uint8_t source;    /* 0 = evdev, 1 = SDL2 */
} Ps2KeyEvent;

void ps2_set_azerty(bool azerty_fr);
bool ps2_is_azerty(void);
char ps2_scancode_to_ascii(uint8_t code);

#ifdef __cplusplus
}
#endif

#endif /* PS2_KBD_H */
