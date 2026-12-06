/*
 * Configurateur OSD Oric Atmos (40x28 dans ramMoni)
 * Pilotable a 100% a la manette Anbernic (D-Pad/Stick, A, B, L1, R1, MENU) et au clavier
 */

#include "config_menu.h"
#include "acia6551.h"
#include "arduino_hal.h"
#include "board_hw.h"
#include "bus.h"
#include "config.h"
#include "config_store.h"
#include "input.h"
#include "input_kbd.h"
#include "microdisc.h"
#include "monitor.h"
#include "oric_keyboard.h"
#include "ps2_kbd.h"
#include "tape.h"
#include "video.h"

#include <stdio.h>
#include <string.h>

#define CFG_TAB_COUNT   4
#define CFG_ROW_HEADER  0
#define CFG_ROW_TABS    1
#define CFG_ROW_BODY0   3
#define CFG_BODY_LINES  22
#define CFG_ROW_STATUS  26
#define CFG_ROW_HELP    27

typedef enum {
    TAB_FILES = 0,
    TAB_SETTINGS,
    TAB_SYSTEM,
    TAB_GAMEPAD
} CfgTab;

/* Actions Tab 0 (16 lignes, tient dans CFG_BODY_LINES=22) */
enum {
    ACT_PICK_DSK = 0,
    ACT_SAVE_DSK,
    ACT_EJECT_DSK,
    ACT_BOOT_DSK,
    ACT_PICK_TAP,
    ACT_EJECT_TAP,
    ACT_AUTOCLOAD,
    ACT_RESET_CLOAD,
    ACT_BMP,
    ACT_PSRAM_SAVE,
    ACT_PSRAM_LOAD,
    ACT_SD_SNAP_SAVE,
    ACT_SD_SNAP_LOAD,
    ACT_MONITOR,
    ACT_RESET_ORIC,
    ACT_QUIT_EMU,
    TAB_FILES_COUNT
};

/* Options Tab 1 */
enum {
    OPT_MACHINE = 0,
    OPT_AZERTY,
    OPT_PALETTE,
    OPT_AUDIO_MUTE,
    OPT_AUDIO_VOL,
    OPT_AUDIO_DC,
    OPT_UART_MODE,
    OPT_PAD_PRESET,
    OPT_SAVE_CFG,
    OPT_DEF_CFG,
    TAB_SETTINGS_COUNT
};

/* Tab 3 (Manette Anbernic 14 boutons + Preset + Sauver = 16 lignes) */
#define PAD_ROW_PRESET     PAD_BTN_COUNT
#define PAD_ROW_SAVE       (PAD_BTN_COUNT + 1u)
#define TAB_GAMEPAD_COUNT  (PAD_BTN_COUNT + 2u)

typedef enum {
    BROWSER_NONE = 0,
    BROWSER_TAP,
    BROWSER_DSK
} FileBrowserMode;

static uint8_t         s_curTab       = TAB_FILES;
static uint8_t         s_selRow[CFG_TAB_COUNT] = {0};
static bool            s_padCapture   = false;
static uint8_t         s_psramSlot    = 0;
static FileBrowserMode s_browserMode  = BROWSER_NONE;
static int             s_tapCount     = 0;
static int             s_tapSel       = 0;
static int             s_tapScroll    = 0;
static char            s_statusMsg[39] = "A:VALIDER  B:RETOUR  L1/R1:ONGLET";
static bool            s_statusOk     = true;

static void osd_set_line(uint8_t row, uint8_t paper, uint8_t ink, const char *txt)
{
    if (row >= ORIC_SCREEN_ROWS) {
        return;
    }
    uint8_t *line = &ramMoni[(size_t)row * ORIC_SCREEN_COLS];
    line[0] = (uint8_t)(0x10u | (paper & 0x07u));
    line[1] = (uint8_t)(ink & 0x07u);
    memset(&line[2], ' ', ORIC_SCREEN_COLS - 2u);
    if (txt) {
        for (size_t i = 0; txt[i] && i < ORIC_SCREEN_COLS - 2u; i++) {
            uint8_t ch = (uint8_t)txt[i];
            if (ch < 0x20u || ch >= 0x7Fu) {
                ch = ' ';
            }
            line[2u + i] = ch;
        }
    }
}

static void osd_status(bool ok, const char *msg)
{
    s_statusOk = ok;
    snprintf(s_statusMsg, sizeof(s_statusMsg), "%s", msg ? msg : "");
}

static void osd_draw_chrome(void)
{
    for (uint8_t r = 0; r < ORIC_SCREEN_ROWS; r++) {
        osd_set_line(r, 0u, 7u, "");
    }

#ifdef PLATFORM_ANBERNIC
    osd_set_line(CFG_ROW_HEADER, 4u, 7u, "   ORIC ATMOS - ANBERNIC RG40XX H     ");
#else
    osd_set_line(CFG_ROW_HEADER, 4u, 7u, "   ORIC ATMOS - PC LINUX (SDL2)       ");
#endif

    const char *tabs[CFG_TAB_COUNT] = {"1:FICH", "2:REGL", "3:SYST", "4:PAD "};
    uint8_t *trow = &ramMoni[(size_t)CFG_ROW_TABS * ORIC_SCREEN_COLS];
    trow[0] = 0x10u;
    trow[1] = 0x07u;
    memset(&trow[2], ' ', ORIC_SCREEN_COLS - 2u);
    size_t col = 2u;
    for (uint8_t t = 0; t < CFG_TAB_COUNT; t++) {
        bool active = (t == s_curTab);
        if (col + 9u < ORIC_SCREEN_COLS) {
            trow[col++] = active ? 0x13u : 0x14u;
            trow[col++] = active ? 0x00u : 0x07u;
            for (size_t k = 0; tabs[t][k] && col < ORIC_SCREEN_COLS; k++) {
                trow[col++] = (uint8_t)tabs[t][k];
            }
            trow[col++] = 0x10u;
        }
    }

    osd_set_line(CFG_ROW_STATUS, s_statusOk ? 2u : 1u, s_statusOk ? 0u : 7u, s_statusMsg);
    if (s_browserMode != BROWSER_NONE) {
        osd_set_line(CFG_ROW_HELP, 4u, 7u, "HAUT/BAS:CHOISIR  A:MONTER  B:ANNULER ");
    } else if (s_curTab == TAB_GAMEPAD) {
        osd_set_line(CFG_ROW_HELP, 4u, 7u, "G/D:TOUCHE  A:CAPTURER  L1/R1:ONGLET  ");
    } else {
        osd_set_line(CFG_ROW_HELP, 4u, 7u, "A:VALIDER  G/D:MODIF  L1/R1:ONGLET    ");
    }
}

static void draw_file_browser(void)
{
    const bool is_dsk = (s_browserMode == BROWSER_DSK);
    osd_set_line(CFG_ROW_BODY0, 0u, 3u, is_dsk ? "CHOIX DISQUETTE (.DSK):" : "CHOIX CASSETTE (.TAP):");

    if (s_tapCount <= 0) {
        osd_set_line(CFG_ROW_BODY0 + 2u, 0u, 1u,
                     is_dsk ? "Aucun fichier .DSK dans le dossier" : "Aucun fichier .TAP dans le dossier");
        return;
    }

    const int visible = 19;
    if (s_tapSel < s_tapScroll) {
        s_tapScroll = s_tapSel;
    }
    if (s_tapSel >= s_tapScroll + visible) {
        s_tapScroll = s_tapSel - visible + 1;
    }

    char (*list)[SD_MAX_FILENAME_LEN] = tape_shared_file_list();
    for (int i = 0; i < visible; i++) {
        int idx = s_tapScroll + i;
        if (idx >= s_tapCount) {
            break;
        }
        bool sel = (idx == s_tapSel);
        char line[40];
        snprintf(line, sizeof(line), "%c %-34.34s", sel ? '>' : ' ', list[idx]);
        osd_set_line((uint8_t)(CFG_ROW_BODY0 + 2u + i),
                     sel ? 4u : 0u,
                     sel ? 3u : 7u,
                     line);
    }
}

static void draw_tab_files(void)
{
    if (s_browserMode != BROWSER_NONE) {
        draw_file_browser();
        return;
    }

    const char *dsk = microdisc_disk_name(0u);
    const char *tap = tape_current_name();
    char line[40];
    snprintf(line, sizeof(line), "DSK:%-13.13s TAP:%-13.13s",
             (dsk && dsk[0]) ? dsk : "(aucune)",
             (tap && tap[0]) ? tap : "(aucune)");
    osd_set_line(CFG_ROW_BODY0, 0u, 6u, line);

    const char *labels[TAB_FILES_COUNT] = {
        "Choisir disquette (.DSK)",
        "Sauver disquette A:",
        "Ejecter disquette A:",
        "Boot Microdisc A: + Reset",
        "Choisir cassette (.TAP)",
        "Ejecter cassette",
        "Auto-CLOAD \"\"",
        "Reset + CLOAD \"\"",
        "Capture ecran (.BMP)",
        NULL,
        NULL,
        "Snap Fichier Sauver (save.sna)",
        "Snap Fichier Charger (save.sna)",
        "Ouvrir Moniteur / WozAsm (F3)",
        "Reset Oric Atmos (F2)",
        "Quitter Emulateur"
    };

    for (uint8_t i = 0; i < TAB_FILES_COUNT; i++) {
        char dyn[40];
        const char *txt = labels[i];
        if (i == ACT_PSRAM_SAVE) {
            snprintf(dyn, sizeof(dyn), "Snap RAM Sauver  <Slot %u>", (unsigned)s_psramSlot);
            txt = dyn;
        } else if (i == ACT_PSRAM_LOAD) {
            snprintf(dyn, sizeof(dyn), "Snap RAM Charger <Slot %u> (%s)",
                     (unsigned)s_psramSlot,
                     monitor_psram_slot_valid(s_psramSlot) ? "OK" : "Vide");
            txt = dyn;
        }
        bool sel = (s_selRow[TAB_FILES] == i);
        uint8_t ink = (i == ACT_QUIT_EMU) ? 1u : (sel ? 3u : 7u);
        snprintf(line, sizeof(line), "%c %.36s", sel ? '>' : ' ', txt);
        osd_set_line((uint8_t)(CFG_ROW_BODY0 + 2u + i),
                     sel ? 4u : 0u,
                     ink,
                     line);
    }
}

static const char * const kPalNames[4] = {"RGB", "Vert", "Ambre", "Mono"};
static const char * const kPadNames[5] = {"Perso", "Fleches", "ZQSD", "WASD", "IJKL"};

static void draw_tab_settings(void)
{
    OricConfig *cfg = config_get();
    char line[40];

    const char *uart_lbl = "OFF";
#ifdef PLATFORM_PC
    if (cfg->uart_mode == 1u) uart_lbl = "/dev/ttyUSB0";
    else if (cfg->uart_mode == 2u) uart_lbl = "/dev/ttyACM0";
    else if (cfg->uart_mode == 3u) uart_lbl = cfg->uart_dev;
#else
    uart_lbl = "N/A (Anbernic)";
#endif

    for (uint8_t i = 0; i < TAB_SETTINGS_COUNT; i++) {
        switch (i) {
            case OPT_MACHINE:
                snprintf(line, sizeof(line), "  Machine    : <%s>",
                         cfg->microdisc_mode ? "Microdisc DSK" : "Atmos Simple");
                break;
            case OPT_AZERTY:
                snprintf(line, sizeof(line), "  Clavier    : <%s>",
                         cfg->azerty_kbd ? "AZERTY FR" : "QWERTY US");
                break;
            case OPT_PALETTE:
                snprintf(line, sizeof(line), "  Palette    : <%s>",
                         kPalNames[cfg->video_palette & 3u]);
                break;
            case OPT_AUDIO_MUTE:
                snprintf(line, sizeof(line), "  Audio Mute : <%s>",
                         cfg->audio_mute ? "OUI" : "NON");
                break;
            case OPT_AUDIO_VOL:
                snprintf(line, sizeof(line), "  Volume AY  : <%u%%>",
                         (unsigned)cfg->audio_volume);
                break;
            case OPT_AUDIO_DC:
                snprintf(line, sizeof(line), "  Filtre DC  : <%s>",
                         cfg->audio_dc_filter ? "OUI" : "NON");
                break;
            case OPT_UART_MODE:
                snprintf(line, sizeof(line), "  UART 6551  : <%.20s>", uart_lbl);
                break;
            case OPT_PAD_PRESET:
                snprintf(line, sizeof(line), "  Manette    : <%s>",
                         kPadNames[cfg->pad_preset % 5u]);
                break;
            case OPT_SAVE_CFG:
                snprintf(line, sizeof(line), "  Sauver config (oric.cfg)");
                break;
            case OPT_DEF_CFG:
                snprintf(line, sizeof(line), "  Reinitialiser defauts");
                break;
            default:
                line[0] = '\0';
                break;
        }
        bool sel = (s_selRow[TAB_SETTINGS] == i);
        if (sel) {
            line[0] = '>';
        }
        osd_set_line((uint8_t)(CFG_ROW_BODY0 + 1u + i * 2u),
                     sel ? 4u : 0u,
                     sel ? 3u : 7u,
                     line);
    }
}

static void draw_tab_system(void)
{
    char line[40];

#ifdef PLATFORM_ANBERNIC
    osd_set_line(CFG_ROW_BODY0, 0u, 6u, "Plateforme: Anbernic RG40XX H (ARM64)");
#else
    osd_set_line(CFG_ROW_BODY0, 0u, 6u, "Plateforme: PC Linux (x86_64 SDL2)");
#endif

    snprintf(line, sizeof(line), "Clavier : %s", input_kbd_device_name());
    osd_set_line(CFG_ROW_BODY0 + 2u, 0u, 7u, line);

    snprintf(line, sizeof(line), "Manette : %s", input_is_ready() ? "PRETE" : "NON DETECTEE");
    osd_set_line(CFG_ROW_BODY0 + 4u, 0u, input_is_ready() ? 2u : 1u, line);

#ifdef PLATFORM_PC
    snprintf(line, sizeof(line), "UART6551: %s (%s)",
             acia_uart_get_device(),
             acia_uart_is_open() ? "OUVERT" : "FERME");
    osd_set_line(CFG_ROW_BODY0 + 6u, 0u, acia_uart_is_open() ? 2u : 7u, line);
#else
    osd_set_line(CFG_ROW_BODY0 + 6u, 0u, 7u, "UART6551: Desactive sur Anbernic");
#endif

    snprintf(line, sizeof(line), "Microdisc: %s  Piste:%u",
             microdisc_is_enabled() ? "ACTIF" : "INACTIF",
             (unsigned)microdisc_current_track());
    osd_set_line(CFG_ROW_BODY0 + 8u, 0u, 7u, line);

    const char *dsk = microdisc_disk_name(0u);
    snprintf(line, sizeof(line), "Disque A : %s", (dsk && dsk[0]) ? dsk : "(vide)");
    osd_set_line(CFG_ROW_BODY0 + 10u, 0u, 7u, line);

    const char *tap = tape_current_name();
    snprintf(line, sizeof(line), "Cassette : %s", (tap && tap[0]) ? tap : "(vide)");
    osd_set_line(CFG_ROW_BODY0 + 12u, 0u, 7u, line);

    osd_set_line(CFG_ROW_BODY0 + 15u, 0u, 3u, "Raccourcis clavier:");
    osd_set_line(CFG_ROW_BODY0 + 16u, 0u, 7u, "  F1:NMI  F2:Reset  F3:Moniteur");
    osd_set_line(CFG_ROW_BODY0 + 17u, 0u, 7u, "  F4/F11/F12 ou MENU: Config");
}

static const char * const s_padBtnLabels[PAD_BTN_COUNT] = {
    "HAUT  ", "BAS   ", "GAUCHE", "DROITE",
    "BTN A ", "BTN B ", "BTN X ", "BTN Y ",
    "BTN L1", "BTN R1", "BTN L2", "BTN R2",
    "SELECT", "START "
};

static void draw_tab_gamepad(void)
{
    osd_set_line(CFG_ROW_BODY0, 0u, 3u, "MAPPING MANETTE ANBERNIC -> ORIC:");

    char line[40];
    for (uint8_t r = 0u; r < PAD_BTN_COUNT; r++) {
        uint8_t col_idx = 255u, row_idx = 255u;
        oric_keyboard_get_pad_key(r, &col_idx, &row_idx);
        bool sel = (s_selRow[TAB_GAMEPAD] == r);

        if (sel && s_padCapture) {
            snprintf(line, sizeof(line), "> %s : <APPUYEZ TOUCHE>", s_padBtnLabels[r]);
            osd_set_line((uint8_t)(CFG_ROW_BODY0 + 2u + r), 1u, 3u, line);
        } else {
            snprintf(line, sizeof(line), "%c %s : <%s>",
                     sel ? '>' : ' ',
                     s_padBtnLabels[r],
                     oric_keyboard_key_name(col_idx, row_idx));
            osd_set_line((uint8_t)(CFG_ROW_BODY0 + 2u + r),
                         sel ? 4u : 0u,
                         sel ? 3u : 7u,
                         line);
        }
    }

    uint8_t preset = oric_keyboard_get_pad_preset();
    bool sel_pre = (s_selRow[TAB_GAMEPAD] == PAD_ROW_PRESET);
    snprintf(line, sizeof(line), "%c Preset rapide : <%s>",
             sel_pre ? '>' : ' ', kPadNames[preset % 5u]);
    osd_set_line((uint8_t)(CFG_ROW_BODY0 + 17u), sel_pre ? 4u : 0u, sel_pre ? 3u : 6u, line);

    bool sel_sav = (s_selRow[TAB_GAMEPAD] == PAD_ROW_SAVE);
    snprintf(line, sizeof(line), "%c Sauver config (oric.cfg)", sel_sav ? '>' : ' ');
    osd_set_line((uint8_t)(CFG_ROW_BODY0 + 19u), sel_sav ? 4u : 0u, sel_sav ? 3u : 2u, line);
}

static void osd_render(void)
{
    osd_draw_chrome();
    switch (s_curTab) {
        case TAB_FILES:    draw_tab_files();    break;
        case TAB_SETTINGS: draw_tab_settings(); break;
        case TAB_SYSTEM:   draw_tab_system();   break;
        case TAB_GAMEPAD:  draw_tab_gamepad();  break;
        default:           break;
    }
}

static void adjust_setting(int delta)
{
    OricConfig *cfg = config_get();
    uint8_t sel = s_selRow[TAB_SETTINGS];
    bool mode_changed = false;

    switch (sel) {
        case OPT_MACHINE:
            cfg->microdisc_mode = !cfg->microdisc_mode;
            mode_changed = true;
            break;
        case OPT_AZERTY:
            cfg->azerty_kbd = !cfg->azerty_kbd;
            break;
        case OPT_PALETTE:
            cfg->video_palette = (uint8_t)((cfg->video_palette + 4 + delta) % 4);
            break;
        case OPT_AUDIO_MUTE:
            cfg->audio_mute = !cfg->audio_mute;
            break;
        case OPT_AUDIO_VOL: {
            static const uint8_t kVols[4] = {25u, 50u, 75u, 100u};
            int idx = 3;
            for (int i = 0; i < 4; i++) {
                if (cfg->audio_volume == kVols[i]) {
                    idx = i;
                    break;
                }
            }
            idx = (idx + 4 + delta) % 4;
            cfg->audio_volume = kVols[idx];
            break;
        }
        case OPT_AUDIO_DC:
            cfg->audio_dc_filter = !cfg->audio_dc_filter;
            break;
        case OPT_UART_MODE:
#ifdef PLATFORM_PC
            cfg->uart_mode = (uint8_t)((cfg->uart_mode + 3 + delta) % 3);
#else
            osd_status(false, "UART 6551 NON SUPPORTE ANBERNIC");
            return;
#endif
            break;
        case OPT_PAD_PRESET:
            cfg->pad_preset = (uint8_t)((cfg->pad_preset + 5 + delta) % 5);
            break;
        default:
            return;
    }

    config_apply(cfg);
    if (mode_changed) {
        busResetMachine();
        osd_status(true, cfg->microdisc_mode ? "MODE MICRODISC + RESET OK"
                                             : "MODE ATMOS SIMPLE + RESET OK");
    } else if (sel == OPT_UART_MODE && cfg->uart_mode != 0u && !acia_uart_is_open()) {
        osd_status(false, "ERR OUVERTURE PORT SERIE");
    } else {
        osd_status(true, "REGLAGE APPLIQUE (NON SAUVE)");
    }
}

static void move_selection(int dir)
{
    if (s_browserMode != BROWSER_NONE && s_tapCount > 0) {
        s_tapSel = (s_tapSel + s_tapCount + dir) % s_tapCount;
        return;
    }
    if (s_curTab == TAB_FILES) {
        s_selRow[TAB_FILES] = (uint8_t)((s_selRow[TAB_FILES] + TAB_FILES_COUNT + dir) % TAB_FILES_COUNT);
    } else if (s_curTab == TAB_SETTINGS) {
        s_selRow[TAB_SETTINGS] = (uint8_t)((s_selRow[TAB_SETTINGS] + TAB_SETTINGS_COUNT + dir) % TAB_SETTINGS_COUNT);
    } else if (s_curTab == TAB_GAMEPAD) {
        s_selRow[TAB_GAMEPAD] = (uint8_t)((s_selRow[TAB_GAMEPAD] + TAB_GAMEPAD_COUNT + dir) % TAB_GAMEPAD_COUNT);
    }
}

static void adjust_horz(int dir)
{
    if (s_browserMode != BROWSER_NONE) {
        return;
    }
    if (s_curTab == TAB_SETTINGS) {
        adjust_setting(dir);
    } else if (s_curTab == TAB_GAMEPAD) {
        uint8_t row = s_selRow[TAB_GAMEPAD];
        if (row < PAD_BTN_COUNT) {
            oric_keyboard_cycle_pad_key(row, dir);
            OricConfig *cfg = config_get();
            cfg->pad_preset = 0u;
            osd_status(true, "TOUCHE MANETTE MODIFIEE (PERSO)");
        } else if (row == PAD_ROW_PRESET) {
            OricConfig *cfg = config_get();
            cfg->pad_preset = (uint8_t)((cfg->pad_preset + 5 + dir) % 5);
            oric_keyboard_set_pad_preset(cfg->pad_preset);
            osd_status(true, "PRESET MANETTE APPLIQUE");
        }
    } else if (s_curTab == TAB_FILES &&
               (s_selRow[TAB_FILES] == ACT_PSRAM_SAVE || s_selRow[TAB_FILES] == ACT_PSRAM_LOAD)) {
        s_psramSlot = (uint8_t)((s_psramSlot + 4 + dir) & 3);
    } else {
        s_curTab = (uint8_t)((s_curTab + CFG_TAB_COUNT + dir) % CFG_TAB_COUNT);
    }
}

/* Retourne false s'il faut quitter le configurateur */
static bool activate_row(void)
{
    if (s_curTab == TAB_FILES) {
        if (s_browserMode != BROWSER_NONE) {
            if (s_tapCount > 0 && s_tapSel >= 0 && s_tapSel < s_tapCount) {
                char (*list)[SD_MAX_FILENAME_LEN] = tape_shared_file_list();
                if (s_browserMode == BROWSER_DSK) {
                    if (microdisc_insert_disk(0u, list[s_tapSel])) {
                        s_browserMode = BROWSER_NONE;
                        OricConfig *cfg = config_get();
                        if (!cfg->microdisc_mode) {
                            cfg->microdisc_mode = true;
                            config_apply(cfg);
                            busResetMachine();
                            osd_status(true, ".DSK MONTEE + BOOT MICRODISC");
                        } else {
                            osd_status(true, ".DSK MONTEE EN A: (B:RETOUR)");
                        }
                    } else {
                        osd_status(false, "ERR: OUVERTURE/FORMAT .DSK");
                    }
                } else {
                    if (tape_insert_file(list[s_tapSel])) {
                        s_browserMode = BROWSER_NONE;
                        osd_status(true, "CASSETTE .TAP MONTEE");
                    } else {
                        osd_status(false, "ERR: OUVERTURE .TAP");
                    }
                }
            } else {
                s_browserMode = BROWSER_NONE;
            }
            return true;
        }

        switch (s_selRow[TAB_FILES]) {
            case ACT_PICK_DSK: {
                char (*list)[SD_MAX_FILENAME_LEN] = tape_shared_file_list();
                s_tapCount    = hal_sd_list_files(".dsk", list, SD_MAX_LIST_FILES, false);
                s_tapSel      = 0;
                s_tapScroll   = 0;
                s_browserMode = BROWSER_DSK;
                osd_status(s_tapCount > 0, s_tapCount > 0 ? "A:MONTER .DSK  B:ANNULER" : "AUCUN FICHIER .DSK");
                return true;
            }
            case ACT_SAVE_DSK:
                if (!microdisc_has_disk(0u)) {
                    osd_status(false, "AUCUNE DISQUETTE EN A:");
                } else if (microdisc_save_disk(0u)) {
                    osd_status(true, "DISQUETTE A: SAUVEE");
                } else {
                    osd_status(false, "ERR: SAUVEGARDE .DSK");
                }
                return true;
            case ACT_EJECT_DSK:
                microdisc_eject_disk(0u, true);
                osd_status(true, "DISQUETTE A: EJECTEE");
                return true;
            case ACT_BOOT_DSK: {
                if (!microdisc_has_disk(0u)) {
                    osd_status(false, "INSEREZ UNE .DSK D'ABORD");
                    return true;
                }
                OricConfig *cfg = config_get();
                cfg->microdisc_mode = true;
                config_apply(cfg);
                busResetMachine();
                return false;
            }
            case ACT_PICK_TAP: {
                char (*list)[SD_MAX_FILENAME_LEN] = tape_shared_file_list();
                s_tapCount    = hal_sd_list_files(".tap", list, SD_MAX_LIST_FILES, true);
                s_tapSel      = 0;
                s_tapScroll   = 0;
                s_browserMode = BROWSER_TAP;
                osd_status(s_tapCount > 0, s_tapCount > 0 ? "A:MONTER .TAP  B:ANNULER" : "AUCUN FICHIER .TAP");
                return true;
            }
            case ACT_EJECT_TAP:
                tape_reset();
                osd_status(true, "CASSETTE EJECTEE");
                return true;
            case ACT_AUTOCLOAD:
                if (!tape_is_active()) {
                    osd_status(false, "MONTEZ UN .TAP D'ABORD!");
                    return true;
                }
                busAutoType("CLOAD\"\"\r", 10u);
                return false;
            case ACT_RESET_CLOAD: {
                char saved_tap[SD_MAX_FILENAME_LEN];
                saved_tap[0] = '\0';
                if (tape_is_active()) {
                    snprintf(saved_tap, sizeof(saved_tap), "%s", tape_current_name());
                }
                OricConfig *cfg = config_get();
                if (cfg->microdisc_mode) {
                    cfg->microdisc_mode = false;
                    config_apply(cfg);
                }
                busResetMachine();
                if (saved_tap[0]) {
                    tape_insert_file(saved_tap);
                }
                busAutoType("CLOAD\"\"\r", 150u);
                return false;
            }
            case ACT_BMP: {
                char name[48];
                static uint8_t s_bmpSeq = 1u;
                snprintf(name, sizeof(name), "snap_%03u", (unsigned)s_bmpSeq++);
                if (monitor_save_bmp(name)) {
                    osd_status(true, "CAPTURE BMP SAUVEE");
                } else {
                    osd_status(false, "ERR: ECRITURE BMP");
                }
                return true;
            }
            case ACT_PSRAM_SAVE:
                if (monitor_save_snap_psram(s_psramSlot)) {
                    char msg[39];
                    snprintf(msg, sizeof(msg), "SNAP RAM SLOT %u SAUVE", (unsigned)s_psramSlot);
                    osd_status(true, msg);
                } else {
                    osd_status(false, "ERR: SNAP RAM");
                }
                return true;
            case ACT_PSRAM_LOAD:
                if (monitor_load_snap_psram(s_psramSlot)) {
                    return false;
                }
                osd_status(false, "SLOT RAM VIDE");
                return true;
            case ACT_SD_SNAP_SAVE:
                if (monitor_save_snap("save")) {
                    osd_status(true, "save.sna SAUVE");
                } else {
                    osd_status(false, "ERR: ECRITURE save.sna");
                }
                return true;
            case ACT_SD_SNAP_LOAD:
                if (monitor_load_snap("save")) {
                    return false;
                }
                osd_status(false, "ERR: LECTURE save.sna");
                return true;
            case ACT_MONITOR:
                monitorEnable(false);
                monitor_run();
                monitorEnable(true);
                osd_render();
                return true;
            case ACT_RESET_ORIC:
                busResetMachine();
                return false;
            case ACT_QUIT_EMU:
                platform_request_quit();
                return false;
            default:
                return true;
        }
    }

    if (s_curTab == TAB_SETTINGS) {
        switch (s_selRow[TAB_SETTINGS]) {
            case OPT_SAVE_CFG:
                if (config_save()) {
                    osd_status(true, "oric.cfg SAUVEGARDE");
                } else {
                    osd_status(false, "ERR: ECRITURE oric.cfg");
                }
                return true;
            case OPT_DEF_CFG: {
                OricConfig *cfg = config_get();
                config_set_defaults(cfg);
                config_apply(cfg);
                osd_status(true, "VALEURS PAR DEFAUT APPLIQUEES");
                return true;
            }
            default:
                adjust_setting(1);
                return true;
        }
    }

    if (s_curTab == TAB_GAMEPAD) {
        uint8_t row = s_selRow[TAB_GAMEPAD];
        if (row < PAD_BTN_COUNT) {
            s_padCapture = true;
            osd_status(true, "APPUYEZ TOUCHE CLAVIER (B/ESC:ANNUL)");
        } else if (row == PAD_ROW_PRESET) {
            adjust_horz(1);
        } else if (row == PAD_ROW_SAVE) {
            if (config_save()) {
                osd_status(true, "MAPPING + oric.cfg SAUVE");
            } else {
                osd_status(false, "ERR: ECRITURE oric.cfg");
            }
        }
    }
    return true;
}

void config_menu_run(void)
{
    s_browserMode = BROWSER_NONE;
    s_padCapture  = false;
    input_kbd_clear();
    oric_keyboard_clear();

    monitorEnable(true);
    osd_render();

    uint32_t padOld     = input_pad_state_mask();
    uint32_t repeatMask = 0u;
    uint32_t repeatUs   = 0u;
    bool     running    = true;

    while (running && !platform_should_quit()) {
        platform_ui_tick();
        bool dirty = false;

        uint32_t now = time_us_32();
        uint32_t pad = input_pad_state_mask();
        uint32_t pressed = pad & ~padOld;
        padOld = pad;

        /* Auto-repeat sur D-Pad Haut/Bas/Gauche/Droite */
        uint32_t dir_mask = pad & (PAD_BIT_UP | PAD_BIT_DOWN | PAD_BIT_LEFT | PAD_BIT_RIGHT);
        if (dir_mask != repeatMask) {
            repeatMask = dir_mask;
            repeatUs   = now + 320000u;
        } else if (dir_mask != 0u && (int32_t)(now - repeatUs) >= 0) {
            pressed |= dir_mask;
            repeatUs = now + 110000u;
        }

        if (pressed) {
            if (s_padCapture) {
                if (pressed & (PAD_BIT_B | PAD_BIT_MENU)) {
                    s_padCapture = false;
                    osd_status(true, "CAPTURE ANNULEE");
                    dirty = true;
                }
            } else {
                if (pressed & PAD_BIT_MENU) {
                    running = false;
                } else if (pressed & PAD_BIT_B) {
                    if (s_browserMode != BROWSER_NONE) {
                        s_browserMode = BROWSER_NONE;
                        osd_status(true, "RETOUR MENU");
                        dirty = true;
                    } else {
                        running = false;
                    }
                } else if (pressed & PAD_BIT_L1) {
                    s_browserMode = BROWSER_NONE;
                    s_curTab = (uint8_t)((s_curTab + CFG_TAB_COUNT - 1) % CFG_TAB_COUNT);
                    dirty = true;
                } else if (pressed & PAD_BIT_R1) {
                    s_browserMode = BROWSER_NONE;
                    s_curTab = (uint8_t)((s_curTab + 1) % CFG_TAB_COUNT);
                    dirty = true;
                } else if (pressed & PAD_BIT_UP) {
                    move_selection(-1);
                    dirty = true;
                } else if (pressed & PAD_BIT_DOWN) {
                    move_selection(1);
                    dirty = true;
                } else if (pressed & PAD_BIT_LEFT) {
                    adjust_horz(-1);
                    dirty = true;
                } else if (pressed & PAD_BIT_RIGHT) {
                    adjust_horz(1);
                    dirty = true;
                } else if (pressed & (PAD_BIT_A | PAD_BIT_START)) {
                    if (!activate_row()) {
                        running = false;
                    } else {
                        dirty = true;
                    }
                }
            }
        }

        Ps2KeyEvent ev;
        while (running && input_kbd_poll(&ev)) {
            if (!ev.pressed) {
                continue;
            }
            if (s_padCapture) {
                uint8_t row = s_selRow[TAB_GAMEPAD];
                if (ev.code == 0x76u && !ev.extended) {
                    s_padCapture = false;
                    osd_status(true, "CAPTURE ANNULEE");
                    dirty = true;
                    continue;
                }
                uint8_t col_idx = 0u, row_idx = 0u;
                if (oric_keyboard_scancode_to_matrix(ev.code, ev.extended, &col_idx, &row_idx)) {
                    if (row < PAD_BTN_COUNT) {
                        oric_keyboard_set_pad_key(row, col_idx, row_idx);
                        config_get()->pad_preset = 0u;
                        char msg[39];
                        snprintf(msg, sizeof(msg), "AFFECTE: %s", oric_keyboard_key_name(col_idx, row_idx));
                        osd_status(true, msg);
                    }
                    s_padCapture = false;
                } else {
                    osd_status(false, "TOUCHE NON MAPPABLE SUR ORIC");
                }
                dirty = true;
                continue;
            }

            if (ev.code == 0x76u || ev.code == 0x0Cu || ev.code == 0x78u || ev.code == 0x07u) {
                if (s_browserMode != BROWSER_NONE && ev.code == 0x76u) {
                    s_browserMode = BROWSER_NONE;
                    dirty = true;
                } else {
                    running = false;
                }
                break;
            } else if (ev.code == 0x0Du && !ev.extended) { /* TAB */
                s_browserMode = BROWSER_NONE;
                s_curTab = (uint8_t)((s_curTab + 1) % CFG_TAB_COUNT);
                dirty = true;
            } else if (ev.code == 0x75u && ev.extended) { /* UP */
                move_selection(-1);
                dirty = true;
            } else if (ev.code == 0x72u && ev.extended) { /* DOWN */
                move_selection(1);
                dirty = true;
            } else if (ev.code == 0x6Bu && ev.extended) { /* LEFT */
                adjust_horz(-1);
                dirty = true;
            } else if (ev.code == 0x74u && ev.extended) { /* RIGHT */
                adjust_horz(1);
                dirty = true;
            } else if (ev.code == 0x5Au || ev.code == 0x29u) { /* ENTER / SPACE */
                if (!activate_row()) {
                    running = false;
                } else {
                    dirty = true;
                }
            }
        }

        if (dirty && running) {
            osd_render();
        }
    }

    monitorEnable(false);
    input_kbd_clear();
    oric_keyboard_clear();
}
