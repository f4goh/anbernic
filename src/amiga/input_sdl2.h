#ifndef INPUT_SDL2_H
#define INPUT_SDL2_H

#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MENU_NAV_NONE = 0,
    MENU_NAV_UP,
    MENU_NAV_DOWN,
    MENU_NAV_LEFT,
    MENU_NAV_RIGHT,
    MENU_NAV_OK,
    MENU_NAV_BACK,
    MENU_NAV_TAB_PREV,
    MENU_NAV_TAB_NEXT,
    MENU_NAV_QUIT
} MenuNavAction;

void          input_sdl2_init(void);
void          input_sdl2_shutdown(void);
void          input_sdl2_poll_emu(void);
bool          input_sdl2_menu_requested(void);
void          input_sdl2_clear_menu_request(void);
MenuNavAction input_sdl2_poll_menu(void);
void          input_sdl2_reset_menu_state(void);
bool          input_sdl2_mouse_grabbed(void);

#endif /* INPUT_SDL2_H */
