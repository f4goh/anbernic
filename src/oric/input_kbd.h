/*
 * Abstraction entree clavier unifiee : SDL2 (PC) + evdev auto-detecte (Anbernic USB/BT)
 */

#ifndef INPUT_KBD_H
#define INPUT_KBD_H

#include <stdbool.h>
#include <SDL2/SDL.h>
#include "ps2_kbd.h"

#ifdef __cplusplus
extern "C" {
#endif

void        input_kbd_init(void);
void        input_kbd_close(void);
void        input_kbd_clear(void);
bool        input_kbd_poll(Ps2KeyEvent *ev);
void        input_kbd_handle_sdl(const SDL_KeyboardEvent *kev);
void        input_kbd_set_device_override(const char *dev_path);
const char *input_kbd_device_name(void);

#ifdef __cplusplus
}
#endif

#endif /* INPUT_KBD_H */
