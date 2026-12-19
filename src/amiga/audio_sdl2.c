#include "amiga_config.h"

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "memory.h"
#include "events.h"
#include "custom.h"
#include "newcpu.h"
#include "gensound.h"
#include "sounddep/sound.h"
#include "uae.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

#define RING_FRAMES   32768U  /* Power of 2 (~743 ms at 44100 Hz) */
#define RING_MASK     (RING_FRAMES - 1U)
#define TARGET_FRAMES 4608U   /* ~104 ms target cushion ahead of audio callback */

int sound_fd = -1;
uae_u16 sndbuffer[4096];
uae_u16 *sndbufpt = sndbuffer;
uae_u16 *sndbuf_base = sndbuffer;
int sndbufsize = 1024; /* 256 stereo 16-bit frames (~5.8 ms) */

static SDL_AudioDeviceID s_dev = 0;
static SDL_AudioSpec     s_spec;
static int               s_have_sound = 0;
static volatile int      s_paused = 0;

/* Frame-exact SPSC ring buffer + semaphore pacer */
static int16_t           s_ring[RING_FRAMES * 2U];
static uint32_t          s_rpos = 0;
static uint32_t          s_wpos = 0;
static SDL_sem          *s_pace_sem = NULL;
static uint32_t          s_underruns = 0;
static int16_t           s_last_l = 0, s_last_r = 0;

static void audio_callback(void *userdata, Uint8 *stream, int len)
{
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int frames_needed = len / 4;
    int vol = (g_amiga_cfg.audio_mute || g_amiga_cfg.audio_volume <= 0) ? 0 : g_amiga_cfg.audio_volume;

    if (s_paused) {
        memset(stream, 0, (size_t)len);
        return;
    }

    uint32_t r = __atomic_load_n(&s_rpos, __ATOMIC_RELAXED);
    uint32_t w = __atomic_load_n(&s_wpos, __ATOMIC_ACQUIRE);
    uint32_t avail = w - r;
    int to_copy = ((uint32_t)frames_needed <= avail) ? frames_needed : (int)avail;

    for (int i = 0; i < to_copy; i++) {
        uint32_t idx = (r & RING_MASK) * 2U;
        int16_t l = s_ring[idx];
        int16_t r_ch = s_ring[idx + 1U];
        s_last_l = l;
        s_last_r = r_ch;
        r++;
        if (vol == 0) {
            out[i * 2] = 0;
            out[i * 2 + 1] = 0;
        } else if (vol < 100) {
            out[i * 2]     = (int16_t)(((int32_t)l * vol) / 100);
            out[i * 2 + 1] = (int16_t)(((int32_t)r_ch * vol) / 100);
        } else {
            out[i * 2]     = l;
            out[i * 2 + 1] = r_ch;
        }
    }

    if (to_copy < frames_needed) {
        s_underruns++;
        for (int i = to_copy; i < frames_needed; i++) {
            s_last_l = (int16_t)((s_last_l * 63) / 64);
            s_last_r = (int16_t)((s_last_r * 63) / 64);
            out[i * 2]     = (vol == 0) ? 0 : (int16_t)(((int32_t)s_last_l * vol) / 100);
            out[i * 2 + 1] = (vol == 0) ? 0 : (int16_t)(((int32_t)s_last_r * vol) / 100);
        }
    }

    __atomic_store_n(&s_rpos, r, __ATOMIC_RELEASE);

    /* Wake emulator whenever ring cushion drops at or below TARGET_FRAMES */
    if (s_pace_sem && (w - r) <= TARGET_FRAMES) {
        SDL_SemPost(s_pace_sem);
    }
}

int audio_sdl2_is_pacing(void)
{
    return (s_have_sound && s_dev != 0 && !s_paused && !g_amiga_cfg.audio_mute && currprefs.produce_sound > 1);
}

int audio_sdl2_buffered_frames(void)
{
    if (!s_have_sound || s_dev == 0 || s_paused) return -1;
    uint32_t w = __atomic_load_n(&s_wpos, __ATOMIC_RELAXED);
    uint32_t r = __atomic_load_n(&s_rpos, __ATOMIC_ACQUIRE);
    return (int)(w - r);
}

void finish_sound_buffer(void)
{
    if (!s_have_sound || s_dev == 0 || s_paused) {
        sndbufpt = sndbuf_base = sndbuffer;
        return;
    }

    int bytes = (int)((char *)sndbufpt - (char *)sndbuf_base);
    int frames = bytes / 4;
    if (frames > 0) {
        const int16_t *src = (const int16_t *)sndbuf_base;
        uint32_t w = __atomic_load_n(&s_wpos, __ATOMIC_RELAXED);
        uint32_t r = __atomic_load_n(&s_rpos, __ATOMIC_ACQUIRE);

        /* Pace emulator to exact sound card clock when cushion exceeds TARGET_FRAMES */
        int timeouts = 0;
        while (!s_paused && !quit_program && (w - r) > TARGET_FRAMES) {
            if (s_pace_sem) {
                if (SDL_SemWaitTimeout(s_pace_sem, 20) == SDL_MUTEX_TIMEDOUT) {
                    if (++timeouts == 10) {
                        fprintf(stderr, "[AUDIO_DBG] pace_sem timeout x10! buf=%u\n", w - r);
                    }
                }
            } else {
                SDL_Delay(2);
            }
            r = __atomic_load_n(&s_rpos, __ATOMIC_ACQUIRE);
        }

        uint32_t free_space = RING_FRAMES - (w - r);
        if ((uint32_t)frames > free_space) {
            frames = (int)free_space;
        }
        for (int i = 0; i < frames; i++) {
            uint32_t idx = ((w + (uint32_t)i) & RING_MASK) * 2U;
            s_ring[idx]      = src[i * 2];
            s_ring[idx + 1U] = src[i * 2 + 1];
        }
        __atomic_store_n(&s_wpos, w + (uint32_t)frames, __ATOMIC_RELEASE);

        if (getenv("AMIGA_AUDIO_DEBUG")) {
            static uint32_t dbg_cnt = 0;
            if ((++dbg_cnt % 86U) == 0) {
                fprintf(stderr, "[AUDIO_DBG] buf=%u pushed=%u underruns=%u freq=%d samples=%d\n",
                        (w + (uint32_t)frames) - r, w + (uint32_t)frames,
                        s_underruns, s_spec.freq, s_spec.samples);
            }
        }
    }
    sndbufpt = sndbuf_base = sndbuffer;
}

static void reset_ring(void)
{
    __atomic_store_n(&s_rpos, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_wpos, 0, __ATOMIC_RELEASE);
    s_underruns = 0;
    s_last_l = 0;
    s_last_r = 0;
    if (s_pace_sem) SDL_DestroySemaphore(s_pace_sem);
    s_pace_sem = SDL_CreateSemaphore(0);
}

int setup_sound(void)
{
    sound_available = 1;
    return 1;
}

int init_sound(void)
{
    if (s_have_sound) return 1;

    if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            write_log("SDL_InitSubSystem(AUDIO) failed: %s\n", SDL_GetError());
            return 0;
        }
    }

    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq     = (currprefs.sound_freq > 0) ? currprefs.sound_freq : 44100;
    want.format   = AUDIO_S16SYS;
    want.channels = 2;
    want.samples  = 512;
    want.callback = audio_callback;
    want.userdata = NULL;

    s_dev = SDL_OpenAudioDevice(NULL, 0, &want, &s_spec, 0);
    if (s_dev == 0) {
        write_log("SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
        return 0;
    }

    sndbufsize = 1024; /* 256 stereo frames (~5.8 ms) */
    sndbufpt = sndbuf_base = sndbuffer;
    memset(sndbuffer, 0, sizeof(sndbuffer));
    reset_ring();

    obtainedfreq = s_spec.freq;
    init_sound_table16();
    sample_handler = sample16s_handler;

    s_paused = 0;
    s_have_sound = 1;
    SDL_PauseAudioDevice(s_dev, 0);
    return 1;
}

void close_sound(void)
{
    s_paused = 1;
    if (s_pace_sem) SDL_SemPost(s_pace_sem);
    if (s_dev != 0) {
        SDL_PauseAudioDevice(s_dev, 1);
        SDL_CloseAudioDevice(s_dev);
        s_dev = 0;
    }
    if (s_pace_sem) {
        SDL_DestroySemaphore(s_pace_sem);
        s_pace_sem = NULL;
    }
    s_have_sound = 0;
}

void pause_sound(void)
{
    s_paused = 1;
    if (s_pace_sem) SDL_SemPost(s_pace_sem);
    if (s_dev != 0) {
        SDL_PauseAudioDevice(s_dev, 1);
    }
    sndbufpt = sndbuf_base = sndbuffer;
}

void resume_sound(void)
{
    sndbufpt = sndbuf_base = sndbuffer;
    if (s_dev != 0) {
        SDL_LockAudioDevice(s_dev);
        reset_ring();
        s_paused = 0;
        SDL_UnlockAudioDevice(s_dev);
        SDL_PauseAudioDevice(s_dev, 0);
    }
}

void reset_sound(void)
{
    if (s_dev != 0) {
        SDL_LockAudioDevice(s_dev);
        reset_ring();
        SDL_UnlockAudioDevice(s_dev);
    }
    sndbufpt = sndbuf_base = sndbuffer;
}

void sound_volume(int dir)
{
    (void)dir;
}
