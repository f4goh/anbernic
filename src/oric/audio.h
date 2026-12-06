/*
 * Sous-systeme Audio Oric Atmos (AY-3-8910 emu2149 + SDL2)
 */

#ifndef ORIC_AUDIO_H
#define ORIC_AUDIO_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AUDIO_OUT_HDMI = 0,
    AUDIO_OUT_I2S  = 1,
    AUDIO_OUT_PWM  = 2
} AudioOutputMode;

void    audioInit(int psgClock, int sampleRate);
void    audioReset(void);
void    audioShutdown(void);
void    audioStepCycles(uint8_t cycles);

void    audioSetOutputMode(uint8_t mode);
uint8_t audioGetOutputMode(void);

void    audioSetMute(bool mute);
void    audioSetVolume(uint8_t percent);
void    audioSetDcFilter(bool enable);

uint8_t audioReadPsg0(void);
void    audioWritePsg0(uint16_t addr, uint8_t val);

uint8_t audioSize(void);
void    audioSaveState(uint8_t *dst);
void    audioLoadState(const uint8_t *src);

#ifdef __cplusplus
}
#endif

#endif /* ORIC_AUDIO_H */
