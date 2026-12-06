/*
 * Couche HAL POSIX/Linux/SDL2 pour Oric Atmos (PC & Anbernic ARM64)
 */

#include "arduino_hal.h"
#include "board_hw.h"
#include "input.h"
#include "input_kbd.h"
#include "video.h"

#include <SDL2/SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

/* --------------------------------------------------------------------------
 * Etat global plateforme / boucle UI
 * -------------------------------------------------------------------------- */
static volatile bool s_quitRequested = false;
static uint32_t      s_lastFrameUs   = 0;

bool platform_should_quit(void)
{
    return s_quitRequested;
}

void platform_request_quit(void)
{
    s_quitRequested = true;
}

/* --------------------------------------------------------------------------
 * Timing (horloge monotone POSIX)
 * -------------------------------------------------------------------------- */
absolute_time_t get_absolute_time(void)
{
    absolute_time_t t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t;
}

absolute_time_t delayed_by_us(absolute_time_t t, int64_t us)
{
    t.tv_nsec += (long)((us % 1000000LL) * 1000LL);
    t.tv_sec  += (time_t)(us / 1000000LL);
    while (t.tv_nsec >= 1000000000L) {
        t.tv_nsec -= 1000000000L;
        t.tv_sec++;
    }
    return t;
}

int64_t to_us_since_boot(absolute_time_t t)
{
    return ((int64_t)t.tv_sec * 1000000LL) + (t.tv_nsec / 1000LL);
}

bool time_reached(absolute_time_t t)
{
    return to_us_since_boot(get_absolute_time()) >= to_us_since_boot(t);
}

void busy_wait_until(absolute_time_t t)
{
    int64_t target = to_us_since_boot(t);
    int64_t now    = to_us_since_boot(get_absolute_time());
    if (target - now > 1500LL) {
        struct timespec req;
        int64_t sleep_us = (target - now) - 800LL;
        req.tv_sec  = (time_t)(sleep_us / 1000000LL);
        req.tv_nsec = (long)((sleep_us % 1000000LL) * 1000LL);
        nanosleep(&req, NULL);
    }
    while (!time_reached(t)) {
        /* attente fine */
    }
}

uint32_t time_us_32(void)
{
    return (uint32_t)to_us_since_boot(get_absolute_time());
}

void sleep_ms(uint32_t ms)
{
    SDL_Delay(ms);
}

void platform_ui_tick(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            s_quitRequested = true;
        } else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
            input_kbd_handle_sdl(&e.key);
        }
    }

    input_update();

    uint32_t now = time_us_32();
    if ((uint32_t)(now - s_lastFrameUs) >= 20000u) {
        s_lastFrameUs = now;
        video_display();
    }
    SDL_Delay(2);
}

/* --------------------------------------------------------------------------
 * Memoire RAM 4 Mo pour snapshots RAM (remplace PSRAM RP2350)
 * -------------------------------------------------------------------------- */
#define HOST_PSRAM_SIZE (4U * 1024U * 1024U)
static uint8_t s_hostPsram[HOST_PSRAM_SIZE];

uint8_t *board_psram_base(void)
{
    return s_hostPsram;
}

uint32_t board_psram_size(void)
{
    return HOST_PSRAM_SIZE;
}

bool board_psram_quick_test(void)
{
    return true;
}

void board_psram_read(uint32_t offset, uint8_t *dst, size_t len)
{
    if (!dst || offset >= HOST_PSRAM_SIZE) {
        return;
    }
    if (offset + len > HOST_PSRAM_SIZE) {
        len = HOST_PSRAM_SIZE - offset;
    }
    memcpy(dst, &s_hostPsram[offset], len);
}

void board_psram_write(uint32_t offset, const uint8_t *src, size_t len)
{
    if (!src || offset >= HOST_PSRAM_SIZE) {
        return;
    }
    if (offset + len > HOST_PSRAM_SIZE) {
        len = HOST_PSRAM_SIZE - offset;
    }
    memcpy(&s_hostPsram[offset], src, len);
}

/* --------------------------------------------------------------------------
 * Stockage fichiers POSIX (repertoire courant)
 * -------------------------------------------------------------------------- */
static FILE    *s_tapeFile = NULL;
static uint32_t s_tapeSize = 0;

bool hal_sd_init(void)
{
    return true;
}

bool hal_sd_is_ready(void)
{
    return true;
}

static int cmp_names(const void *a, const void *b)
{
    return strcasecmp((const char *)a, (const char *)b);
}

int hal_sd_list_files(const char *ext,
                      char names[][SD_MAX_FILENAME_LEN],
                      size_t max_files,
                      bool strip_ext)
{
    DIR *dir = opendir(".");
    if (!dir) {
        return -1;
    }

    size_t ext_len = ext ? strlen(ext) : 0u;
    size_t count   = 0u;
    struct dirent *ent;

    while ((ent = readdir(dir)) != NULL && count < max_files) {
        const char *name = ent->d_name;
        if (name[0] == '.') {
            continue;
        }
        size_t len = strlen(name);
        if (ext_len > 0u) {
            if (len <= ext_len) {
                continue;
            }
            if (strcasecmp(name + len - ext_len, ext) != 0) {
                continue;
            }
        }
        size_t copy_len = strip_ext ? (len - ext_len) : len;
        if (copy_len >= SD_MAX_FILENAME_LEN) {
            copy_len = SD_MAX_FILENAME_LEN - 1u;
        }
        memcpy(names[count], name, copy_len);
        names[count][copy_len] = '\0';
        count++;
    }
    closedir(dir);

    if (count > 1u) {
        qsort(names, count, SD_MAX_FILENAME_LEN, cmp_names);
    }
    return (int)count;
}

int hal_sd_read_file(const char *filename, uint8_t *buf, size_t max_size, size_t *bytes_read)
{
    if (!filename || !buf) {
        return -1;
    }
    FILE *f = fopen(filename, "rb");
    if (!f) {
        return -1;
    }
    size_t n = fread(buf, 1u, max_size, f);
    fclose(f);
    if (bytes_read) {
        *bytes_read = n;
    }
    return 0;
}

int hal_sd_write_file(const char *filename, const uint8_t *buf, size_t size)
{
    if (!filename || !buf) {
        return -1;
    }
    FILE *f = fopen(filename, "wb");
    if (!f) {
        return -1;
    }
    size_t n = fwrite(buf, 1u, size, f);
    fclose(f);
    return (int)n;
}

int hal_sd_save_snap(const char *filename,
                     const uint8_t *hdr, size_t hdr_size,
                     const uint8_t *ram, size_t ram_size)
{
    FILE *f = fopen(filename, "wb");
    if (!f) {
        return -1;
    }
    size_t w1 = fwrite(hdr, 1u, hdr_size, f);
    size_t w2 = fwrite(ram, 1u, ram_size, f);
    fclose(f);
    return (w1 == hdr_size && w2 == ram_size) ? 0 : -1;
}

int hal_sd_load_snap(const char *filename,
                     uint8_t *hdr, size_t hdr_size,
                     uint8_t *ram, size_t ram_size)
{
    FILE *f = fopen(filename, "rb");
    if (!f) {
        return -1;
    }
    size_t r1 = fread(hdr, 1u, hdr_size, f);
    size_t r2 = fread(ram, 1u, ram_size, f);
    fclose(f);
    return (r1 == hdr_size && r2 == ram_size) ? 0 : -1;
}

HalFileHandle hal_file_open_write(const char *filename)
{
    return (HalFileHandle)fopen(filename, "wb");
}

bool hal_file_write(HalFileHandle h, const uint8_t *data, size_t len)
{
    if (!h) {
        return false;
    }
    return fwrite(data, 1u, len, (FILE *)h) == len;
}

void hal_file_close(HalFileHandle h)
{
    if (h) {
        fclose((FILE *)h);
    }
}

HalFileHandle hal_file_open_read(const char *filename, uint32_t *size_out)
{
    FILE *f = fopen(filename, "rb");
    if (!f) {
        if (size_out) *size_out = 0u;
        return NULL;
    }
    if (size_out) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        *size_out = (sz > 0) ? (uint32_t)sz : 0u;
    }
    return (HalFileHandle)f;
}

size_t hal_file_read(HalFileHandle h, uint8_t *data, size_t len)
{
    if (!h) {
        return 0u;
    }
    return fread(data, 1u, len, (FILE *)h);
}

void hal_file_close_read(HalFileHandle h)
{
    if (h) {
        fclose((FILE *)h);
    }
}

bool hal_tape_open(const char *filename)
{
    hal_tape_close();
    FILE *f = fopen(filename, "rb");
    if (!f) {
        return false;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(f);
        return false;
    }
    s_tapeFile = f;
    s_tapeSize = (uint32_t)sz;
    return true;
}

void hal_tape_close(void)
{
    if (s_tapeFile) {
        fclose(s_tapeFile);
        s_tapeFile = NULL;
    }
    s_tapeSize = 0u;
}

bool hal_tape_is_open(void)
{
    return s_tapeFile != NULL;
}

uint32_t hal_tape_size(void)
{
    return s_tapeSize;
}

uint32_t hal_tape_tell(void)
{
    if (!s_tapeFile) {
        return 0u;
    }
    long pos = ftell(s_tapeFile);
    return (pos > 0) ? (uint32_t)pos : 0u;
}

bool hal_tape_seek(uint32_t pos)
{
    if (!s_tapeFile) {
        return false;
    }
    return fseek(s_tapeFile, (long)pos, SEEK_SET) == 0;
}

bool hal_tape_read_byte(uint8_t *out)
{
    if (!s_tapeFile || !out) {
        return false;
    }
    return fread(out, 1u, 1u, s_tapeFile) == 1u;
}

/* --------------------------------------------------------------------------
 * Stubs I2C / LED
 * -------------------------------------------------------------------------- */
void hal_i2c_init(void) {}
bool hal_i2c_probe(uint8_t addr) { (void)addr; return false; }
bool hal_i2c_write_reg(uint8_t addr, uint8_t reg, const uint8_t *buf, uint8_t len)
{
    (void)addr; (void)reg; (void)buf; (void)len; return false;
}
int hal_i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
    (void)addr; (void)reg; (void)buf; (void)len; return -1;
}
void hal_led_set(bool on) { (void)on; }
