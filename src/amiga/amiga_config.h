#ifndef AMIGA_CONFIG_H
#define AMIGA_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    AMIGA_MODEL_A500 = 0,   /* 68000, OCS, 512K Chip + 512K Slow, Kick 1.3 */
    AMIGA_MODEL_A500PLUS,   /* 68000, ECS, 1MB Chip, Kick 2.0/1.3 */
    AMIGA_MODEL_A1200,      /* 68020, AGA, 2MB Chip, Kick 3.0 */
    AMIGA_MODEL_COUNT
} AmigaModel;

typedef struct {
    AmigaModel model;
    char       rom_path[512];
    char       ext_rom_path[512];
    char       df0_path[512];
    char       df1_path[512];
    char       dh0_path[512];
    int        audio_freq;
    int        audio_volume;      /* 0..100 */
    bool       audio_mute;
    int        frameskip;         /* 0..3 */
    int        mouse_sensitivity; /* 1..10 */
    bool       swap_joy_mouse;    /* false: D-Pad=Joy2, Analog=Mouse */
    bool       turbo_floppy;
    char       last_dir[512];
} AmigaConfig;

extern AmigaConfig g_amiga_cfg;

void        amiga_config_defaults(AmigaConfig *cfg);
bool        amiga_config_load(AmigaConfig *cfg, const char *path);
bool        amiga_config_save(const AmigaConfig *cfg, const char *path);
const char *amiga_model_name(AmigaModel m);
void        amiga_config_auto_rom(AmigaConfig *cfg);

struct uae_prefs;
void        amiga_config_apply_to_prefs(const AmigaConfig *cfg, struct uae_prefs *p, bool apply_disks);

#endif /* AMIGA_CONFIG_H */
