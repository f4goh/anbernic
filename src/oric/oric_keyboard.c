/*
 * Gestion matrice clavier Oric Atmos (clavier + manette Anbernic 14 entrees)
 */

#include "oric_keyboard.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

OricKeyState kbdState;
OricKeyState nesState;

/* Mapping par defaut des 14 entrees manette Anbernic (col, row) :
 * 0:HAUT, 1:BAS, 2:GAUCHE, 3:DROITE, 4:A, 5:B, 6:X, 7:Y,
 * 8:L1, 9:R1, 10:L2, 11:R2, 12:SELECT, 13:START
 */
static const uint8_t s_presetFleches[PAD_BTN_COUNT][2] = {
    { 3, 4 }, /* 0  HAUT   -> Haut */
    { 6, 4 }, /* 1  BAS    -> Bas */
    { 5, 4 }, /* 2  GAUCHE -> Gauche */
    { 7, 4 }, /* 3  DROITE -> Droite */
    { 0, 4 }, /* 4  A      -> ESPACE */
    { 5, 7 }, /* 5  B      -> RETURN */
    { 4, 4 }, /* 6  X      -> L-SHIFT */
    { 4, 2 }, /* 7  Y      -> CTRL */
    { 5, 1 }, /* 8  L1     -> ESC */
    { 4, 7 }, /* 9  R1     -> R-SHIFT */
    { 5, 0 }, /* 10 L2     -> 1 */
    { 6, 2 }, /* 11 R2     -> 2 */
    { 0, 6 }, /* 12 SELECT -> Y */
    { 1, 0 }, /* 13 START  -> N */
};

static const uint8_t s_presetZqsd[PAD_BTN_COUNT][2] = {
    { 5, 2 }, /* HAUT   -> Z */
    { 6, 6 }, /* BAS    -> S */
    { 6, 1 }, /* GAUCHE -> Q */
    { 7, 1 }, /* DROITE -> D */
    { 0, 4 }, /* A      -> ESPACE */
    { 5, 7 }, /* B      -> RETURN */
    { 4, 4 }, /* X      -> L-SHIFT */
    { 4, 2 }, /* Y      -> CTRL */
    { 5, 1 }, /* L1     -> ESC */
    { 4, 7 }, /* R1     -> R-SHIFT */
    { 5, 0 }, /* L2     -> 1 */
    { 6, 2 }, /* R2     -> 2 */
    { 0, 6 }, /* SELECT -> Y */
    { 1, 0 }, /* START  -> N */
};

static const uint8_t s_presetWasd[PAD_BTN_COUNT][2] = {
    { 7, 6 }, /* HAUT   -> W */
    { 6, 6 }, /* BAS    -> S */
    { 5, 6 }, /* GAUCHE -> A */
    { 7, 1 }, /* DROITE -> D */
    { 0, 4 }, /* A      -> ESPACE */
    { 5, 7 }, /* B      -> RETURN */
    { 4, 4 }, /* X      -> L-SHIFT */
    { 4, 2 }, /* Y      -> CTRL */
    { 5, 1 }, /* L1     -> ESC */
    { 4, 7 }, /* R1     -> R-SHIFT */
    { 5, 0 }, /* L2     -> 1 */
    { 6, 2 }, /* R2     -> 2 */
    { 0, 6 }, /* SELECT -> Y */
    { 1, 0 }, /* START  -> N */
};

static const uint8_t s_presetIjkl[PAD_BTN_COUNT][2] = {
    { 1, 5 }, /* HAUT   -> I */
    { 0, 3 }, /* BAS    -> K */
    { 0, 1 }, /* GAUCHE -> J */
    { 1, 7 }, /* DROITE -> L */
    { 0, 4 }, /* A      -> ESPACE */
    { 5, 7 }, /* B      -> RETURN */
    { 4, 4 }, /* X      -> L-SHIFT */
    { 4, 2 }, /* Y      -> CTRL */
    { 5, 1 }, /* L1     -> ESC */
    { 4, 7 }, /* R1     -> R-SHIFT */
    { 5, 0 }, /* L2     -> 1 */
    { 6, 2 }, /* R2     -> 2 */
    { 0, 6 }, /* SELECT -> Y */
    { 1, 0 }, /* START  -> N */
};

static uint8_t s_tablePad[PAD_BTN_COUNT][2];
static uint8_t s_customPad[PAD_BTN_COUNT][2];
static uint8_t s_padPreset = 1u;

static void apply_active_pad_preset(void)
{
    switch (s_padPreset) {
        case 1u: memcpy(s_tablePad, s_presetFleches, sizeof(s_tablePad)); break;
        case 2u: memcpy(s_tablePad, s_presetZqsd,    sizeof(s_tablePad)); break;
        case 3u: memcpy(s_tablePad, s_presetWasd,    sizeof(s_tablePad)); break;
        case 4u: memcpy(s_tablePad, s_presetIjkl,    sizeof(s_tablePad)); break;
        default: memcpy(s_tablePad, s_customPad,     sizeof(s_tablePad)); break;
    }
}

static const uint8_t s_colMasks[8] = {
    0xFEu, 0xFDu, 0xFBu, 0xF7u, 0xEFu, 0xDFu, 0xBFu, 0x7Fu
};

typedef struct {
    uint8_t sc;
    uint8_t ext;
    uint8_t col;
    uint8_t row;
} KeyMapEntry;

static const KeyMapEntry s_keyMap[] = {
    /* ROW 0 : "7 N 5 V [RCtrl] 1 X 3" */
    {0x3Du, 0, 0xFEu, 0}, {0x31u, 0, 0xFDu, 0}, {0x2Eu, 0, 0xFBu, 0}, {0x2Au, 0, 0xF7u, 0},
    {0x14u, 1, 0xEFu, 0}, {0x16u, 0, 0xDFu, 0}, {0x22u, 0, 0xBFu, 0}, {0x26u, 0, 0x7Fu, 0},

    /* ROW 1 : "J T R F [none] ESC Q D" */
    {0x3Bu, 0, 0xFEu, 1}, {0x2Cu, 0, 0xFDu, 1}, {0x2Du, 0, 0xFBu, 1}, {0x2Bu, 0, 0xF7u, 1},
    {0x76u, 0, 0xDFu, 1}, {0x15u, 0, 0xBFu, 1}, {0x23u, 0, 0x7Fu, 1},

    /* ROW 2 : "M 6 B 4 CTRL Z 2 C" */
    {0x3Au, 0, 0xFEu, 2}, {0x36u, 0, 0xFDu, 2}, {0x32u, 0, 0xFBu, 2}, {0x25u, 0, 0xF7u, 2},
    {0x14u, 0, 0xEFu, 2}, {0x1Au, 0, 0xDFu, 2}, {0x1Eu, 0, 0xBFu, 2}, {0x21u, 0, 0x7Fu, 2},

    /* ROW 3 : "K 9 ; - [none] [none] \ '" */
    {0x42u, 0, 0xFEu, 3}, {0x46u, 0, 0xFDu, 3}, {0x4Cu, 0, 0xFBu, 3}, {0x4Eu, 0, 0xF7u, 3},
    {0x5Du, 0, 0xBFu, 3}, {0x52u, 0, 0x7Fu, 3},

    /* ROW 4 : "SPACE , . UP LSHIFT LEFT DOWN RIGHT" */
    {0x29u, 0, 0xFEu, 4}, {0x41u, 0, 0xFDu, 4}, {0x49u, 0, 0xFBu, 4}, {0x75u, 1, 0xF7u, 4},
    {0x12u, 0, 0xEFu, 4}, {0x6Bu, 1, 0xDFu, 4}, {0x72u, 1, 0xBFu, 4}, {0x74u, 1, 0x7Fu, 4},

    /* ROW 5 : "U I O P FCT DEL ] [" */
    {0x3Cu, 0, 0xFEu, 5}, {0x43u, 0, 0xFDu, 5}, {0x44u, 0, 0xFBu, 5}, {0x4Du, 0, 0xF7u, 5},
    {0x11u, 0, 0xEFu, 5}, {0x66u, 0, 0xDFu, 5}, {0x71u, 1, 0xDFu, 5}, {0x5Bu, 0, 0xBFu, 5},
    {0x54u, 0, 0x7Fu, 5},

    /* ROW 6 : "Y H G E [none] A S W" */
    {0x35u, 0, 0xFEu, 6}, {0x33u, 0, 0xFDu, 6}, {0x34u, 0, 0xFBu, 6}, {0x24u, 0, 0xF7u, 6},
    {0x1Cu, 0, 0xDFu, 6}, {0x1Bu, 0, 0xBFu, 6}, {0x1Du, 0, 0x7Fu, 6},

    /* ROW 7 : "8 L 0 / RSHIFT RETURN [CAPS] =" */
    {0x3Eu, 0, 0xFEu, 7}, {0x4Bu, 0, 0xFDu, 7}, {0x45u, 0, 0xFBu, 7}, {0x4Au, 0, 0xF7u, 7},
    {0x59u, 0, 0xEFu, 7}, {0x5Au, 0, 0xDFu, 7}, {0x55u, 0, 0x7Fu, 7},

    /* Pave numerique */
    {0x70u, 0, 0xFBu, 7}, {0x69u, 0, 0xDFu, 0}, {0x72u, 0, 0xBFu, 2}, {0x7Au, 0, 0x7Fu, 0},
    {0x6Bu, 0, 0xF7u, 2}, {0x73u, 0, 0xFBu, 0}, {0x74u, 0, 0xFDu, 2}, {0x6Cu, 0, 0xFEu, 0},
    {0x75u, 0, 0xFEu, 7}, {0x7Du, 0, 0xFDu, 3}, {0x7Bu, 0, 0xF7u, 3}, {0x71u, 0, 0xFBu, 4},
    {0x4Au, 1, 0xF7u, 7}, {0x5Au, 1, 0xDFu, 7},
};

#define KEYMAP_COUNT (sizeof(s_keyMap) / sizeof(s_keyMap[0]))

void oric_keyboard_init(void)
{
    oric_keyboard_clear();
    memcpy(s_customPad, s_presetFleches, sizeof(s_customPad));
    apply_active_pad_preset();
}

void oric_keyboard_clear(void)
{
    kbdState.count = 0;
    nesState.count = 0;
}

static const KeyMapEntry *lookup_key(uint8_t sc, bool ext)
{
    uint8_t ext_u = ext ? 1u : 0u;
    for (size_t i = 0; i < KEYMAP_COUNT; i++) {
        if (s_keyMap[i].sc == sc && s_keyMap[i].ext == ext_u) {
            return &s_keyMap[i];
        }
    }
    return NULL;
}

void oric_keyboard_apply_event(const Ps2KeyEvent *ev)
{
    if (!ev || ev->code == 0u) {
        return;
    }

    if (!ev->pressed) {
        for (uint8_t i = 0; i < kbdState.count; i++) {
            if (kbdState.keys[i].sc == ev->code &&
                kbdState.keys[i].ext == ev->extended &&
                kbdState.keys[i].source == ev->source) {
                for (uint8_t j = i; j + 1u < kbdState.count; j++) {
                    kbdState.keys[j] = kbdState.keys[j + 1u];
                }
                kbdState.count--;
                break;
            }
        }
        return;
    }

    const KeyMapEntry *km = lookup_key(ev->code, ev->extended);
    if (!km) {
        return;
    }

    for (uint8_t i = 0; i < kbdState.count; i++) {
        if (kbdState.keys[i].sc == ev->code &&
            kbdState.keys[i].ext == ev->extended &&
            kbdState.keys[i].source == ev->source) {
            return;
        }
    }

    if (kbdState.count < ORIC_MAX_PRESSED_KEYS) {
        OricKeyEntry *e = &kbdState.keys[kbdState.count++];
        e->colonne = km->col;
        e->ligne   = km->row;
        e->sc      = ev->code;
        e->ext     = ev->extended;
        e->source  = ev->source;
    }
}

void oric_keyboard_pad(uint32_t pad_mask)
{
    nesState.count = 0;

    for (uint8_t n = 0; n < PAD_BTN_COUNT; n++) {
        if (s_tablePad[n][0] > 7u || s_tablePad[n][1] > 7u) {
            continue;
        }
        if ((pad_mask & (1u << n)) != 0u && nesState.count < ORIC_MAX_PRESSED_KEYS) {
            uint8_t col_idx = s_tablePad[n][0] & 7u;
            uint8_t row_idx = s_tablePad[n][1] & 7u;
            nesState.keys[nesState.count].colonne = s_colMasks[col_idx];
            nesState.keys[nesState.count].ligne   = row_idx;
            nesState.keys[nesState.count].sc      = 0;
            nesState.keys[nesState.count].ext     = false;
            nesState.keys[nesState.count].source  = 2u;
            nesState.count++;
        }
    }
}

typedef struct {
    uint8_t     col;
    uint8_t     row;
    const char *name;
} OricKeyName;

static const OricKeyName s_oricKeysFixed[] = {
    {255, 255, "AUCUN"},
    {  0,   4, "ESPACE"},
    {  5,   7, "RETURN"},
    {  4,   4, "L-SHIFT"},
    {  4,   7, "R-SHIFT"},
    {  4,   2, "CTRL"},
    {  5,   1, "ESC"},
    {  4,   5, "FCT"},
    {  5,   5, "DEL"},
    {  3,   4, "HAUT"},
    {  6,   4, "BAS"},
    {  5,   4, "GAUCHE"},
    {  7,   4, "DROITE"},
    {  5,   6, "A"}, {  2,   2, "B"}, {  7,   2, "C"}, {  7,   1, "D"},
    {  3,   6, "E"}, {  3,   1, "F"}, {  2,   6, "G"}, {  1,   6, "H"},
    {  1,   5, "I"}, {  0,   1, "J"}, {  0,   3, "K"}, {  1,   7, "L"},
    {  0,   2, "M"}, {  1,   0, "N"}, {  2,   5, "O"}, {  3,   5, "P"},
    {  6,   1, "Q"}, {  2,   1, "R"}, {  6,   6, "S"}, {  1,   1, "T"},
    {  0,   5, "U"}, {  3,   0, "V"}, {  7,   6, "W"}, {  6,   0, "X"},
    {  0,   6, "Y"}, {  5,   2, "Z"},
    {  2,   7, "0"}, {  5,   0, "1"}, {  6,   2, "2"}, {  7,   0, "3"},
    {  3,   2, "4"}, {  2,   0, "5"}, {  1,   2, "6"}, {  0,   0, "7"},
    {  0,   7, "8"}, {  1,   3, "9"},
    {  1,   4, ","}, {  2,   4, "."}, {  2,   3, ";"}, {  3,   7, "/"},
    {  3,   3, "-"}, {  7,   7, "="}, {  7,   5, "["}, {  6,   5, "]"},
    {  6,   3, "\\"}, { 7,   3, "'"}
};

#define ORIC_KEY_LIST_COUNT (sizeof(s_oricKeysFixed) / sizeof(s_oricKeysFixed[0]))

const char *oric_keyboard_key_name(uint8_t col_idx, uint8_t row_idx)
{
    if (col_idx > 7u || row_idx > 7u) {
        return "AUCUN";
    }
    for (size_t i = 0; i < ORIC_KEY_LIST_COUNT; i++) {
        if (s_oricKeysFixed[i].col == col_idx && s_oricKeysFixed[i].row == row_idx) {
            return s_oricKeysFixed[i].name;
        }
    }
    return "TOUCHE";
}

bool oric_keyboard_scancode_to_matrix(uint8_t sc, bool ext, uint8_t *col_idx, uint8_t *row_idx)
{
    const KeyMapEntry *km = lookup_key(sc, ext);
    if (!km) {
        return false;
    }
    for (uint8_t c = 0; c < 8u; c++) {
        if (s_colMasks[c] == km->col) {
            *col_idx = c;
            *row_idx = km->row;
            return true;
        }
    }
    return false;
}

void oric_keyboard_set_pad_key(uint8_t pad_idx, uint8_t col_idx, uint8_t row_idx)
{
    if (pad_idx >= PAD_BTN_COUNT) {
        return;
    }
    s_padPreset = 0u;
    s_customPad[pad_idx][0] = col_idx;
    s_customPad[pad_idx][1] = row_idx;
    s_tablePad[pad_idx][0]  = col_idx;
    s_tablePad[pad_idx][1]  = row_idx;
}

void oric_keyboard_get_pad_key(uint8_t pad_idx, uint8_t *col_idx, uint8_t *row_idx)
{
    if (pad_idx >= PAD_BTN_COUNT) {
        *col_idx = 255u;
        *row_idx = 255u;
        return;
    }
    *col_idx = s_tablePad[pad_idx][0];
    *row_idx = s_tablePad[pad_idx][1];
}

void oric_keyboard_cycle_pad_key(uint8_t pad_idx, int delta)
{
    if (pad_idx >= PAD_BTN_COUNT) {
        return;
    }
    uint8_t cur_c = s_tablePad[pad_idx][0];
    uint8_t cur_r = s_tablePad[pad_idx][1];
    int idx = 0;
    for (size_t i = 0; i < ORIC_KEY_LIST_COUNT; i++) {
        if (s_oricKeysFixed[i].col == cur_c && s_oricKeysFixed[i].row == cur_r) {
            idx = (int)i;
            break;
        }
    }
    int cnt = (int)ORIC_KEY_LIST_COUNT;
    idx = (idx + cnt + delta) % cnt;
    memcpy(s_customPad, s_tablePad, sizeof(s_customPad));
    oric_keyboard_set_pad_key(pad_idx, s_oricKeysFixed[idx].col, s_oricKeysFixed[idx].row);
}

void oric_keyboard_set_pad_preset(uint8_t preset)
{
    if (preset > 4u) {
        preset = 0u;
    }
    s_padPreset = preset;
    apply_active_pad_preset();
}

uint8_t oric_keyboard_get_pad_preset(void)
{
    return s_padPreset;
}
