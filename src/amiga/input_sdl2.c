#include "input_sdl2.h"
#include "amiga_config.h"
#include "video_sdl2.h"

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "inputdevice.h"
#include "uae.h"

#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef PLATFORM_ANBERNIC
#define ANBERNIC_DEADZONE 600
#define ANBERNIC_AXIS_MAX 4096
#else
#define ANBERNIC_DEADZONE 600
#define ANBERNIC_AXIS_MAX 4096
#endif

#define SDL_DEADZONE 5000
#define SDL_AXIS_MAX 32767

static int                 s_evdev_fd   = -1;
static SDL_GameController *s_pad        = NULL;
static SDL_Joystick       *s_joy        = NULL;
static bool                s_menu_req   = false;
static bool                s_mouse_grab = false;

/* Gamepad state (unified evdev + SDL2) */
static int  s_dpad_x = 0, s_dpad_y = 0;
static int  s_lx = 0, s_ly = 0;     /* normalized -4096 .. +4096 */
static int  s_rx = 0, s_ry = 0;
static bool s_btn_a = false, s_btn_b = false, s_btn_x = false, s_btn_y = false;
static bool s_btn_l1 = false, s_btn_r1 = false, s_btn_sel = false, s_btn_start = false, s_btn_menu = false;

/* Previous states for edge detection */
static int  s_prev_joy_x = 0, s_prev_joy_y = 0;
static bool s_prev_fire = false;
static bool s_prev_lmb = false, s_prev_rmb = false;
static float s_mouse_acc_x = 0.0f, s_mouse_acc_y = 0.0f;

static void open_sdl_controllers(void)
{
    if (s_pad || s_joy) return;
    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++) {
        if (SDL_IsGameController(i)) {
            s_pad = SDL_GameControllerOpen(i);
            if (s_pad) return;
        }
    }
    for (int i = 0; i < n; i++) {
        s_joy = SDL_JoystickOpen(i);
        if (s_joy) return;
    }
}

void input_sdl2_init(void)
{
#ifdef PLATFORM_ANBERNIC
    s_evdev_fd = open("/dev/input/event1", O_RDONLY | O_NONBLOCK);
#endif
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) == 0) {
        SDL_JoystickEventState(SDL_ENABLE);
        open_sdl_controllers();
    }
    s_menu_req = false;
    s_mouse_grab = false;
}

void input_sdl2_shutdown(void)
{
    if (s_evdev_fd >= 0) {
        close(s_evdev_fd);
        s_evdev_fd = -1;
    }
    if (s_pad) {
        SDL_GameControllerClose(s_pad);
        s_pad = NULL;
    }
    if (s_joy) {
        SDL_JoystickClose(s_joy);
        s_joy = NULL;
    }
}

bool input_sdl2_menu_requested(void)
{
    return s_menu_req;
}

void input_sdl2_clear_menu_request(void)
{
    s_menu_req = false;
}

bool input_sdl2_mouse_grabbed(void)
{
    return s_mouse_grab;
}

static void poll_evdev(void)
{
    if (s_evdev_fd < 0) return;
    struct input_event ev;
    while (read(s_evdev_fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
        if (ev.type == EV_KEY) {
            bool pressed = (ev.value != 0);
            switch (ev.code) {
                case 304: s_btn_a = pressed; break;      /* A */
                case 305: s_btn_b = pressed; break;      /* B */
                case 306: s_btn_y = pressed; break;      /* Y */
                case 307: s_btn_x = pressed; break;      /* X */
                case 308: s_btn_l1 = pressed; break;     /* L1 */
                case 309: s_btn_r1 = pressed; break;     /* R1 */
                case 310: s_btn_sel = pressed; break;    /* SELECT */
                case 311: s_btn_start = pressed; break;  /* START */
                case 354:                                /* MENU */
                    if (pressed && !s_btn_menu) s_menu_req = true;
                    s_btn_menu = pressed;
                    break;
                default: break;
            }
            if (s_btn_sel && s_btn_start) {
                s_menu_req = true;
            }
        } else if (ev.type == EV_ABS) {
            switch (ev.code) {
                case 16: s_dpad_x = ev.value; break;
                case 17: s_dpad_y = ev.value; break;
                case 2:  s_lx = ev.value; break;
                case 3:  s_ly = ev.value; break;
                case 4:  s_rx = ev.value; break;
                case 5:  s_ry = ev.value; break;
                default: break;
            }
        }
    }
}

static void poll_sdl_pad(void)
{
    if (s_evdev_fd >= 0) return; /* Anbernic evdev takes priority */
    if (!s_pad && !s_joy) return;

    if (s_pad) {
        s_dpad_x = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) ? 1 :
                   (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) ? -1 : 0);
        s_dpad_y = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) ? 1 :
                   (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_UP) ? -1 : 0);

        s_btn_a     = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_A) != 0;
        s_btn_b     = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_B) != 0;
        s_btn_x     = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_X) != 0;
        s_btn_y     = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_Y) != 0;
        s_btn_l1    = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;
        s_btn_r1    = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;
        s_btn_sel   = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_BACK) != 0;
        s_btn_start = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_START) != 0;
        bool guide  = SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_GUIDE) != 0;
        if (guide && !s_btn_menu) s_menu_req = true;
        s_btn_menu = guide;
        if (s_btn_sel && s_btn_start) s_menu_req = true;

        int ax = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTX);
        int ay = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTY);
        s_lx = (ax * ANBERNIC_AXIS_MAX) / SDL_AXIS_MAX;
        s_ly = (ay * ANBERNIC_AXIS_MAX) / SDL_AXIS_MAX;
    } else if (s_joy) {
        int hats = SDL_JoystickNumHats(s_joy);
        if (hats > 0) {
            Uint8 h = SDL_JoystickGetHat(s_joy, 0);
            s_dpad_x = (h & SDL_HAT_RIGHT) ? 1 : ((h & SDL_HAT_LEFT) ? -1 : 0);
            s_dpad_y = (h & SDL_HAT_DOWN) ? 1 : ((h & SDL_HAT_UP) ? -1 : 0);
        }
        int nb = SDL_JoystickNumButtons(s_joy);
        s_btn_a  = (nb > 0) ? (SDL_JoystickGetButton(s_joy, 0) != 0) : false;
        s_btn_b  = (nb > 1) ? (SDL_JoystickGetButton(s_joy, 1) != 0) : false;
        s_btn_x  = (nb > 2) ? (SDL_JoystickGetButton(s_joy, 2) != 0) : false;
        s_btn_y  = (nb > 3) ? (SDL_JoystickGetButton(s_joy, 3) != 0) : false;
        s_btn_l1 = (nb > 4) ? (SDL_JoystickGetButton(s_joy, 4) != 0) : false;
        s_btn_r1 = (nb > 5) ? (SDL_JoystickGetButton(s_joy, 5) != 0) : false;
        s_btn_sel   = (nb > 6) ? (SDL_JoystickGetButton(s_joy, 6) != 0) : false;
        s_btn_start = (nb > 7) ? (SDL_JoystickGetButton(s_joy, 7) != 0) : false;
        if (s_btn_sel && s_btn_start) s_menu_req = true;
        if (SDL_JoystickNumAxes(s_joy) >= 2) {
            int ax = SDL_JoystickGetAxis(s_joy, 0);
            int ay = SDL_JoystickGetAxis(s_joy, 1);
            if (hats == 0) {
                /* Digital USB gamepad without hat (e.g. TheA500 Mini / THEGamepad): axes 0/1 are D-Pad */
                s_dpad_x = (ax > 12000) ? 1 : ((ax < -12000) ? -1 : 0);
                s_dpad_y = (ay > 12000) ? 1 : ((ay < -12000) ? -1 : 0);
                s_lx = 0;
                s_ly = 0;
            } else {
                s_lx = (ax * ANBERNIC_AXIS_MAX) / SDL_AXIS_MAX;
                s_ly = (ay * ANBERNIC_AXIS_MAX) / SDL_AXIS_MAX;
            }
        }
    }
}

/* Map SDL scancode -> Amiga rawkey (0x00..0x67), -1 if unmapped */
static int sdl_scancode_to_amiga(SDL_Scancode sc)
{
    switch (sc) {
        case SDL_SCANCODE_GRAVE:        return 0x00;
        case SDL_SCANCODE_1:            return 0x01;
        case SDL_SCANCODE_2:            return 0x02;
        case SDL_SCANCODE_3:            return 0x03;
        case SDL_SCANCODE_4:            return 0x04;
        case SDL_SCANCODE_5:            return 0x05;
        case SDL_SCANCODE_6:            return 0x06;
        case SDL_SCANCODE_7:            return 0x07;
        case SDL_SCANCODE_8:            return 0x08;
        case SDL_SCANCODE_9:            return 0x09;
        case SDL_SCANCODE_0:            return 0x0A;
        case SDL_SCANCODE_MINUS:        return 0x0B;
        case SDL_SCANCODE_EQUALS:       return 0x0C;
        case SDL_SCANCODE_BACKSLASH:    return 0x0D;
        case SDL_SCANCODE_Q:            return 0x10;
        case SDL_SCANCODE_W:            return 0x11;
        case SDL_SCANCODE_E:            return 0x12;
        case SDL_SCANCODE_R:            return 0x13;
        case SDL_SCANCODE_T:            return 0x14;
        case SDL_SCANCODE_Y:            return 0x15;
        case SDL_SCANCODE_U:            return 0x16;
        case SDL_SCANCODE_I:            return 0x17;
        case SDL_SCANCODE_O:            return 0x18;
        case SDL_SCANCODE_P:            return 0x19;
        case SDL_SCANCODE_LEFTBRACKET:  return 0x1A;
        case SDL_SCANCODE_RIGHTBRACKET: return 0x1B;
        case SDL_SCANCODE_A:            return 0x20;
        case SDL_SCANCODE_S:            return 0x21;
        case SDL_SCANCODE_D:            return 0x22;
        case SDL_SCANCODE_F:            return 0x23;
        case SDL_SCANCODE_G:            return 0x24;
        case SDL_SCANCODE_H:            return 0x25;
        case SDL_SCANCODE_J:            return 0x26;
        case SDL_SCANCODE_K:            return 0x27;
        case SDL_SCANCODE_L:            return 0x28;
        case SDL_SCANCODE_SEMICOLON:    return 0x29;
        case SDL_SCANCODE_APOSTROPHE:   return 0x2A;
        case SDL_SCANCODE_Z:            return 0x31;
        case SDL_SCANCODE_X:            return 0x32;
        case SDL_SCANCODE_C:            return 0x33;
        case SDL_SCANCODE_V:            return 0x34;
        case SDL_SCANCODE_B:            return 0x35;
        case SDL_SCANCODE_N:            return 0x36;
        case SDL_SCANCODE_M:            return 0x37;
        case SDL_SCANCODE_COMMA:        return 0x38;
        case SDL_SCANCODE_PERIOD:       return 0x39;
        case SDL_SCANCODE_SLASH:        return 0x3A;
        case SDL_SCANCODE_SPACE:        return 0x40;
        case SDL_SCANCODE_BACKSPACE:    return 0x41;
        case SDL_SCANCODE_TAB:          return 0x42;
        case SDL_SCANCODE_KP_ENTER:     return 0x43;
        case SDL_SCANCODE_RETURN:       return 0x44;
        case SDL_SCANCODE_ESCAPE:       return 0x45;
        case SDL_SCANCODE_DELETE:       return 0x46;
        case SDL_SCANCODE_UP:           return 0x4C;
        case SDL_SCANCODE_DOWN:         return 0x4D;
        case SDL_SCANCODE_RIGHT:        return 0x4E;
        case SDL_SCANCODE_LEFT:         return 0x4F;
        case SDL_SCANCODE_F1:           return 0x50;
        case SDL_SCANCODE_F2:           return 0x51;
        case SDL_SCANCODE_F3:           return 0x52;
        case SDL_SCANCODE_F4:           return 0x53;
        case SDL_SCANCODE_F5:           return 0x54;
        case SDL_SCANCODE_F6:           return 0x55;
        case SDL_SCANCODE_F7:           return 0x56;
        case SDL_SCANCODE_F8:           return 0x57;
        case SDL_SCANCODE_F9:           return 0x58;
        case SDL_SCANCODE_F10:          return 0x59;
        case SDL_SCANCODE_LSHIFT:       return 0x60;
        case SDL_SCANCODE_RSHIFT:       return 0x61;
        case SDL_SCANCODE_CAPSLOCK:     return 0x62;
        case SDL_SCANCODE_LCTRL:        return 0x63;
        case SDL_SCANCODE_LALT:         return 0x64;
        case SDL_SCANCODE_RALT:         return 0x65;
        case SDL_SCANCODE_LGUI:         return 0x66; /* Left Amiga */
        case SDL_SCANCODE_RGUI:         return 0x67; /* Right Amiga */
        default: return -1;
    }
}

void input_sdl2_poll_emu(void)
{
    poll_evdev();
    poll_sdl_pad();

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
            case SDL_QUIT:
                uae_quit();
                return;
            case SDL_JOYDEVICEADDED:
            case SDL_CONTROLLERDEVICEADDED:
                open_sdl_controllers();
                break;
            case SDL_KEYDOWN:
                if (ev.key.repeat) break;
                if (ev.key.keysym.scancode == SDL_SCANCODE_F12 ||
                    ev.key.keysym.scancode == SDL_SCANCODE_HOME) {
                    s_menu_req = true;
                    break;
                }
                if (ev.key.keysym.scancode == SDL_SCANCODE_F11) {
                    s_mouse_grab = !s_mouse_grab;
                    SDL_SetRelativeMouseMode(s_mouse_grab ? SDL_TRUE : SDL_FALSE);
                    video_sdl2_set_title(s_mouse_grab
                        ? "Amiga Emulator (SDL2) - [Souris Capturee: F11 ou Molette pour liberer]"
                        : "Amiga Emulator (SDL2) - F12: Menu | F11/Molette: Souris");
                    break;
                }
                {
                    int ak = sdl_scancode_to_amiga(ev.key.keysym.scancode);
                    if (ak >= 0) inputdevice_do_keyboard(ak, 1);
                }
                break;
            case SDL_KEYUP:
                {
                    int ak = sdl_scancode_to_amiga(ev.key.keysym.scancode);
                    if (ak >= 0) inputdevice_do_keyboard(ak, 0);
                }
                break;
            case SDL_MOUSEMOTION:
                if (s_mouse_grab) {
                    setmousestate(0, 0, ev.motion.xrel, 0);
                    setmousestate(0, 1, ev.motion.yrel, 0);
                }
                break;
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                if (ev.button.button == SDL_BUTTON_MIDDLE && ev.type == SDL_MOUSEBUTTONDOWN) {
                    s_mouse_grab = !s_mouse_grab;
                    SDL_SetRelativeMouseMode(s_mouse_grab ? SDL_TRUE : SDL_FALSE);
                    video_sdl2_set_title(s_mouse_grab
                        ? "Amiga Emulator (SDL2) - [Souris Capturee: F11 ou Molette pour liberer]"
                        : "Amiga Emulator (SDL2) - F12: Menu | F11/Molette: Souris");
                } else if (ev.button.button == SDL_BUTTON_LEFT) {
                    if (!s_mouse_grab && ev.type == SDL_MOUSEBUTTONDOWN) {
                        s_mouse_grab = true;
                        SDL_SetRelativeMouseMode(SDL_TRUE);
                        video_sdl2_set_title("Amiga Emulator (SDL2) - [Souris Capturee: F11 ou Molette pour liberer]");
                    } else if (s_mouse_grab) {
                        setmousebuttonstate(0, 0, ev.type == SDL_MOUSEBUTTONDOWN ? 1 : 0);
                    }
                } else if (ev.button.button == SDL_BUTTON_RIGHT && s_mouse_grab) {
                    setmousebuttonstate(0, 1, ev.type == SDL_MOUSEBUTTONDOWN ? 1 : 0);
                }
                break;
            default:
                break;
        }
    }

    /* PC Keyboard Arrow/RCtrl fallback for Joystick Port 2 */
    const Uint8 *ks = SDL_GetKeyboardState(NULL);
    int kb_jx = (ks[SDL_SCANCODE_RIGHT] ? 1 : 0) - (ks[SDL_SCANCODE_LEFT] ? 1 : 0);
    int kb_jy = (ks[SDL_SCANCODE_DOWN] ? 1 : 0) - (ks[SDL_SCANCODE_UP] ? 1 : 0);
    bool kb_fire = ks[SDL_SCANCODE_RCTRL] != 0;

    int jx = (s_dpad_x != 0) ? s_dpad_x : kb_jx;
    int jy = (s_dpad_y != 0) ? s_dpad_y : kb_jy;
    bool jfire = s_btn_a || s_btn_x || kb_fire;

    /* JSEM_JOYS (index 0) is mapped by UAE compatibility_mode() to Port 2 (or Port 1 if swapped) */
    int joy_port = 0;
    if (jx != s_prev_joy_x) {
        setjoystickstate(joy_port, 0, jx, 1);
        s_prev_joy_x = jx;
    }
    if (jy != s_prev_joy_y) {
        setjoystickstate(joy_port, 1, jy, 1);
        s_prev_joy_y = jy;
    }
    if (jfire != s_prev_fire) {
        setjoybuttonstate(joy_port, 0, jfire ? 1 : 0);
        s_prev_fire = jfire;
    }

    /* Analog Stick -> Amiga Mouse Emulation */
    float sens = (float)g_amiga_cfg.mouse_sensitivity * 0.28f;
    if (abs(s_lx) > ANBERNIC_DEADZONE) {
        float norm = (float)(s_lx - (s_lx > 0 ? ANBERNIC_DEADZONE : -ANBERNIC_DEADZONE)) /
                     (float)(ANBERNIC_AXIS_MAX - ANBERNIC_DEADZONE);
        s_mouse_acc_x += norm * sens * 6.0f;
    }
    if (abs(s_ly) > ANBERNIC_DEADZONE) {
        float norm = (float)(s_ly - (s_ly > 0 ? ANBERNIC_DEADZONE : -ANBERNIC_DEADZONE)) /
                     (float)(ANBERNIC_AXIS_MAX - ANBERNIC_DEADZONE);
        s_mouse_acc_y += norm * sens * 6.0f;
    }
    int dx = (int)s_mouse_acc_x;
    int dy = (int)s_mouse_acc_y;
    if (dx != 0) {
        s_mouse_acc_x -= (float)dx;
        setmousestate(0, 0, dx, 0);
    }
    if (dy != 0) {
        s_mouse_acc_y -= (float)dy;
        setmousestate(0, 1, dy, 0);
    }

    /* Mouse buttons on gamepad: L1/B = LMB, R1/Y = RMB */
    bool lmb = s_btn_l1 || s_btn_b;
    bool rmb = s_btn_r1 || s_btn_y;
    if (lmb != s_prev_lmb) {
        setmousebuttonstate(0, 0, lmb ? 1 : 0);
        s_prev_lmb = lmb;
    }
    if (rmb != s_prev_rmb) {
        setmousebuttonstate(0, 1, rmb ? 1 : 0);
        s_prev_rmb = rmb;
    }
}

static Uint32        s_last_nav_ms = 0;
static MenuNavAction s_last_held = MENU_NAV_NONE;
static bool          s_prev_a = false, s_prev_b = false, s_prev_l1 = false, s_prev_r1 = false, s_prev_menu = false;

void input_sdl2_reset_menu_state(void)
{
    s_last_nav_ms = 0;
    s_last_held = MENU_NAV_NONE;
    s_prev_a = s_btn_a;
    s_prev_b = s_btn_b;
    s_prev_l1 = s_btn_l1;
    s_prev_r1 = s_btn_r1;
    s_prev_menu = s_btn_menu;
}

MenuNavAction input_sdl2_poll_menu(void)
{
    poll_evdev();
    poll_sdl_pad();

    MenuNavAction kb_act = MENU_NAV_NONE;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) return MENU_NAV_QUIT;
        if (ev.type == SDL_KEYDOWN) {
            if (kb_act != MENU_NAV_NONE) continue;
            switch (ev.key.keysym.scancode) {
                case SDL_SCANCODE_UP:     kb_act = MENU_NAV_UP; break;
                case SDL_SCANCODE_DOWN:   kb_act = MENU_NAV_DOWN; break;
                case SDL_SCANCODE_LEFT:   kb_act = MENU_NAV_LEFT; break;
                case SDL_SCANCODE_RIGHT:  kb_act = MENU_NAV_RIGHT; break;
                case SDL_SCANCODE_RETURN:
                case SDL_SCANCODE_SPACE:  if (!ev.key.repeat) kb_act = MENU_NAV_OK; break;
                case SDL_SCANCODE_ESCAPE:
                case SDL_SCANCODE_BACKSPACE:
                case SDL_SCANCODE_F12:    if (!ev.key.repeat) kb_act = MENU_NAV_BACK; break;
                case SDL_SCANCODE_PAGEUP:
                case SDL_SCANCODE_Q:      if (!ev.key.repeat) kb_act = MENU_NAV_TAB_PREV; break;
                case SDL_SCANCODE_PAGEDOWN:
                case SDL_SCANCODE_TAB:    if (!ev.key.repeat) kb_act = MENU_NAV_TAB_NEXT; break;
                default: break;
            }
        }
    }
    if (kb_act != MENU_NAV_NONE) return kb_act;

    /* Edge-triggered buttons */
    if (s_btn_a && !s_prev_a) { s_prev_a = true; return MENU_NAV_OK; }
    s_prev_a = s_btn_a;
    if (s_btn_b && !s_prev_b) { s_prev_b = true; return MENU_NAV_BACK; }
    s_prev_b = s_btn_b;
    if (s_btn_l1 && !s_prev_l1) { s_prev_l1 = true; return MENU_NAV_TAB_PREV; }
    s_prev_l1 = s_btn_l1;
    if (s_btn_r1 && !s_prev_r1) { s_prev_r1 = true; return MENU_NAV_TAB_NEXT; }
    s_prev_r1 = s_btn_r1;
    if (s_btn_menu && !s_prev_menu) { s_prev_menu = true; return MENU_NAV_BACK; }
    s_prev_menu = s_btn_menu;

    /* Repeatable directional input (D-Pad + Analog) */
    int dx = s_dpad_x;
    int dy = s_dpad_y;
    if (dx == 0 && abs(s_lx) > 2000) dx = (s_lx > 0) ? 1 : -1;
    if (dy == 0 && abs(s_ly) > 2000) dy = (s_ly > 0) ? 1 : -1;

    MenuNavAction dir = MENU_NAV_NONE;
    if (dy < 0) dir = MENU_NAV_UP;
    else if (dy > 0) dir = MENU_NAV_DOWN;
    else if (dx < 0) dir = MENU_NAV_LEFT;
    else if (dx > 0) dir = MENU_NAV_RIGHT;

    Uint32 now = SDL_GetTicks();
    if (dir == MENU_NAV_NONE) {
        s_last_held = MENU_NAV_NONE;
        return MENU_NAV_NONE;
    }
    if (dir != s_last_held) {
        s_last_held = dir;
        s_last_nav_ms = now + 260;
        return dir;
    }
    if ((Sint32)(now - s_last_nav_ms) >= 0) {
        s_last_nav_ms = now + 90;
        return dir;
    }
    return MENU_NAV_NONE;
}
