#include "video_sdl2.h"
#include "input_sdl2.h"
#include "config_menu.h"
#include "amiga_config.h"

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "uae.h"
#include "xwin.h"
#include "custom.h"
#include "drawing.h"
#include "gensound.h"
#include "sounddep/sound.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AMIGA_W 720
#define AMIGA_H 284

static SDL_Window   *s_window   = NULL;
static SDL_Renderer *s_renderer = NULL;
static SDL_Texture  *s_emu_tex  = NULL;
static SDL_Texture  *s_menu_tex = NULL;
static int           s_menu_w   = 0;
static int           s_menu_h   = 0;
static uint32_t      s_fb[AMIGA_W * AMIGA_H];

int buttonstate[3] = { 0, 0, 0 };
int newmousecounters = 0;

extern int audio_sdl2_is_pacing(void);
extern int audio_sdl2_buffered_frames(void);

int graphics_setup(void)
{
    if (SDL_WasInit(SDL_INIT_VIDEO) == 0) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_AUDIO) != 0) {
            fprintf(stderr, "SDL_Init error: %s\n", SDL_GetError());
            return 0;
        }
    }

#ifdef PLATFORM_ANBERNIC
    s_window = SDL_CreateWindow("Amiga Emulator",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        640, 480, SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN_DESKTOP);
#else
    s_window = SDL_CreateWindow("Amiga Emulator (SDL2) - F12: Menu | F11/Molette: Souris",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        720, 568, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
#endif
    if (!s_window) {
        fprintf(stderr, "SDL_CreateWindow error: %s\n", SDL_GetError());
        return 0;
    }

    SDL_SetHint(SDL_HINT_RENDER_VSYNC, "0");
#ifdef PLATFORM_ANBERNIC
    s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_ACCELERATED);
    if (!s_renderer) {
        s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_SOFTWARE);
    }
#else
    s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_SOFTWARE);
#endif
    if (!s_renderer) {
        fprintf(stderr, "SDL_CreateRenderer error: %s\n", SDL_GetError());
        return 0;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_RenderSetLogicalSize(s_renderer, 720, 568);

    s_emu_tex = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING, AMIGA_W, AMIGA_H);
    memset(s_fb, 0, sizeof(s_fb));

    input_sdl2_init();
    return 1;
}

int graphics_subinit(void)
{
    curr_gfx = &currprefs.gfx_w;

    gfxvidinfo.width          = AMIGA_W;
    gfxvidinfo.height         = AMIGA_H;
    gfxvidinfo.pixbytes       = 4;
    gfxvidinfo.rowbytes       = AMIGA_W * 4;
    gfxvidinfo.bufmem         = (char *)s_fb;
    gfxvidinfo.linemem        = NULL;
    gfxvidinfo.emergmem       = NULL;
    gfxvidinfo.maxblocklines  = AMIGA_H;
    gfxvidinfo.can_double     = 0;

    alloc_colors64k(8, 8, 8, 16, 8, 0);
    return 1;
}

int graphics_init(void)
{
    return graphics_subinit();
}

void graphics_subshutdown(int final)
{
    (void)final;
}

void graphics_leave(void)
{
    input_sdl2_shutdown();
    if (s_menu_tex) { SDL_DestroyTexture(s_menu_tex); s_menu_tex = NULL; }
    if (s_emu_tex)  { SDL_DestroyTexture(s_emu_tex);  s_emu_tex = NULL; }
    if (s_renderer) { SDL_DestroyRenderer(s_renderer); s_renderer = NULL; }
    if (s_window)   { SDL_DestroyWindow(s_window);    s_window = NULL; }
    SDL_Quit();
}

void video_sdl2_set_title(const char *title)
{
    if (s_window && title) {
        SDL_SetWindowTitle(s_window, title);
    }
}

void video_sdl2_present_menu(const uint32_t *argb, int w, int h)
{
    if (!s_renderer || !argb || w <= 0 || h <= 0) return;

    if (!s_menu_tex || s_menu_w != w || s_menu_h != h) {
        if (s_menu_tex) SDL_DestroyTexture(s_menu_tex);
        s_menu_tex = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888,
                                       SDL_TEXTUREACCESS_STREAMING, w, h);
        s_menu_w = w;
        s_menu_h = h;
    }

    SDL_UpdateTexture(s_menu_tex, NULL, argb, w * 4);
    SDL_SetRenderDrawColor(s_renderer, 10, 14, 24, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderCopy(s_renderer, s_menu_tex, NULL, NULL);
    SDL_RenderPresent(s_renderer);
}

int lockscr(void)
{
    return 1;
}

void unlockscr(void)
{
}

void flush_line(int y)
{
    (void)y;
}

void flush_block(int ystart, int ystop)
{
    (void)ystart;
    (void)ystop;
}

void flush_screen(int ystart, int ystop)
{
    (void)ystart;
    (void)ystop;
    if (!s_renderer || !s_emu_tex) return;

    /* Guard: force a screen refresh at least every 4 frames even if audio is catching up */
    static int s_skip_cnt = 0;
    if (audio_sdl2_is_pacing()) {
        int buf = audio_sdl2_buffered_frames();
        if (buf >= 0 && buf < 3840 && s_skip_cnt < 4) {
            s_skip_cnt++;
            return;
        }
    }
    s_skip_cnt = 0;

    SDL_UpdateTexture(s_emu_tex, NULL, s_fb, AMIGA_W * 4);
    SDL_RenderCopy(s_renderer, s_emu_tex, NULL, NULL);
    SDL_RenderPresent(s_renderer);
}

void handle_events(void)
{
    static Uint64 s_next_frame = 0;

    input_sdl2_poll_emu();
    if (input_sdl2_menu_requested()) {
        input_sdl2_clear_menu_request();
        if (input_sdl2_mouse_grabbed()) {
            SDL_SetRelativeMouseMode(SDL_FALSE);
        }
        pause_sound();
        config_menu_run(true);
        input_sdl2_clear_menu_request();
        resume_sound();
        s_next_frame = 0;
        if (input_sdl2_mouse_grabbed()) {
            SDL_SetRelativeMouseMode(SDL_TRUE);
        }
        return;
    }

    if (audio_sdl2_is_pacing()) {
        s_next_frame = 0;
        return;
    }

    Uint64 freq = SDL_GetPerformanceFrequency();
    double hz = currprefs.ntscmode ? 60.0 : 50.0;
    Uint64 frame_ticks = (Uint64)((double)freq / hz);
    Uint64 now = SDL_GetPerformanceCounter();
    if (s_next_frame == 0 || now > s_next_frame + frame_ticks * 4) {
        s_next_frame = now + frame_ticks;
    } else {
        if (now < s_next_frame) {
            Uint64 rem_ms = ((s_next_frame - now) * 1000) / freq;
            if (rem_ms > 1) {
                SDL_Delay((Uint32)(rem_ms - 1));
            }
            while (SDL_GetPerformanceCounter() < s_next_frame) {
                /* Fine spin */
            }
        }
        s_next_frame += frame_ticks;
    }
}

void setup_brkhandler(void)
{
}

int debuggable(void)
{
    return 0;
}

int needmousehack(void)
{
    return 0;
}

void togglemouse(void)
{
}

void LED(int on)
{
    (void)on;
}
