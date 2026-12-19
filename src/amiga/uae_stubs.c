#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "inputdevice.h"

int pause_emulation = 0;
int debugging = 0;

static int stub_init(void) { return 1; }
static void stub_close(void) {}
static int stub_acquire(unsigned int num, int flags) { (void)num; (void)flags; return 1; }
static void stub_unacquire(unsigned int num) { (void)num; }
static void stub_read(void) {}
static int stub_get_num(void) { return 1; }
static int stub_joy_num(void) { return 2; }
static const char *stub_mouse_name(unsigned int num) { (void)num; return "SDL2 Mouse"; }
static const char *stub_joy_name(unsigned int num) { return num == 0 ? "SDL2 Joy1" : "SDL2 Joy2"; }
static const char *stub_kbd_name(unsigned int num) { (void)num; return "SDL2 Keyboard"; }
static int stub_widget_num(unsigned int num) { (void)num; return 0; }
static int stub_widget_type(unsigned int num, unsigned int w, char *name, uae_u32 *flags) {
    (void)num; (void)w; (void)name; (void)flags; return IDEV_WIDGET_NONE;
}
static int stub_widget_first(unsigned int num, int type) { (void)num; (void)type; return 0; }

struct inputdevice_functions inputdevicefunc_mouse = {
    stub_init, stub_close, stub_acquire, stub_unacquire, stub_read,
    stub_get_num, stub_mouse_name, stub_widget_num, stub_widget_type, stub_widget_first
};

struct inputdevice_functions inputdevicefunc_joystick = {
    stub_init, stub_close, stub_acquire, stub_unacquire, stub_read,
    stub_joy_num, stub_joy_name, stub_widget_num, stub_widget_type, stub_widget_first
};

struct inputdevice_functions inputdevicefunc_keyboard = {
    stub_init, stub_close, stub_acquire, stub_unacquire, stub_read,
    stub_get_num, stub_kbd_name, stub_widget_num, stub_widget_type, stub_widget_first
};

void input_get_default_mouse(struct uae_input_device *uid)
{
    uid[0].eventid[ID_AXIS_OFFSET + 0][0]   = INPUTEVENT_MOUSE1_HORIZ;
    uid[0].eventid[ID_AXIS_OFFSET + 1][0]   = INPUTEVENT_MOUSE1_VERT;
    uid[0].eventid[ID_AXIS_OFFSET + 2][0]   = INPUTEVENT_MOUSE1_WHEEL;
    uid[0].eventid[ID_BUTTON_OFFSET + 0][0] = INPUTEVENT_JOY1_FIRE_BUTTON;
    uid[0].eventid[ID_BUTTON_OFFSET + 1][0] = INPUTEVENT_JOY1_2ND_BUTTON;
    uid[0].eventid[ID_BUTTON_OFFSET + 2][0] = INPUTEVENT_JOY1_3RD_BUTTON;
    uid[0].enabled = 1;
}

void input_get_default_joystick(struct uae_input_device *uid)
{
    unsigned int i, port;
    for (i = 0; i < 2; i++) {
        port = i & 1;
        uid[i].eventid[ID_AXIS_OFFSET + 0][0]   = port ? INPUTEVENT_JOY2_HORIZ : INPUTEVENT_JOY1_HORIZ;
        uid[i].eventid[ID_AXIS_OFFSET + 1][0]   = port ? INPUTEVENT_JOY2_VERT  : INPUTEVENT_JOY1_VERT;
        uid[i].eventid[ID_BUTTON_OFFSET + 0][0] = port ? INPUTEVENT_JOY2_FIRE_BUTTON : INPUTEVENT_JOY1_FIRE_BUTTON;
        uid[i].eventid[ID_BUTTON_OFFSET + 1][0] = port ? INPUTEVENT_JOY2_2ND_BUTTON  : INPUTEVENT_JOY1_2ND_BUTTON;
        uid[i].eventid[ID_BUTTON_OFFSET + 2][0] = port ? INPUTEVENT_JOY2_FIRE_BUTTON_AF : INPUTEVENT_JOY1_FIRE_BUTTON_AF;
        uid[i].enabled = 1;
    }
}

int mousehack_allowed(void) { return 0; }
void toggle_fullscreen(void) {}
void toggle_mousegrab(void) {}
void activate_debugger(void) {}
void debug(void) {}

void bsdlib_install(void) {}
void bsdlib_reset(void) {}
void scsidev_install(void) {}
void scsidev_reset(void) {}
void scsidev_start_threads(void) {}
uaecptr scsidev_startup(uaecptr resaddr) { return resaddr; }

int getcapslockstate(void) { return 0; }
void setcapslockstate(int state) { (void)state; }
void gui_romlist_changed(void) {}

void InitPicasso96(void) {}
void gfx_set_picasso_state(int state) { (void)state; }

void target_save_options(FILE *f, const struct uae_prefs *p) { (void)f; (void)p; }
int target_parse_option(struct uae_prefs *p, const char *option, const char *value) {
    (void)p; (void)option; (void)value; return 0;
}
int get_sdlgfx_type(void) { return 0; }
