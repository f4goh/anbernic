/*
 * Persistance configuration emulatoreur (oric.cfg)
 */

#include "config_store.h"
#include "acia6551.h"
#include "arduino_hal.h"
#include "audio.h"
#include "bus.h"
#include "input_kbd.h"
#include "microdisc.h"
#include "oric_keyboard.h"
#include "ps2_kbd.h"
#include "video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static OricConfig s_cfg;
static bool       s_cfgInited = false;

void config_set_defaults(OricConfig *cfg)
{
    if (!cfg) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
    cfg->microdisc_mode  = false;
    cfg->azerty_kbd      = true;
    cfg->audio_mute      = false;
    cfg->audio_volume    = 100u;
    cfg->audio_dc_filter = true;
    cfg->video_palette   = 0u;
    cfg->pad_preset      = 1u; /* Fleches */
    for (uint8_t i = 0; i < PAD_BTN_COUNT; i++) {
        cfg->pad_col[i] = 255u;
        cfg->pad_row[i] = 255u;
    }
    cfg->uart_mode = 0u;
    snprintf(cfg->uart_dev, sizeof(cfg->uart_dev), "/dev/ttyUSB0");
    cfg->keyboard_dev[0] = '\0';
}

static void trim_line(char *s)
{
    size_t len = strlen(s);
    while (len > 0u && (s[len - 1u] == '\r' || s[len - 1u] == '\n' ||
                        s[len - 1u] == ' '  || s[len - 1u] == '\t')) {
        s[--len] = '\0';
    }
}

static bool parse_bool_val(const char *v)
{
    return (strcmp(v, "1") == 0 || strcmp(v, "true") == 0 || strcmp(v, "on") == 0);
}

void config_parse_text(const char *txt, size_t len, OricConfig *cfg)
{
    if (!txt || !cfg) {
        return;
    }
    config_set_defaults(cfg);

    size_t pos = 0;
    char line[160];

    while (pos < len) {
        size_t l = 0;
        while (pos < len && txt[pos] != '\n' && l < sizeof(line) - 1u) {
            line[l++] = txt[pos++];
        }
        if (pos < len && txt[pos] == '\n') {
            pos++;
        }
        line[l] = '\0';
        trim_line(line);

        if (line[0] == '\0' || line[0] == '#' || line[0] == ';') {
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq) {
            continue;
        }
        *eq = '\0';
        const char *k = line;
        const char *v = eq + 1;
        while (*v == ' ' || *v == '\t') {
            v++;
        }

        if (strcmp(k, "microdisc") == 0) {
            cfg->microdisc_mode = parse_bool_val(v);
        } else if (strcmp(k, "azerty") == 0) {
            cfg->azerty_kbd = parse_bool_val(v);
        } else if (strcmp(k, "palette") == 0) {
            unsigned p = (unsigned)strtoul(v, NULL, 10);
            if (p <= 3u) cfg->video_palette = (uint8_t)p;
        } else if (strcmp(k, "mute") == 0) {
            cfg->audio_mute = parse_bool_val(v);
        } else if (strcmp(k, "volume") == 0) {
            unsigned vol = (unsigned)strtoul(v, NULL, 10);
            if (vol >= 25u && vol <= 100u) cfg->audio_volume = (uint8_t)vol;
        } else if (strcmp(k, "dc_filter") == 0) {
            cfg->audio_dc_filter = parse_bool_val(v);
        } else if (strcmp(k, "pad_preset") == 0) {
            unsigned np = (unsigned)strtoul(v, NULL, 10);
            if (np <= 4u) cfg->pad_preset = (uint8_t)np;
        } else if (strcmp(k, "uart_mode") == 0) {
            unsigned um = (unsigned)strtoul(v, NULL, 10);
            if (um <= 3u) cfg->uart_mode = (uint8_t)um;
        } else if (strcmp(k, "uart_dev") == 0) {
            snprintf(cfg->uart_dev, sizeof(cfg->uart_dev), "%s", v);
        } else if (strcmp(k, "keyboard") == 0 || strcmp(k, "keyboard_dev") == 0) {
            snprintf(cfg->keyboard_dev, sizeof(cfg->keyboard_dev), "%s", v);
        } else if (strncmp(k, "pad_map_", 8) == 0) {
            unsigned idx = (unsigned)strtoul(k + 8, NULL, 10);
            if (idx < PAD_BTN_COUNT) {
                char *comma = strchr((char *)v, ',');
                if (comma) {
                    unsigned c = (unsigned)strtoul(v, NULL, 10);
                    unsigned r = (unsigned)strtoul(comma + 1, NULL, 10);
                    cfg->pad_col[idx] = (c <= 7u && r <= 7u) ? (uint8_t)c : 255u;
                    cfg->pad_row[idx] = (c <= 7u && r <= 7u) ? (uint8_t)r : 255u;
                }
            }
        }
    }
}

size_t config_format_text(const OricConfig *cfg, char *out, size_t cap)
{
    if (!cfg || !out || cap == 0u) {
        return 0u;
    }
    int n = snprintf(
        out, cap,
        "# Configuration Oric Atmos (PC & Anbernic)\n"
        "microdisc=%u\n"
        "azerty=%u\n"
        "palette=%u\n"
        "mute=%u\n"
        "volume=%u\n"
        "dc_filter=%u\n"
        "pad_preset=%u\n"
        "uart_mode=%u\n"
        "uart_dev=%s\n"
        "keyboard_dev=%s\n",
        cfg->microdisc_mode ? 1u : 0u,
        cfg->azerty_kbd ? 1u : 0u,
        (unsigned)cfg->video_palette,
        cfg->audio_mute ? 1u : 0u,
        (unsigned)cfg->audio_volume,
        cfg->audio_dc_filter ? 1u : 0u,
        (unsigned)cfg->pad_preset,
        (unsigned)cfg->uart_mode,
        cfg->uart_dev,
        cfg->keyboard_dev);
    if (n < 0 || (size_t)n >= cap) {
        return 0u;
    }
    size_t used = (size_t)n;
    for (uint8_t i = 0; i < PAD_BTN_COUNT; i++) {
        int m = snprintf(out + used, cap - used, "pad_map_%u=%u,%u\n",
                         (unsigned)i, (unsigned)cfg->pad_col[i], (unsigned)cfg->pad_row[i]);
        if (m < 0 || used + (size_t)m >= cap) {
            break;
        }
        used += (size_t)m;
    }
    return used;
}

OricConfig *config_get(void)
{
    if (!s_cfgInited) {
        config_set_defaults(&s_cfg);
        s_cfgInited = true;
    }
    return &s_cfg;
}

void config_apply(const OricConfig *cfg)
{
    if (!cfg) {
        return;
    }
    microdisc_set_enabled(cfg->microdisc_mode);
    ps2_set_azerty(cfg->azerty_kbd);
    videoSetPalette(cfg->video_palette);
    audioSetMute(cfg->audio_mute);
    audioSetVolume(cfg->audio_volume);
    audioSetDcFilter(cfg->audio_dc_filter);
    input_kbd_set_device_override(cfg->keyboard_dev);

    if (cfg->pad_preset == 0u) {
        for (uint8_t i = 0; i < PAD_BTN_COUNT; i++) {
            oric_keyboard_set_pad_key(i, cfg->pad_col[i], cfg->pad_row[i]);
        }
    } else {
        oric_keyboard_set_pad_preset(cfg->pad_preset);
    }

#ifdef PLATFORM_PC
    if (cfg->uart_mode == 0u) {
        if (g_acia.done) g_acia.done(&g_acia);
        else acia_init_none(&g_acia);
    } else {
        if (cfg->uart_mode == 1u) {
            acia_uart_set_device("/dev/ttyUSB0");
        } else if (cfg->uart_mode == 2u) {
            acia_uart_set_device("/dev/ttyACM0");
        } else if (cfg->uart_dev[0]) {
            acia_uart_set_device(cfg->uart_dev);
        }
        acia_init_com(&g_acia);
    }
#endif
}

bool config_load(void)
{
    OricConfig *cfg = config_get();
    config_set_defaults(cfg);

    uint8_t buf[1024];
    size_t  br = 0;
    if (hal_sd_read_file(ORIC_CFG_FILENAME, buf, sizeof(buf) - 1u, &br) != 0) {
        config_apply(cfg);
        return false;
    }
    buf[br] = '\0';
    config_parse_text((const char *)buf, br, cfg);
    config_apply(cfg);
    return true;
}

bool config_save(void)
{
    OricConfig *cfg = config_get();
    cfg->pad_preset = oric_keyboard_get_pad_preset();
    for (uint8_t i = 0; i < PAD_BTN_COUNT; i++) {
        oric_keyboard_get_pad_key(i, &cfg->pad_col[i], &cfg->pad_row[i]);
    }

    char buf[1024];
    size_t n = config_format_text(cfg, buf, sizeof(buf));
    if (n == 0u) {
        return false;
    }
    return hal_sd_write_file(ORIC_CFG_FILENAME, (const uint8_t *)buf, n) == (int)n;
}
