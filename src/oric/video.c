/*
 * Interface video SDL2 + ULA Oric Atmos (PC & Anbernic)
 */

#include "video.h"
#include "config.h"
#include "ula.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

#define WIN_WIDTH   640
#define WIN_HEIGHT  480

static SDL_Window   *s_window   = NULL;
static SDL_Renderer *s_renderer = NULL;
static SDL_Texture  *s_texture  = NULL;
static uint32_t      s_framebuffer[ORIC_SCREEN_WIDTH * ORIC_SCREEN_HEIGHT];
static Ula           s_ula;

void monitorEnable(bool enable)
{
    ula_monitor(&s_ula, enable);
}

uint8_t videoGetPattr(void)
{
    return s_ula.enMonitor ? s_ula.pattrSave : s_ula.pattr;
}

void videoSetMode(uint8_t hires)
{
    uint8_t mode = hires ? PATTR_HIRES : 0u;
    if (s_ula.enMonitor) {
        s_ula.pattrSave = mode;
    } else {
        s_ula.pattr = mode;
    }
}

void videoSetPalette(uint8_t palette)
{
    ula_set_palette(&s_ula, palette);
}

uint8_t videoGetPalette(void)
{
    return s_ula.palette;
}

void videoInit(void)
{
    ula_init(&s_ula);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL_Init error: %s\n", SDL_GetError());
        return;
    }

    s_window = SDL_CreateWindow(
        "Oric Atmos Emulator",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        WIN_WIDTH,
        WIN_HEIGHT,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!s_window) {
        fprintf(stderr, "SDL_CreateWindow error: %s\n", SDL_GetError());
        return;
    }

    s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_ACCELERATED);
    if (!s_renderer) {
        s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!s_renderer) {
        fprintf(stderr, "SDL_CreateRenderer error: %s\n", SDL_GetError());
        return;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");

    s_texture = SDL_CreateTexture(
        s_renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        ORIC_SCREEN_WIDTH,
        ORIC_SCREEN_HEIGHT);

    memset(s_framebuffer, 0, sizeof(s_framebuffer));
}

void video_display(void)
{
    if (!s_renderer || !s_texture) {
        return;
    }

    for (uint16_t y = 0; y < ORIC_SCREEN_HEIGHT; y++) {
        ula_scanline_argb(&s_ula, y, s_framebuffer + (size_t)y * ORIC_SCREEN_WIDTH);
    }
    ula_endframe(&s_ula);

    SDL_UpdateTexture(s_texture, NULL, s_framebuffer, ORIC_SCREEN_WIDTH * (int)sizeof(uint32_t));

    int out_w = WIN_WIDTH;
    int out_h = WIN_HEIGHT;
    SDL_GetRendererOutputSize(s_renderer, &out_w, &out_h);

    /* Mise a l'echelle entiere exacte (ex: 2x -> 480x448 dans 640x480) pour eviter
     * les caracteres d'epaisseur inegale dus au zoom non-entier */
    int scale_x = out_w / (int)ORIC_SCREEN_WIDTH;
    int scale_y = out_h / (int)ORIC_SCREEN_HEIGHT;
    int scale   = (scale_x < scale_y) ? scale_x : scale_y;
    if (scale < 1) {
        scale = 1;
    }

    int dst_w = (int)ORIC_SCREEN_WIDTH * scale;
    int dst_h = (int)ORIC_SCREEN_HEIGHT * scale;
    SDL_Rect dstRect = {
        (out_w - dst_w) / 2,
        (out_h - dst_h) / 2,
        dst_w,
        dst_h
    };

    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderCopy(s_renderer, s_texture, NULL, &dstRect);
    SDL_RenderPresent(s_renderer);
}

void video_shutdown(void)
{
    if (s_texture) {
        SDL_DestroyTexture(s_texture);
        s_texture = NULL;
    }
    if (s_renderer) {
        SDL_DestroyRenderer(s_renderer);
        s_renderer = NULL;
    }
    if (s_window) {
        SDL_DestroyWindow(s_window);
        s_window = NULL;
    }
    SDL_Quit();
}
