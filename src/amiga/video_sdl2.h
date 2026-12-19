#ifndef VIDEO_SDL2_H
#define VIDEO_SDL2_H

#include <stdint.h>

void video_sdl2_present_menu(const uint32_t *argb, int w, int h);
void video_sdl2_set_title(const char *title);

#endif /* VIDEO_SDL2_H */
