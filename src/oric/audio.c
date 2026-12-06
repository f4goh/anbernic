/*
 * Pilote Audio AY-3-8910 (emu2149) sur SDL2 (PC & Anbernic)
 * Generation synchrone aux cycles CPU 1 MHz + ring buffer SPSC pre-buffere (48 kHz)
 */

#include "audio.h"
#include "emu2149.h"

#include <SDL2/SDL.h>
#include <string.h>

#define PCM_RING_SIZE    16384U
#define PCM_RING_MASK    (PCM_RING_SIZE - 1U)
#define PCM_PREBUF_START 2048U

static PSG              *s_psg0       = NULL;
static uint8_t           s_psg0Reg    = 0;
static int32_t           s_dcFilter   = 0;
static uint64_t          s_cycleAccum = 0;
static SDL_AudioDeviceID s_audioDev   = 0;
static bool              s_mute       = false;
static uint16_t          s_volScale   = 256u;
static bool              s_dcFilterOn = true;
static uint8_t           s_outMode    = 0;

static int16_t           s_pcmRing[PCM_RING_SIZE];
static volatile uint32_t s_pcmHead    = 0;
static volatile uint32_t s_pcmTail    = 0;
static volatile bool     s_audioReady = false;
static int16_t           s_lastSample = 0;

static inline uint32_t pcm_ring_count(void)
{
    uint32_t head = __atomic_load_n(&s_pcmHead, __ATOMIC_ACQUIRE);
    uint32_t tail = __atomic_load_n(&s_pcmTail, __ATOMIC_ACQUIRE);
    return (head - tail) & PCM_RING_MASK;
}

static inline void pcm_ring_push(int16_t s)
{
    uint32_t head = __atomic_load_n(&s_pcmHead, __ATOMIC_RELAXED);
    uint32_t next = (head + 1u) & PCM_RING_MASK;
    uint32_t tail = __atomic_load_n(&s_pcmTail, __ATOMIC_ACQUIRE);
    if (next != tail) {
        s_pcmRing[head] = s;
        __atomic_store_n(&s_pcmHead, next, __ATOMIC_RELEASE);
    }
}

static inline bool pcm_ring_pop(int16_t *out)
{
    uint32_t tail = __atomic_load_n(&s_pcmTail, __ATOMIC_RELAXED);
    uint32_t head = __atomic_load_n(&s_pcmHead, __ATOMIC_ACQUIRE);
    if (tail == head) {
        return false;
    }
    *out = s_pcmRing[tail];
    __atomic_store_n(&s_pcmTail, (tail + 1u) & PCM_RING_MASK, __ATOMIC_RELEASE);
    return true;
}

static void audio_callback(void *userdata, uint8_t *stream, int len)
{
    (void)userdata;
    int16_t *samples = (int16_t *)stream;
    int count = len / (int)sizeof(int16_t);

    if (!s_psg0 || s_mute) {
        memset(stream, 0, (size_t)len);
        return;
    }

    if (!s_audioReady) {
        if (pcm_ring_count() < PCM_PREBUF_START) {
            memset(stream, 0, (size_t)len);
            return;
        }
        s_audioReady = true;
    }

    for (int i = 0; i < count; i++) {
        int16_t s = 0;
        if (pcm_ring_pop(&s)) {
            s_lastSample = s;
        } else {
            s_audioReady = false;
            s_lastSample = (int16_t)((s_lastSample * 15) >> 4);
            s = s_lastSample;
        }
        samples[i] = s;
    }
}

void audioInit(int psgClock, int sampleRate)
{
    s_psg0 = PSG_new((uint32_t)psgClock, (uint32_t)sampleRate);
    if (!s_psg0) {
        return;
    }
    PSG_setVolumeMode(s_psg0, EMU2149_VOL_AY_3_8910);
    PSG_reset(s_psg0);

    s_psg0Reg    = 0;
    s_dcFilter   = 0;
    s_cycleAccum = 0;
    s_pcmHead    = 0;
    s_pcmTail    = 0;
    s_audioReady = false;
    s_lastSample = 0;

    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq     = sampleRate;
    want.format   = AUDIO_S16SYS;
    want.channels = 1;
    want.samples  = 1024;
    want.callback = audio_callback;

    s_audioDev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (s_audioDev == 0) {
        SDL_Log("Erreur audio SDL : %s", SDL_GetError());
        PSG_delete(s_psg0);
        s_psg0 = NULL;
        return;
    }
    SDL_Log("AY audio : %d Hz (samples=%d)", have.freq, have.samples);
    SDL_PauseAudioDevice(s_audioDev, 0);
}

void audioReset(void)
{
    if (!s_psg0) return;
    if (s_audioDev) SDL_LockAudioDevice(s_audioDev);
    PSG_reset(s_psg0);
    s_psg0Reg    = 0;
    s_dcFilter   = 0;
    s_cycleAccum = 0;
    s_pcmHead    = 0;
    s_pcmTail    = 0;
    s_audioReady = false;
    s_lastSample = 0;
    if (s_audioDev) SDL_UnlockAudioDevice(s_audioDev);
}

void audioShutdown(void)
{
    if (s_audioDev) {
        SDL_CloseAudioDevice(s_audioDev);
        s_audioDev = 0;
    }
    if (s_psg0) {
        PSG_delete(s_psg0);
        s_psg0 = NULL;
    }
}

void audioStepCycles(uint8_t cycles)
{
    if (!s_psg0) {
        return;
    }

    s_cycleAccum += (uint64_t)cycles * (uint64_t)SAMPLE_FREQUENCY;
    while (s_cycleAccum >= (uint64_t)ORIC_CLOCK_FREQ) {
        s_cycleAccum -= (uint64_t)ORIC_CLOCK_FREQ;

        int32_t raw = (int32_t)PSG_calc(s_psg0);
        int32_t centered;
        if (s_dcFilterOn) {
            s_dcFilter += (raw - s_dcFilter) >> 10;
            centered = raw - s_dcFilter;
        } else {
            centered = raw;
        }
        int32_t out = s_mute ? 0 : ((centered * 2 * (int32_t)s_volScale) >> 8);
        if (out > 32767)  out = 32767;
        if (out < -32768) out = -32768;

        pcm_ring_push((int16_t)out);
    }
}

void audioSetOutputMode(uint8_t mode) { s_outMode = mode; }
uint8_t audioGetOutputMode(void)      { return s_outMode; }
void audioSetMute(bool mute)          { s_mute = mute; }
void audioSetDcFilter(bool enable)    { s_dcFilterOn = enable; if (!enable) s_dcFilter = 0; }

void audioSetVolume(uint8_t percent)
{
    if (percent >= 100u)      s_volScale = 256u;
    else if (percent <= 25u)  s_volScale = 64u;
    else                      s_volScale = (uint16_t)(((uint32_t)percent * 256u) / 100u);
}

uint8_t audioReadPsg0(void)
{
    return s_psg0 ? PSG_readReg(s_psg0, s_psg0Reg) : 0;
}

void audioWritePsg0(uint16_t addr, uint8_t val)
{
    if (!s_psg0) return;
    if ((addr & 1u) == 0u) {
        s_psg0Reg = val;
    } else {
        PSG_writeReg(s_psg0, s_psg0Reg, val);
    }
}

uint8_t audioSize(void)
{
    return (uint8_t)sizeof(savePSG);
}

void audioSaveState(uint8_t *dst)
{
    if (s_psg0 && dst) {
        memcpy(dst, s_psg0, sizeof(savePSG));
    }
}

void audioLoadState(const uint8_t *src)
{
    if (s_psg0 && src) {
        memcpy(s_psg0, src, sizeof(savePSG));
    }
}
