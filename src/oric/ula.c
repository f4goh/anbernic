/*
 * Emulation ULA Oric Atmos + rendu ARGB8888 pour SDL2 (PC & Anbernic)
 */

#include "ula.h"
#include "bus.h"

#include <string.h>

extern const uint8_t charset[];

static uint32_t s_argbPal[8];
static uint8_t  s_curPalette = 0xFFu;

void ula_set_palette(Ula *u, uint8_t palette)
{
    if (u) {
        u->palette = palette;
    }
    if (palette > (uint8_t)ULA_PAL_MONO) {
        palette = (uint8_t)ULA_PAL_RGB;
    }
    if (s_curPalette == palette) {
        return;
    }
    s_curPalette = palette;

    static const uint8_t kLuma[8] = {
        0u, 85u, 150u, 225u, 45u, 115u, 195u, 255u
    };

    for (uint8_t c = 0u; c < 8u; c++) {
        uint8_t r, g, b;
        if (palette == (uint8_t)ULA_PAL_RGB) {
            r = (c & 1u) ? 255u : 0u;
            g = (c & 2u) ? 255u : 0u;
            b = (c & 4u) ? 255u : 0u;
        } else {
            uint8_t l = kLuma[c];
            if (palette == (uint8_t)ULA_PAL_GREEN) {
                r = (uint8_t)(l >> 3);
                g = l;
                b = (uint8_t)(l >> 2);
            } else if (palette == (uint8_t)ULA_PAL_AMBER) {
                r = l;
                g = (uint8_t)((l * 145u) >> 8);
                b = 0u;
            } else {
                r = l;
                g = l;
                b = l;
            }
        }
        s_argbPal[c] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    }
}

void ula_init(Ula *u)
{
    ula_set_palette(u, (uint8_t)ULA_PAL_RGB);
    ula_reset(u);
}

void ula_reset(Ula *u)
{
    if (s_curPalette == 0xFFu) {
        ula_set_palette(u, (uint8_t)ULA_PAL_RGB);
    } else if (u) {
        u->palette = s_curPalette;
    }
    u->pattr         = 0;
    u->pattrSave     = 0;
    u->blink_counter = 0;
    u->enMonitor     = false;
}

void ula_monitor(Ula *u, bool enable)
{
    if (enable && !u->enMonitor) {
        u->enMonitor = true;
        u->pattrSave = u->pattr;
        u->pattr    &= (uint8_t)~PATTR_HIRES;
    } else if (!enable && u->enMonitor) {
        u->enMonitor = false;
        u->pattr     = u->pattrSave;
    }
}

void ula_render_oric_line(
    uint8_t       *pattr_io,
    uint16_t       y,
    const uint8_t *oric_ram,
    const uint8_t *text_override,
    const uint8_t *charset_override,
    bool           blink_hide,
    uint8_t        fb_out[ORIC_FRAMEBUFFER_SIZE])
{
    uint8_t  pattr = *pattr_io;
    uint8_t  lattr = 0;
    uint8_t  fgcol = 7;
    uint8_t  bgcol = 0;
    uint8_t *p     = fb_out;

    for (uint16_t x = 0; x < ORIC_SCREEN_COLS; x++) {
        uint8_t ch, pat;

        if ((pattr & PATTR_HIRES) && y < 200u) {
            ch = pat = oric_ram[ORIC_HIRES_ADDR + y * ORIC_SCREEN_COLS + x];
        } else {
            uint16_t cell = (uint16_t)((y >> 3) * ORIC_SCREEN_COLS + x);
            ch = text_override ? text_override[cell]
                               : oric_ram[ORIC_SCREEN_ADDR + cell];

            int off = ((lattr & LATTR_DSIZE) ? (y >> 1) : y) & 7;
            const uint8_t *base;
            if (pattr & PATTR_HIRES) {
                base = oric_ram + ((lattr & LATTR_ALT) ? 0x9C00u : 0x9800u);
            } else if (lattr & LATTR_ALT) {
                base = oric_ram + 0xB800u;
            } else {
                base = charset_override ? charset_override : (oric_ram + 0xB400u);
            }
            pat = base[((ch & 0x7Fu) << 3) | (uint16_t)off];
        }

        if (!(ch & 0x60u)) {
            pat = 0x00u;
            switch (ch & 0x18u) {
                case 0x00u: fgcol = ch & 7u; break;
                case 0x08u: lattr = ch & 7u; break;
                case 0x10u: bgcol = ch & 7u; break;
                case 0x18u: pattr = ch & 7u; break;
            }
        }

        uint8_t c_fg = fgcol;
        uint8_t c_bg = bgcol;

        if (ch & 0x80u) {
            c_fg ^= 0x07u;
            c_bg ^= 0x07u;
        }
        if ((lattr & LATTR_BLINK) && blink_hide) {
            c_fg = c_bg;
        }

        uint8_t c0 = (pat & 0x20u) ? c_fg : c_bg;
        uint8_t c1 = (pat & 0x10u) ? c_fg : c_bg;
        *p++ = (uint8_t)((c0 << 4) | c1);

        c0 = (pat & 0x08u) ? c_fg : c_bg;
        c1 = (pat & 0x04u) ? c_fg : c_bg;
        *p++ = (uint8_t)((c0 << 4) | c1);

        c0 = (pat & 0x02u) ? c_fg : c_bg;
        c1 = (pat & 0x01u) ? c_fg : c_bg;
        *p++ = (uint8_t)((c0 << 4) | c1);
    }

    *pattr_io = pattr;
}

void ula_scanline_argb(Ula *u, uint16_t y_oric, uint32_t *argb_out)
{
    bool blink_hide = (u->blink_counter & 0x10) != 0;
    uint8_t pattr   = u->enMonitor ? 0u : u->pattr;

    ula_render_oric_line(&pattr,
                         y_oric,
                         ram,
                         u->enMonitor ? ramMoni : NULL,
                         u->enMonitor ? charset : NULL,
                         blink_hide,
                         u->fb);

    if (!u->enMonitor) {
        u->pattr = pattr;
    }

    for (uint32_t i = 0; i < ORIC_FRAMEBUFFER_SIZE; i++) {
        uint8_t v = u->fb[i];
        *argb_out++ = s_argbPal[(v >> 4) & 0x07u];
        *argb_out++ = s_argbPal[v & 0x07u];
    }
}

void ula_endframe(Ula *u)
{
    u->blink_counter = (u->blink_counter + 1) & 0x1F;
}
