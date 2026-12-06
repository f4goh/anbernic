/*
 * Interface video SDL2 + ULA Oric Atmos (PC & Anbernic)
 */

#ifndef ORIC_VIDEO_H
#define ORIC_VIDEO_H

#include <stdbool.h>
#include <stdint.h>

void    videoInit(void);
void    video_display(void);
void    video_shutdown(void);

void    monitorEnable(bool enable);
uint8_t videoGetPattr(void);
void    videoSetMode(uint8_t hires);
void    videoSetPalette(uint8_t palette);
uint8_t videoGetPalette(void);

#endif /* ORIC_VIDEO_H */
