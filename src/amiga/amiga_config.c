#include "amiga_config.h"

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "custom.h"
#include "inputdevice.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

AmigaConfig g_amiga_cfg;

static bool file_exists(const char *path)
{
    return path && path[0] != '\0' && access(path, R_OK) == 0;
}

const char *amiga_model_name(AmigaModel m)
{
    switch (m) {
        case AMIGA_MODEL_A500:     return "Amiga 500 (OCS, 512K+512K)";
        case AMIGA_MODEL_A500PLUS: return "Amiga 500+ (ECS, 1MB Chip)";
        case AMIGA_MODEL_A1200:    return "Amiga 1200 (AGA, 68020, 2MB)";
        default:                   return "Amiga 500";
    }
}

void amiga_config_auto_rom(AmigaConfig *cfg)
{
    static const char *a500_roms[] = {
        "./roms/KICK13.rom",
        "./KICK13.rom",
        "./roms/kick13.rom",
        "./kick13.rom",
        "../../../emu_js_v2/roms/KICK13.rom",
        "./roms/aros-amiga-m68k-rom.bin",
        "../../../emu_js_v2/roms/aros-amiga-m68k-rom.bin",
        NULL
    };
    static const char *a1200_roms[] = {
        "./roms/KICK30.rom",
        "./KICK30.rom",
        "./roms/kick30.rom",
        "./kick30.rom",
        "../../../emu_js_v2/roms/KICK30.rom",
        "./roms/aros-amiga-m68k-rom.bin",
        "../../../emu_js_v2/roms/aros-amiga-m68k-rom.bin",
        NULL
    };
    static const char *ext_roms[] = {
        "./roms/aros-amiga-m68k-ext.bin",
        "../../../emu_js_v2/roms/aros-amiga-m68k-ext.bin",
        NULL
    };

    const char **list = (cfg->model == AMIGA_MODEL_A1200) ? a1200_roms : a500_roms;
    if (!file_exists(cfg->rom_path)) {
        cfg->rom_path[0] = '\0';
        for (int i = 0; list[i]; i++) {
            if (file_exists(list[i])) {
                snprintf(cfg->rom_path, sizeof(cfg->rom_path), "%s", list[i]);
                break;
            }
        }
    }
    if (strstr(cfg->rom_path, "aros-amiga-m68k-rom.bin") != NULL && !file_exists(cfg->ext_rom_path)) {
        for (int i = 0; ext_roms[i]; i++) {
            if (file_exists(ext_roms[i])) {
                snprintf(cfg->ext_rom_path, sizeof(cfg->ext_rom_path), "%s", ext_roms[i]);
                break;
            }
        }
    }
}

void amiga_config_defaults(AmigaConfig *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->model             = AMIGA_MODEL_A500;
    cfg->audio_freq        = 44100;
    cfg->audio_volume      = 85;
    cfg->audio_mute        = false;
    cfg->frameskip         = 0;
    cfg->mouse_sensitivity = 4;
    cfg->swap_joy_mouse    = false;
    cfg->turbo_floppy      = true;
    snprintf(cfg->last_dir, sizeof(cfg->last_dir), ".");
    amiga_config_auto_rom(cfg);
    if (getenv("AMIGA_TEST_DH0")) {
        snprintf(cfg->dh0_path, sizeof(cfg->dh0_path), "%s", getenv("AMIGA_TEST_DH0"));
    }
}

bool amiga_config_load(AmigaConfig *cfg, const char *path)
{
    amiga_config_defaults(cfg);
    FILE *f = fopen(path, "r");
    if (!f) {
        return false;
    }
    char line[600];
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = line;
        char *val = eq + 1;
        size_t len = strlen(val);
        while (len > 0 && (val[len - 1] == '\n' || val[len - 1] == '\r')) {
            val[--len] = '\0';
        }
        if (strcmp(key, "model") == 0) {
            int m = atoi(val);
            if (m >= 0 && m < AMIGA_MODEL_COUNT) cfg->model = (AmigaModel)m;
        } else if (strcmp(key, "rom_path") == 0) {
            snprintf(cfg->rom_path, sizeof(cfg->rom_path), "%s", val);
        } else if (strcmp(key, "ext_rom_path") == 0) {
            snprintf(cfg->ext_rom_path, sizeof(cfg->ext_rom_path), "%s", val);
        } else if (strcmp(key, "df0_path") == 0) {
            snprintf(cfg->df0_path, sizeof(cfg->df0_path), "%s", val);
        } else if (strcmp(key, "df1_path") == 0) {
            snprintf(cfg->df1_path, sizeof(cfg->df1_path), "%s", val);
        } else if (strcmp(key, "dh0_path") == 0) {
            snprintf(cfg->dh0_path, sizeof(cfg->dh0_path), "%s", val);
        } else if (strcmp(key, "audio_freq") == 0) {
            cfg->audio_freq = atoi(val);
        } else if (strcmp(key, "audio_volume") == 0) {
            cfg->audio_volume = atoi(val);
        } else if (strcmp(key, "audio_mute") == 0) {
            cfg->audio_mute = atoi(val) != 0;
        } else if (strcmp(key, "frameskip") == 0) {
            cfg->frameskip = atoi(val);
        } else if (strcmp(key, "mouse_sensitivity") == 0) {
            cfg->mouse_sensitivity = atoi(val);
        } else if (strcmp(key, "swap_joy_mouse") == 0) {
            cfg->swap_joy_mouse = atoi(val) != 0;
        } else if (strcmp(key, "turbo_floppy") == 0) {
            cfg->turbo_floppy = atoi(val) != 0;
        } else if (strcmp(key, "last_dir") == 0 && val[0] != '\0') {
            snprintf(cfg->last_dir, sizeof(cfg->last_dir), "%s", val);
        }
    }
    fclose(f);
    amiga_config_auto_rom(cfg);
    if (getenv("AMIGA_TEST_DH0")) {
        snprintf(cfg->dh0_path, sizeof(cfg->dh0_path), "%s", getenv("AMIGA_TEST_DH0"));
    }
    return true;
}

bool amiga_config_save(const AmigaConfig *cfg, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "model=%d\n", (int)cfg->model);
    fprintf(f, "rom_path=%s\n", cfg->rom_path);
    fprintf(f, "ext_rom_path=%s\n", cfg->ext_rom_path);
    fprintf(f, "df0_path=%s\n", cfg->df0_path);
    fprintf(f, "df1_path=%s\n", cfg->df1_path);
    fprintf(f, "dh0_path=%s\n", cfg->dh0_path);
    fprintf(f, "audio_freq=%d\n", cfg->audio_freq);
    fprintf(f, "audio_volume=%d\n", cfg->audio_volume);
    fprintf(f, "audio_mute=%d\n", cfg->audio_mute ? 1 : 0);
    fprintf(f, "frameskip=%d\n", cfg->frameskip);
    fprintf(f, "mouse_sensitivity=%d\n", cfg->mouse_sensitivity);
    fprintf(f, "swap_joy_mouse=%d\n", cfg->swap_joy_mouse ? 1 : 0);
    fprintf(f, "turbo_floppy=%d\n", cfg->turbo_floppy ? 1 : 0);
    fprintf(f, "last_dir=%s\n", cfg->last_dir);
    fclose(f);
    return true;
}

void amiga_config_apply_to_prefs(const AmigaConfig *cfg, struct uae_prefs *p, bool apply_disks)
{
    if (!p) return;

    p->start_gui = 1;
    p->gfx_w.width = 720;
    p->gfx_w.height = 284;
    p->gfx_w.lores = 0;
    p->gfx_w.linedbl = 0;
    p->gfx_framerate = cfg->frameskip + 1;
    p->gfx_w.correct_aspect = 0;
    p->gfx_w.xcenter = 2;
    p->gfx_w.ycenter = 2;

    /* Audio */
    p->produce_sound = cfg->audio_mute ? 0 : 2;
    p->sound_stereo = 1;
    p->sound_freq = (cfg->audio_freq >= 11025 && cfg->audio_freq <= 48000) ? cfg->audio_freq : 44100;
    p->sound_maxbsiz = 8192;
    p->sound_interpol = 0;
    p->sound_filter = 0;

    /* Floppy drives */
    p->nr_floppies = 2;

    /* Joystick / Mouse ports: Port 1 = Mouse, Port 2 = Joystick 0 (JSEM_JOYS) */
    p->jport0 = cfg->swap_joy_mouse ? JSEM_JOYS : JSEM_MICE;
    p->jport1 = cfg->swap_joy_mouse ? JSEM_MICE : JSEM_JOYS;

    /* Model & CPU/Chipset/RAM */
    switch (cfg->model) {
        case AMIGA_MODEL_A500:
            p->cpu_model = 68000;
            p->address_space_24 = 1;
            p->chipset_mask = CSMASK_OCS;
            p->chipmem_size = 0x00080000; /* 512 KB */
            p->bogomem_size = 0x00080000; /* 512 KB */
            p->fastmem_size = 0;
            p->m68k_speed = 0;
            break;
        case AMIGA_MODEL_A500PLUS:
            p->cpu_model = 68000;
            p->address_space_24 = 1;
            p->chipset_mask = CSMASK_ECS_AGNUS | CSMASK_ECS_DENISE;
            p->chipmem_size = 0x00100000; /* 1 MB */
            p->bogomem_size = 0;
            p->fastmem_size = 0;
            p->m68k_speed = 0;
            break;
        case AMIGA_MODEL_A1200:
            p->cpu_model = 68020;
            p->address_space_24 = 1;
            p->chipset_mask = CSMASK_ECS_AGNUS | CSMASK_ECS_DENISE | CSMASK_AGA;
            p->chipmem_size = 0x00200000; /* 2 MB */
            p->bogomem_size = 0;
            p->fastmem_size = 0x00400000; /* 4 MB Fast */
            p->m68k_speed = -1;
            break;
        default:
            break;
    }

    /* ROMs */
    if (cfg->rom_path[0]) {
        snprintf(p->romfile, sizeof(p->romfile), "%s", cfg->rom_path);
    }
    if (cfg->ext_rom_path[0]) {
        snprintf(p->romextfile, sizeof(p->romextfile), "%s", cfg->ext_rom_path);
    } else {
        p->romextfile[0] = '\0';
    }

    if (apply_disks) {
        snprintf(p->df[0], sizeof(p->df[0]), "%s", cfg->df0_path);
        snprintf(p->df[1], sizeof(p->df[1]), "%s", cfg->df1_path);
        p->dfxtype[0] = DRV_35_DD;
        p->dfxtype[1] = cfg->df1_path[0] ? DRV_35_DD : DRV_NONE;
    }
}
