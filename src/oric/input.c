/*
 * Gestion manette Anbernic RG40XX H (/dev/input/event1)
 * + SDL2 GameController & Joystick generique (PC, ex: Retro Games LTD THEGamepad 1c59:0026)
 */

#include "input.h"

#include <SDL2/SDL.h>
#include <fcntl.h>
#include <linux/input.h>
#include <string.h>
#include <unistd.h>

#define ANALOG_THRESHOLD 1500
#define SDL_AXIS_THRESH  12000

static int  s_evdevFd = -1;
static bool s_buttons[INPUT_MAX];

static int s_dpadX  = 0;
static int s_dpadY  = 0;
static int s_leftX  = 0;
static int s_leftY  = 0;
static int s_rightX = 0;
static int s_rightY = 0;

static SDL_GameController *s_sdlPad = NULL;
static SDL_Joystick       *s_sdlJoy = NULL;

static void open_sdl_gamepad(void)
{
    if (s_sdlPad || s_sdlJoy) {
        return;
    }
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            s_sdlPad = SDL_GameControllerOpen(i);
            if (s_sdlPad) {
                SDL_Log("Manette GameController ouverte: %s", SDL_GameControllerName(s_sdlPad));
                return;
            }
        }
    }
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        s_sdlJoy = SDL_JoystickOpen(i);
        if (s_sdlJoy) {
            SDL_Log("Manette Joystick ouverte: %s (axes=%d boutons=%d hats=%d)",
                    SDL_JoystickName(s_sdlJoy),
                    SDL_JoystickNumAxes(s_sdlJoy),
                    SDL_JoystickNumButtons(s_sdlJoy),
                    SDL_JoystickNumHats(s_sdlJoy));
            return;
        }
    }
}

bool input_init(void)
{
    memset(s_buttons, 0, sizeof(s_buttons));
    s_dpadX = s_dpadY = 0;
    s_leftX = s_leftY = 0;
    s_rightX = s_rightY = 0;

#ifdef PLATFORM_ANBERNIC
    s_evdevFd = open("/dev/input/event1", O_RDONLY | O_NONBLOCK);
    if (s_evdevFd >= 0) {
        return true;
    }
#endif

    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) == 0) {
        SDL_JoystickEventState(SDL_ENABLE);
        open_sdl_gamepad();
    }
    return (s_evdevFd >= 0) || (s_sdlPad != NULL) || (s_sdlJoy != NULL);
}

void input_close(void)
{
    if (s_evdevFd >= 0) {
        close(s_evdevFd);
        s_evdevFd = -1;
    }
    if (s_sdlPad) {
        SDL_GameControllerClose(s_sdlPad);
        s_sdlPad = NULL;
    }
    if (s_sdlJoy) {
        SDL_JoystickClose(s_sdlJoy);
        s_sdlJoy = NULL;
    }
}

bool input_is_ready(void)
{
    return (s_evdevFd >= 0) || (s_sdlPad != NULL) || (s_sdlJoy != NULL);
}

void input_update(void)
{
    if (s_evdevFd >= 0) {
        struct input_event ev;
        while (read(s_evdevFd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_KEY) {
                bool pressed = (ev.value != 0);
                switch (ev.code) {
                    case 304: s_buttons[INPUT_A]      = pressed; break;
                    case 305: s_buttons[INPUT_B]      = pressed; break;
                    case 306: s_buttons[INPUT_Y]      = pressed; break;
                    case 307: s_buttons[INPUT_X]      = pressed; break;
                    case 308: s_buttons[INPUT_L1]     = pressed; break;
                    case 309: s_buttons[INPUT_R1]     = pressed; break;
                    case 314: s_buttons[INPUT_L2]     = pressed; break;
                    case 315: s_buttons[INPUT_R2]     = pressed; break;
                    case 310: s_buttons[INPUT_SELECT] = pressed; break;
                    case 311: s_buttons[INPUT_START]  = pressed; break;
                    case 354: s_buttons[INPUT_MENU]   = pressed; break;
                    default: break;
                }
            } else if (ev.type == EV_ABS) {
                switch (ev.code) {
                    case 16: s_dpadX  = ev.value; break;
                    case 17: s_dpadY  = ev.value; break;
                    case 2:  s_leftX  = ev.value; break;
                    case 3:  s_leftY  = ev.value; break;
                    case 4:  s_rightX = ev.value; break;
                    case 5:  s_rightY = ev.value; break;
                    default: break;
                }
            }
        }
        return;
    }

    if (!s_sdlPad && !s_sdlJoy) {
        if (SDL_NumJoysticks() > 0) {
            open_sdl_gamepad();
        }
    }

    if (s_sdlPad) {
        SDL_GameControllerUpdate();
        if (!SDL_GameControllerGetAttached(s_sdlPad)) {
            SDL_GameControllerClose(s_sdlPad);
            s_sdlPad = NULL;
            return;
        }
        s_buttons[INPUT_A]      = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_A) != 0;
        s_buttons[INPUT_B]      = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_B) != 0;
        s_buttons[INPUT_X]      = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_X) != 0;
        s_buttons[INPUT_Y]      = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_Y) != 0;
        s_buttons[INPUT_L1]     = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;
        s_buttons[INPUT_R1]     = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;
        s_buttons[INPUT_SELECT] = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_BACK) != 0;
        s_buttons[INPUT_START]  = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_START) != 0;
        s_buttons[INPUT_MENU]   = (SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_GUIDE) != 0) ||
                                  (s_buttons[INPUT_SELECT] && s_buttons[INPUT_START]);
        s_buttons[INPUT_L2]     = SDL_GameControllerGetAxis(s_sdlPad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8000;
        s_buttons[INPUT_R2]     = SDL_GameControllerGetAxis(s_sdlPad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8000;

        int up    = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_DPAD_UP);
        int down  = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        int left  = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        int right = SDL_GameControllerGetButton(s_sdlPad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        s_dpadX = right - left;
        s_dpadY = down - up;
        s_leftX = SDL_GameControllerGetAxis(s_sdlPad, SDL_CONTROLLER_AXIS_LEFTX) / 8;
        s_leftY = SDL_GameControllerGetAxis(s_sdlPad, SDL_CONTROLLER_AXIS_LEFTY) / 8;
        return;
    }

    if (s_sdlJoy) {
        SDL_JoystickUpdate();
        if (!SDL_JoystickGetAttached(s_sdlJoy)) {
            SDL_JoystickClose(s_sdlJoy);
            s_sdlJoy = NULL;
            return;
        }
        int nb = SDL_JoystickNumButtons(s_sdlJoy);
        s_buttons[INPUT_A]      = (nb > 0) ? (SDL_JoystickGetButton(s_sdlJoy, 0) != 0) : false;
        s_buttons[INPUT_B]      = (nb > 1) ? (SDL_JoystickGetButton(s_sdlJoy, 1) != 0) : false;
        s_buttons[INPUT_X]      = (nb > 2) ? (SDL_JoystickGetButton(s_sdlJoy, 2) != 0) : false;
        s_buttons[INPUT_Y]      = (nb > 3) ? (SDL_JoystickGetButton(s_sdlJoy, 3) != 0) : false;
        s_buttons[INPUT_L1]     = (nb > 4) ? (SDL_JoystickGetButton(s_sdlJoy, 4) != 0) : false;
        s_buttons[INPUT_R1]     = (nb > 5) ? (SDL_JoystickGetButton(s_sdlJoy, 5) != 0) : false;
        s_buttons[INPUT_SELECT] = (nb > 6) ? (SDL_JoystickGetButton(s_sdlJoy, 6) != 0) : false;
        s_buttons[INPUT_START]  = (nb > 7) ? (SDL_JoystickGetButton(s_sdlJoy, 7) != 0) : false;
        s_buttons[INPUT_L2]     = (nb > 8) ? (SDL_JoystickGetButton(s_sdlJoy, 8) != 0) : false;
        s_buttons[INPUT_R2]     = (nb > 9) ? (SDL_JoystickGetButton(s_sdlJoy, 9) != 0) : false;
        s_buttons[INPUT_MENU]   = ((nb > 10) && (SDL_JoystickGetButton(s_sdlJoy, 10) != 0)) ||
                                  (s_buttons[INPUT_SELECT] && s_buttons[INPUT_START]);

        s_dpadX = 0;
        s_dpadY = 0;
        if (SDL_JoystickNumHats(s_sdlJoy) > 0) {
            Uint8 hat = SDL_JoystickGetHat(s_sdlJoy, 0);
            if (hat & SDL_HAT_LEFT)  s_dpadX = -1;
            if (hat & SDL_HAT_RIGHT) s_dpadX =  1;
            if (hat & SDL_HAT_UP)    s_dpadY = -1;
            if (hat & SDL_HAT_DOWN)  s_dpadY =  1;
        }
        int na = SDL_JoystickNumAxes(s_sdlJoy);
        s_leftX = (na > 0) ? (SDL_JoystickGetAxis(s_sdlJoy, 0) / 8) : 0;
        s_leftY = (na > 1) ? (SDL_JoystickGetAxis(s_sdlJoy, 1) / 8) : 0;
        if (s_leftX > -SDL_AXIS_THRESH / 8 && s_leftX < SDL_AXIS_THRESH / 8) s_leftX = 0;
        if (s_leftY > -SDL_AXIS_THRESH / 8 && s_leftY < SDL_AXIS_THRESH / 8) s_leftY = 0;
    }
}

bool input_down(InputButton b)
{
    if (b >= INPUT_MAX) return false;
    return s_buttons[b];
}

int input_dpad_x(void)  { return s_dpadX; }
int input_dpad_y(void)  { return s_dpadY; }
int input_left_x(void)  { return s_leftX; }
int input_left_y(void)  { return s_leftY; }
int input_right_x(void) { return s_rightX; }
int input_right_y(void) { return s_rightY; }

uint32_t input_pad_state_mask(void)
{
    uint32_t mask = 0u;

    if ((s_dpadY < 0) || (s_leftY < -ANALOG_THRESHOLD)) mask |= PAD_BIT_UP;
    if ((s_dpadY > 0) || (s_leftY >  ANALOG_THRESHOLD)) mask |= PAD_BIT_DOWN;
    if ((s_dpadX < 0) || (s_leftX < -ANALOG_THRESHOLD)) mask |= PAD_BIT_LEFT;
    if ((s_dpadX > 0) || (s_leftX >  ANALOG_THRESHOLD)) mask |= PAD_BIT_RIGHT;

    if (s_buttons[INPUT_A])      mask |= PAD_BIT_A;
    if (s_buttons[INPUT_B])      mask |= PAD_BIT_B;
    if (s_buttons[INPUT_X])      mask |= PAD_BIT_X;
    if (s_buttons[INPUT_Y])      mask |= PAD_BIT_Y;
    if (s_buttons[INPUT_L1])     mask |= PAD_BIT_L1;
    if (s_buttons[INPUT_R1])     mask |= PAD_BIT_R1;
    if (s_buttons[INPUT_L2])     mask |= PAD_BIT_L2;
    if (s_buttons[INPUT_R2])     mask |= PAD_BIT_R2;
    if (s_buttons[INPUT_SELECT]) mask |= PAD_BIT_SELECT;
    if (s_buttons[INPUT_START])  mask |= PAD_BIT_START;
    if (s_buttons[INPUT_MENU])   mask |= PAD_BIT_MENU;

    return mask;
}
