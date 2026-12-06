/*
 * Entree clavier unifiee :
 *   - PC : evenements SDL2 (SDL_Scancode -> PS/2 Set-2)
 *   - Anbernic ARM64 : auto-detection clavier USB/Bluetooth sur /dev/input/event*
 *     + fallback SDL2 si aucun peripherique evdev clavier n'est ouvert
 */

#include "input_kbd.h"

#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define KBD_QUEUE_SIZE 64U

static Ps2KeyEvent s_queue[KBD_QUEUE_SIZE];
static uint8_t     s_qHead = 0;
static uint8_t     s_qTail = 0;
static bool        s_azerty = true;

#ifdef PLATFORM_ANBERNIC
static int         s_evdevKbdFd = -1;
static char        s_kbdDevPath[64] = "aucun (SDL2)";
static char        s_kbdOverride[64] = "";
static uint32_t    s_rescanTick = 0;
#else
static char        s_kbdDevPath[64] = "SDL2 Window";
#endif

void ps2_set_azerty(bool azerty_fr)
{
    s_azerty = azerty_fr;
}

bool ps2_is_azerty(void)
{
    return s_azerty;
}

char ps2_scancode_to_ascii(uint8_t code)
{
    static const char map[128] = {
        [0x16] = '1', [0x1E] = '2', [0x26] = '3', [0x25] = '4', [0x2E] = '5',
        [0x36] = '6', [0x3D] = '7', [0x3E] = '8', [0x46] = '9', [0x45] = '0',

        [0x1C] = 'A', [0x32] = 'B', [0x21] = 'C', [0x23] = 'D', [0x24] = 'E',
        [0x2B] = 'F', [0x34] = 'G', [0x33] = 'H', [0x43] = 'I', [0x3B] = 'J',
        [0x42] = 'K', [0x4B] = 'L', [0x3A] = 'M', [0x31] = 'N', [0x44] = 'O',
        [0x4D] = 'P', [0x15] = 'Q', [0x2D] = 'R', [0x1B] = 'S', [0x2C] = 'T',
        [0x3C] = 'U', [0x2A] = 'V', [0x1D] = 'W', [0x22] = 'X', [0x35] = 'Y',
        [0x1A] = 'Z',

        [0x29] = ' ', [0x4A] = '?', [0x49] = '.', [0x4E] = '-', [0x41] = ',',
        [0x70] = '0', [0x69] = '1', [0x72] = '2', [0x7A] = '3', [0x6B] = '4',
        [0x73] = '5', [0x74] = '6', [0x6C] = '7', [0x75] = '8', [0x7D] = '9',
    };

    return (code < sizeof(map)) ? map[code] : 0;
}

static void queue_push(uint8_t code, bool extended, bool pressed, uint8_t source)
{
    if (code == 0u) {
        return;
    }
    uint8_t next = (uint8_t)((s_qHead + 1u) % KBD_QUEUE_SIZE);
    if (next == s_qTail) {
        return;
    }
    s_queue[s_qHead].code     = code;
    s_queue[s_qHead].extended = extended;
    s_queue[s_qHead].pressed  = pressed;
    s_queue[s_qHead].source   = source;
    s_qHead = next;
}

static uint8_t apply_azerty_remap(uint8_t sc, bool ext)
{
    if (!s_azerty || ext) {
        return sc;
    }
    switch (sc) {
        case 0x15u: return 0x1Cu; /* Q <-> A */
        case 0x1Cu: return 0x15u;
        case 0x1Du: return 0x1Au; /* W <-> Z */
        case 0x1Au: return 0x1Du;
        case 0x4Cu: return 0x3Au; /* ; -> M */
        case 0x3Au: return 0x41u; /* M -> , */
        case 0x41u: return 0x49u; /* , -> . */
        case 0x49u: return 0x4Au; /* . -> / */
        default:    return sc;
    }
}

/* Conversion SDL_Scancode (USB HID) -> PS/2 Set-2 */
static bool sdl_scancode_to_set2(SDL_Scancode sc, uint8_t *code_out, bool *ext_out)
{
    *ext_out = false;
    switch (sc) {
        case SDL_SCANCODE_A: *code_out = 0x1Cu; return true;
        case SDL_SCANCODE_B: *code_out = 0x32u; return true;
        case SDL_SCANCODE_C: *code_out = 0x21u; return true;
        case SDL_SCANCODE_D: *code_out = 0x23u; return true;
        case SDL_SCANCODE_E: *code_out = 0x24u; return true;
        case SDL_SCANCODE_F: *code_out = 0x2Bu; return true;
        case SDL_SCANCODE_G: *code_out = 0x34u; return true;
        case SDL_SCANCODE_H: *code_out = 0x33u; return true;
        case SDL_SCANCODE_I: *code_out = 0x43u; return true;
        case SDL_SCANCODE_J: *code_out = 0x3Bu; return true;
        case SDL_SCANCODE_K: *code_out = 0x42u; return true;
        case SDL_SCANCODE_L: *code_out = 0x4Bu; return true;
        case SDL_SCANCODE_M: *code_out = 0x3Au; return true;
        case SDL_SCANCODE_N: *code_out = 0x31u; return true;
        case SDL_SCANCODE_O: *code_out = 0x44u; return true;
        case SDL_SCANCODE_P: *code_out = 0x4Du; return true;
        case SDL_SCANCODE_Q: *code_out = 0x15u; return true;
        case SDL_SCANCODE_R: *code_out = 0x2Du; return true;
        case SDL_SCANCODE_S: *code_out = 0x1Bu; return true;
        case SDL_SCANCODE_T: *code_out = 0x2Cu; return true;
        case SDL_SCANCODE_U: *code_out = 0x3Cu; return true;
        case SDL_SCANCODE_V: *code_out = 0x2Au; return true;
        case SDL_SCANCODE_W: *code_out = 0x1Du; return true;
        case SDL_SCANCODE_X: *code_out = 0x22u; return true;
        case SDL_SCANCODE_Y: *code_out = 0x35u; return true;
        case SDL_SCANCODE_Z: *code_out = 0x1Au; return true;

        case SDL_SCANCODE_1: *code_out = 0x16u; return true;
        case SDL_SCANCODE_2: *code_out = 0x1Eu; return true;
        case SDL_SCANCODE_3: *code_out = 0x26u; return true;
        case SDL_SCANCODE_4: *code_out = 0x25u; return true;
        case SDL_SCANCODE_5: *code_out = 0x2Eu; return true;
        case SDL_SCANCODE_6: *code_out = 0x36u; return true;
        case SDL_SCANCODE_7: *code_out = 0x3Du; return true;
        case SDL_SCANCODE_8: *code_out = 0x3Eu; return true;
        case SDL_SCANCODE_9: *code_out = 0x46u; return true;
        case SDL_SCANCODE_0: *code_out = 0x45u; return true;

        case SDL_SCANCODE_RETURN:    *code_out = 0x5Au; return true;
        case SDL_SCANCODE_ESCAPE:    *code_out = 0x76u; return true;
        case SDL_SCANCODE_BACKSPACE: *code_out = 0x66u; return true;
        case SDL_SCANCODE_TAB:       *code_out = 0x0Du; return true;
        case SDL_SCANCODE_SPACE:     *code_out = 0x29u; return true;

        case SDL_SCANCODE_MINUS:        *code_out = 0x4Eu; return true;
        case SDL_SCANCODE_EQUALS:       *code_out = 0x55u; return true;
        case SDL_SCANCODE_LEFTBRACKET:  *code_out = 0x54u; return true;
        case SDL_SCANCODE_RIGHTBRACKET: *code_out = 0x5Bu; return true;
        case SDL_SCANCODE_BACKSLASH:    *code_out = 0x5Du; return true;
        case SDL_SCANCODE_SEMICOLON:    *code_out = 0x4Cu; return true;
        case SDL_SCANCODE_APOSTROPHE:   *code_out = 0x52u; return true;
        case SDL_SCANCODE_GRAVE:        *code_out = 0x0Eu; return true;
        case SDL_SCANCODE_COMMA:        *code_out = 0x41u; return true;
        case SDL_SCANCODE_PERIOD:       *code_out = 0x49u; return true;
        case SDL_SCANCODE_SLASH:        *code_out = 0x4Au; return true;

        case SDL_SCANCODE_F1:  *code_out = 0x05u; return true;
        case SDL_SCANCODE_F2:  *code_out = 0x06u; return true;
        case SDL_SCANCODE_F3:  *code_out = 0x04u; return true;
        case SDL_SCANCODE_F4:  *code_out = 0x0Cu; return true;
        case SDL_SCANCODE_F5:  *code_out = 0x03u; return true;
        case SDL_SCANCODE_F6:  *code_out = 0x0Bu; return true;
        case SDL_SCANCODE_F7:  *code_out = 0x83u; return true;
        case SDL_SCANCODE_F8:  *code_out = 0x0Au; return true;
        case SDL_SCANCODE_F9:  *code_out = 0x01u; return true;
        case SDL_SCANCODE_F10: *code_out = 0x09u; return true;
        case SDL_SCANCODE_F11: *code_out = 0x78u; return true;
        case SDL_SCANCODE_F12: *code_out = 0x07u; return true;

        case SDL_SCANCODE_LSHIFT: *code_out = 0x12u; return true;
        case SDL_SCANCODE_RSHIFT: *code_out = 0x59u; return true;
        case SDL_SCANCODE_LCTRL:  *code_out = 0x14u; return true;
        case SDL_SCANCODE_RCTRL:  *code_out = 0x14u; *ext_out = true; return true;
        case SDL_SCANCODE_LALT:   *code_out = 0x11u; return true;
        case SDL_SCANCODE_RALT:   *code_out = 0x11u; *ext_out = true; return true;

        case SDL_SCANCODE_UP:     *code_out = 0x75u; *ext_out = true; return true;
        case SDL_SCANCODE_DOWN:   *code_out = 0x72u; *ext_out = true; return true;
        case SDL_SCANCODE_LEFT:   *code_out = 0x6Bu; *ext_out = true; return true;
        case SDL_SCANCODE_RIGHT:  *code_out = 0x74u; *ext_out = true; return true;

        case SDL_SCANCODE_KP_0: *code_out = 0x70u; return true;
        case SDL_SCANCODE_KP_1: *code_out = 0x69u; return true;
        case SDL_SCANCODE_KP_2: *code_out = 0x72u; return true;
        case SDL_SCANCODE_KP_3: *code_out = 0x7Au; return true;
        case SDL_SCANCODE_KP_4: *code_out = 0x6Bu; return true;
        case SDL_SCANCODE_KP_5: *code_out = 0x73u; return true;
        case SDL_SCANCODE_KP_6: *code_out = 0x74u; return true;
        case SDL_SCANCODE_KP_7: *code_out = 0x6Cu; return true;
        case SDL_SCANCODE_KP_8: *code_out = 0x75u; return true;
        case SDL_SCANCODE_KP_9: *code_out = 0x7Du; return true;
        case SDL_SCANCODE_KP_ENTER: *code_out = 0x5Au; *ext_out = true; return true;
        default: return false;
    }
}

void input_kbd_handle_sdl(const SDL_KeyboardEvent *kev)
{
    if (!kev || kev->repeat != 0) {
        return;
    }
#ifdef PLATFORM_ANBERNIC
    if (s_evdevKbdFd >= 0) {
        return; /* Eviter doublon si evdev clavier actif */
    }
#endif
    uint8_t code = 0u;
    bool    ext  = false;
    if (sdl_scancode_to_set2(kev->keysym.scancode, &code, &ext)) {
        code = apply_azerty_remap(code, ext);
        queue_push(code, ext, kev->type == SDL_KEYDOWN, 1u);
    }
}

#ifdef PLATFORM_ANBERNIC
#define TEST_BIT(arr, bit) (((arr)[(bit) / 8] >> ((bit) % 8)) & 1)

static bool is_evdev_keyboard(int fd)
{
    uint8_t evbits[4] = {0};
    uint8_t keybits[(KEY_MAX / 8) + 2] = {0};

    if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) < 0) {
        return false;
    }
    if (!TEST_BIT(evbits, EV_KEY)) {
        return false;
    }
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) < 0) {
        return false;
    }
    /* Exclure la manette integree */
    if (TEST_BIT(keybits, BTN_SOUTH) || TEST_BIT(keybits, BTN_GAMEPAD)) {
        return false;
    }
    return TEST_BIT(keybits, KEY_A) && TEST_BIT(keybits, KEY_SPACE) && TEST_BIT(keybits, KEY_ENTER);
}

static bool linux_key_to_set2(uint16_t code, uint8_t *sc_out, bool *ext_out)
{
    typedef struct { uint16_t key; uint8_t set2; uint8_t ext; } EvConv;
    static const EvConv tbl[] = {
        {KEY_Q,0x15,0}, {KEY_W,0x1D,0}, {KEY_E,0x24,0}, {KEY_R,0x2D,0}, {KEY_T,0x2C,0},
        {KEY_Y,0x35,0}, {KEY_U,0x3C,0}, {KEY_I,0x43,0}, {KEY_O,0x44,0}, {KEY_P,0x4D,0},
        {KEY_A,0x1C,0}, {KEY_S,0x1B,0}, {KEY_D,0x23,0}, {KEY_F,0x2B,0}, {KEY_G,0x34,0},
        {KEY_H,0x33,0}, {KEY_J,0x3B,0}, {KEY_K,0x42,0}, {KEY_L,0x4B,0},
        {KEY_Z,0x1A,0}, {KEY_X,0x22,0}, {KEY_C,0x21,0}, {KEY_V,0x2A,0}, {KEY_B,0x32,0},
        {KEY_N,0x31,0}, {KEY_M,0x3A,0},
        {KEY_1,0x16,0}, {KEY_2,0x1E,0}, {KEY_3,0x26,0}, {KEY_4,0x25,0}, {KEY_5,0x2E,0},
        {KEY_6,0x36,0}, {KEY_7,0x3D,0}, {KEY_8,0x3E,0}, {KEY_9,0x46,0}, {KEY_0,0x45,0},
        {KEY_MINUS,0x4E,0}, {KEY_EQUAL,0x55,0}, {KEY_LEFTBRACE,0x54,0}, {KEY_RIGHTBRACE,0x5B,0},
        {KEY_BACKSLASH,0x5D,0}, {KEY_SEMICOLON,0x4C,0}, {KEY_APOSTROPHE,0x52,0}, {KEY_GRAVE,0x0E,0},
        {KEY_COMMA,0x41,0}, {KEY_DOT,0x49,0}, {KEY_SLASH,0x4A,0},
        {KEY_ESC,0x76,0}, {KEY_BACKSPACE,0x66,0}, {KEY_TAB,0x0D,0}, {KEY_ENTER,0x5A,0}, {KEY_SPACE,0x29,0},
        {KEY_LEFTSHIFT,0x12,0}, {KEY_RIGHTSHIFT,0x59,0},
        {KEY_LEFTCTRL,0x14,0}, {KEY_RIGHTCTRL,0x14,1},
        {KEY_LEFTALT,0x11,0}, {KEY_RIGHTALT,0x11,1},
        {KEY_F1,0x05,0}, {KEY_F2,0x06,0}, {KEY_F3,0x04,0}, {KEY_F4,0x0C,0},
        {KEY_F5,0x03,0}, {KEY_F6,0x0B,0}, {KEY_F7,0x83,0}, {KEY_F8,0x0A,0},
        {KEY_F9,0x01,0}, {KEY_F10,0x09,0}, {KEY_F11,0x78,0}, {KEY_F12,0x07,0},
        {KEY_UP,0x75,1}, {KEY_DOWN,0x72,1}, {KEY_LEFT,0x6B,1}, {KEY_RIGHT,0x74,1},
        {KEY_KP0,0x70,0}, {KEY_KP1,0x69,0}, {KEY_KP2,0x72,0}, {KEY_KP3,0x7A,0}, {KEY_KP4,0x6B,0},
        {KEY_KP5,0x73,0}, {KEY_KP6,0x74,0}, {KEY_KP7,0x6C,0}, {KEY_KP8,0x75,0}, {KEY_KP9,0x7D,0},
    };
    for (size_t i = 0; i < sizeof(tbl) / sizeof(tbl[0]); i++) {
        if (tbl[i].key == code) {
            *sc_out  = tbl[i].set2;
            *ext_out = (tbl[i].ext != 0);
            return true;
        }
    }
    return false;
}

static void try_open_evdev_keyboard(void)
{
    if (s_evdevKbdFd >= 0) {
        return;
    }
    if (s_kbdOverride[0]) {
        int fd = open(s_kbdOverride, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) {
            s_evdevKbdFd = fd;
            snprintf(s_kbdDevPath, sizeof(s_kbdDevPath), "%s", s_kbdOverride);
            return;
        }
    }
    for (int i = 0; i < 16; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/dev/input/event%d", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            continue;
        }
        if (is_evdev_keyboard(fd)) {
            s_evdevKbdFd = fd;
            snprintf(s_kbdDevPath, sizeof(s_kbdDevPath), "%s", path);
            return;
        }
        close(fd);
    }
}
#endif

void input_kbd_set_device_override(const char *dev_path)
{
#ifdef PLATFORM_ANBERNIC
    if (dev_path) {
        snprintf(s_kbdOverride, sizeof(s_kbdOverride), "%s", dev_path);
    } else {
        s_kbdOverride[0] = '\0';
    }
#else
    (void)dev_path;
#endif
}

const char *input_kbd_device_name(void)
{
    return s_kbdDevPath;
}

void input_kbd_init(void)
{
    s_qHead = s_qTail = 0;
#ifdef PLATFORM_ANBERNIC
    try_open_evdev_keyboard();
#endif
}

void input_kbd_close(void)
{
#ifdef PLATFORM_ANBERNIC
    if (s_evdevKbdFd >= 0) {
        close(s_evdevKbdFd);
        s_evdevKbdFd = -1;
    }
#endif
}

void input_kbd_clear(void)
{
    s_qHead = s_qTail = 0;
#ifdef PLATFORM_ANBERNIC
    if (s_evdevKbdFd >= 0) {
        struct input_event ev;
        while (read(s_evdevKbdFd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
        }
    }
#endif
}

bool input_kbd_poll(Ps2KeyEvent *ev)
{
#ifdef PLATFORM_ANBERNIC
    if (s_evdevKbdFd < 0) {
        if ((++s_rescanTick & 0x3FFu) == 0u) {
            try_open_evdev_keyboard();
        }
    } else {
        struct input_event iev;
        ssize_t r;
        while ((r = read(s_evdevKbdFd, &iev, sizeof(iev))) == (ssize_t)sizeof(iev)) {
            if (iev.type == EV_KEY && (iev.value == 0 || iev.value == 1)) {
                uint8_t sc  = 0u;
                bool    ext = false;
                if (linux_key_to_set2(iev.code, &sc, &ext)) {
                    sc = apply_azerty_remap(sc, ext);
                    queue_push(sc, ext, iev.value == 1, 0u);
                }
            }
        }
    }
#endif

    if (s_qHead == s_qTail) {
        return false;
    }
    *ev = s_queue[s_qTail];
    s_qTail = (uint8_t)((s_qTail + 1u) % KBD_QUEUE_SIZE);
    return true;
}
