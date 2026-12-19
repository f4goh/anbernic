#include "config_menu.h"
#include "amiga_config.h"
#include "input_sdl2.h"
#include "video_sdl2.h"

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "uae.h"
#include "disk.h"
#include "filesys.h"
#include "gui.h"
#include "inputdevice.h"

#include <SDL2/SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MENU_W 480
#define MENU_H 320
#define MENU_COLS (MENU_W / 8)
#define MENU_ROWS (MENU_H / 8)

/* Colors (ARGB8888) */
#define COL_BG        0xFF0E1420U
#define COL_HEADER_BG 0xFF1E3A6EU
#define COL_TAB_ACT   0xFF2B5BB5U
#define COL_TAB_IDLE  0xFF162238U
#define COL_SEL_BG    0xFF254D96U
#define COL_STATUS_BG 0xFF151D2EU
#define COL_FG        0xFFE8EEF8U
#define COL_DIM       0xFF8CA0C0U
#define COL_ACCENT    0xFFFFC857U
#define COL_OK        0xFF5CE08AU
#define COL_ERR       0xFFFF6B6BU

static uint32_t s_menu_fb[MENU_W * MENU_H];
static void apply_dh0_to_prefs(struct uae_prefs *p);

/* Compact 8x8 ASCII font (0x20..0x7E) */
static const uint8_t s_font8x8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00}, /* '!' */
    {0x36,0x36,0x00,0x00,0x00,0x00,0x00,0x00}, /* '"' */
    {0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00}, /* '#' */
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0x00}, /* '$' */
    {0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0x00}, /* '%' */
    {0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0x00}, /* '&' */
    {0x06,0x06,0x03,0x00,0x00,0x00,0x00,0x00}, /* '\'' */
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0x00}, /* '(' */
    {0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0x00}, /* ')' */
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, /* '*' */
    {0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00}, /* '+' */
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x06}, /* ',' */
    {0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00}, /* '-' */
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00}, /* '.' */
    {0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0x00}, /* '/' */
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00}, /* '0' */
    {0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0x00}, /* '1' */
    {0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0x00}, /* '2' */
    {0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0x00}, /* '3' */
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0x00}, /* '4' */
    {0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0x00}, /* '5' */
    {0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0x00}, /* '6' */
    {0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0x00}, /* '7' */
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0x00}, /* '8' */
    {0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0x00}, /* '9' */
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00}, /* ':' */
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x06}, /* ';' */
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0x00}, /* '<' */
    {0x00,0x00,0x3F,0x00,0x00,0x3F,0x00,0x00}, /* '=' */
    {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00}, /* '>' */
    {0x1E,0x33,0x30,0x18,0x0C,0x00,0x0C,0x00}, /* '?' */
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0x00}, /* '@' */
    {0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0x00}, /* 'A' */
    {0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0x00}, /* 'B' */
    {0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0x00}, /* 'C' */
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0x00}, /* 'D' */
    {0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0x00}, /* 'E' */
    {0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0x00}, /* 'F' */
    {0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0x00}, /* 'G' */
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0x00}, /* 'H' */
    {0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00}, /* 'I' */
    {0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0x00}, /* 'J' */
    {0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0x00}, /* 'K' */
    {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0x00}, /* 'L' */
    {0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0x00}, /* 'M' */
    {0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0x00}, /* 'N' */
    {0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0x00}, /* 'O' */
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0x00}, /* 'P' */
    {0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0x00}, /* 'Q' */
    {0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0x00}, /* 'R' */
    {0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0x00}, /* 'S' */
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0x00}, /* 'T' */
    {0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0x00}, /* 'U' */
    {0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0x00}, /* 'V' */
    {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00}, /* 'W' */
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0x00}, /* 'X' */
    {0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0x00}, /* 'Y' */
    {0x7F,0x63,0x31,0x18,0x4C,0x66,0x7F,0x00}, /* 'Z' */
    {0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0x00}, /* '[' */
    {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0x00}, /* '\\' */
    {0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0x00}, /* ']' */
    {0x08,0x1C,0x36,0x63,0x00,0x00,0x00,0x00}, /* '^' */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF}, /* '_' */
    {0x0C,0x0C,0x18,0x00,0x00,0x00,0x00,0x00}, /* '`' */
    {0x00,0x00,0x1E,0x30,0x3E,0x33,0x6E,0x00}, /* 'a' */
    {0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0x00}, /* 'b' */
    {0x00,0x00,0x1E,0x33,0x03,0x33,0x1E,0x00}, /* 'c' */
    {0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0x00}, /* 'd' */
    {0x00,0x00,0x1E,0x33,0x3F,0x03,0x1E,0x00}, /* 'e' */
    {0x1C,0x36,0x06,0x0F,0x06,0x06,0x0F,0x00}, /* 'f' */
    {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x1F}, /* 'g' */
    {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0x00}, /* 'h' */
    {0x0C,0x00,0x0E,0x0C,0x0C,0x0C,0x1E,0x00}, /* 'i' */
    {0x30,0x00,0x30,0x30,0x30,0x33,0x33,0x1E}, /* 'j' */
    {0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0x00}, /* 'k' */
    {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00}, /* 'l' */
    {0x00,0x00,0x33,0x7F,0x7F,0x6B,0x63,0x00}, /* 'm' */
    {0x00,0x00,0x1F,0x33,0x33,0x33,0x33,0x00}, /* 'n' */
    {0x00,0x00,0x1E,0x33,0x33,0x33,0x1E,0x00}, /* 'o' */
    {0x00,0x00,0x3B,0x66,0x66,0x3E,0x06,0x0F}, /* 'p' */
    {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x78}, /* 'q' */
    {0x00,0x00,0x3B,0x6E,0x66,0x06,0x0F,0x00}, /* 'r' */
    {0x00,0x00,0x3E,0x03,0x1E,0x30,0x1F,0x00}, /* 's' */
    {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0x00}, /* 't' */
    {0x00,0x00,0x33,0x33,0x33,0x33,0x6E,0x00}, /* 'u' */
    {0x00,0x00,0x33,0x33,0x33,0x1E,0x0C,0x00}, /* 'v' */
    {0x00,0x00,0x63,0x6B,0x7F,0x7F,0x36,0x00}, /* 'w' */
    {0x00,0x00,0x63,0x36,0x1C,0x36,0x63,0x00}, /* 'x' */
    {0x00,0x00,0x33,0x33,0x33,0x3E,0x30,0x1F}, /* 'y' */
    {0x00,0x00,0x3F,0x19,0x0C,0x26,0x3F,0x00}, /* 'z' */
    {0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0x00}, /* '{' */
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, /* '|' */
    {0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0x00}, /* '}' */
    {0x6E,0x3B,0x00,0x00,0x00,0x00,0x00,0x00}  /* '~' */
};

static void fill_rect(int x, int y, int w, int h, uint32_t col)
{
    for (int py = y; py < y + h && py < MENU_H; py++) {
        if (py < 0) continue;
        for (int px = x; px < x + w && px < MENU_W; px++) {
            if (px < 0) continue;
            s_menu_fb[py * MENU_W + px] = col;
        }
    }
}

static void draw_char(int x, int y, char c, uint32_t fg, uint32_t bg)
{
    if (c < 0x20 || c > 0x7E) c = '?';
    const uint8_t *g = s_font8x8[c - 0x20];
    for (int row = 0; row < 8; row++) {
        int py = y + row;
        if (py < 0 || py >= MENU_H) continue;
        uint8_t bits = g[row];
        for (int col = 0; col < 8; col++) {
            int px = x + col;
            if (px < 0 || px >= MENU_W) continue;
            if (bits & (1u << col)) {
                s_menu_fb[py * MENU_W + px] = fg;
            } else if (bg != 0) {
                s_menu_fb[py * MENU_W + px] = bg;
            }
        }
    }
}

static void draw_text(int col, int row, const char *s, uint32_t fg, uint32_t bg)
{
    int x = col * 8;
    int y = row * 8;
    while (*s && col < MENU_COLS) {
        draw_char(x, y, *s++, fg, bg);
        x += 8;
        col++;
    }
}

static void draw_line_bg(int row, uint32_t bg)
{
    fill_rect(0, row * 8, MENU_W, 8, bg);
}

static const char *base_name(const char *path)
{
    if (!path || !path[0]) return "(Vide)";
    const char *p = strrchr(path, '/');
    return p ? (p + 1) : path;
}

/* ---------------- File Browser ---------------- */
typedef enum {
    BROWSE_NONE = 0,
    BROWSE_DF0,
    BROWSE_DF1,
    BROWSE_DH0,
    BROWSE_ROM,
    BROWSE_EXT_ROM
} BrowseTarget;

typedef struct {
    char name[256];
    bool is_dir;
} FileEntry;

#define MAX_FILES 512
static FileEntry    s_files[MAX_FILES];
static int          s_file_count = 0;
static int          s_file_sel   = 0;
static int          s_file_scroll = 0;
static char         s_browse_dir[512] = ".";
static BrowseTarget s_browse_target = BROWSE_NONE;
static char         s_status[64] = "A:Valider  B:Retour  L1/R1:Onglet";

static bool has_ext_ci(const char *name, const char *ext)
{
    size_t nl = strlen(name), el = strlen(ext);
    if (nl < el) return false;
    return strcasecmp(name + nl - el, ext) == 0;
}

static bool match_target_ext(const char *name, BrowseTarget t)
{
    switch (t) {
        case BROWSE_DF0:
        case BROWSE_DF1:
            return has_ext_ci(name, ".adf");
        case BROWSE_DH0:
            return has_ext_ci(name, ".hdf");
        case BROWSE_ROM:
        case BROWSE_EXT_ROM:
            return has_ext_ci(name, ".rom") || has_ext_ci(name, ".bin");
        default:
            return false;
    }
}

static int cmp_entries(const void *a, const void *b)
{
    const FileEntry *ea = (const FileEntry *)a;
    const FileEntry *eb = (const FileEntry *)b;
    if (strcmp(ea->name, "..") == 0) return -1;
    if (strcmp(eb->name, "..") == 0) return 1;
    if (ea->is_dir != eb->is_dir) return ea->is_dir ? -1 : 1;
    return strcasecmp(ea->name, eb->name);
}

static void scan_dir(const char *dir, BrowseTarget t)
{
    s_file_count = 0;
    s_file_sel = 0;
    s_file_scroll = 0;

    DIR *d = opendir(dir);
    if (!d) {
        snprintf(s_browse_dir, sizeof(s_browse_dir), ".");
        d = opendir(".");
        if (!d) return;
    }

    /* Always add parent .. */
    snprintf(s_files[s_file_count].name, sizeof(s_files[0].name), "..");
    s_files[s_file_count].is_dir = true;
    s_file_count++;

    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && s_file_count < MAX_FILES) {
        if (ent->d_name[0] == '.') continue;
        char full[768];
        snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        bool is_dir = S_ISDIR(st.st_mode);
        if (!is_dir && !match_target_ext(ent->d_name, t)) continue;
        snprintf(s_files[s_file_count].name, sizeof(s_files[0].name), "%s", ent->d_name);
        s_files[s_file_count].is_dir = is_dir;
        s_file_count++;
    }
    closedir(d);

    if (s_file_count > 1) {
        qsort(&s_files[1], (size_t)(s_file_count - 1), sizeof(FileEntry), cmp_entries);
    }
}

static void open_browser(BrowseTarget t)
{
    s_browse_target = t;
    if (g_amiga_cfg.last_dir[0]) {
        snprintf(s_browse_dir, sizeof(s_browse_dir), "%s", g_amiga_cfg.last_dir);
    } else {
        snprintf(s_browse_dir, sizeof(s_browse_dir), ".");
    }
    scan_dir(s_browse_dir, t);
}

static void apply_selected_file(const char *fullpath, bool runtime)
{
    switch (s_browse_target) {
        case BROWSE_DF0:
            snprintf(g_amiga_cfg.df0_path, sizeof(g_amiga_cfg.df0_path), "%s", fullpath);
            if (runtime && strlen(fullpath) < sizeof(changed_prefs.df[0])) {
                disk_eject(0);
                disk_insert(0, fullpath);
                snprintf(changed_prefs.df[0], sizeof(changed_prefs.df[0]), "%s", fullpath);
                snprintf(s_status, sizeof(s_status), "DF0 insere (sans reboot)!");
            } else {
                snprintf(s_status, sizeof(s_status), "DF0: %s", base_name(fullpath));
            }
            break;
        case BROWSE_DF1:
            snprintf(g_amiga_cfg.df1_path, sizeof(g_amiga_cfg.df1_path), "%s", fullpath);
            if (runtime) {
                disk_eject(1);
                disk_insert(1, fullpath);
                snprintf(changed_prefs.df[1], sizeof(changed_prefs.df[1]), "%s", fullpath);
                snprintf(s_status, sizeof(s_status), "DF1 insere (sans reboot)!");
            } else {
                snprintf(s_status, sizeof(s_status), "DF1: %s", base_name(fullpath));
            }
            break;
        case BROWSE_DH0:
            snprintf(g_amiga_cfg.dh0_path, sizeof(g_amiga_cfg.dh0_path), "%s", fullpath);
            snprintf(s_status, sizeof(s_status), runtime ? "DH0 pret (Reset requis)" : "DH0 selectionne");
            break;
        case BROWSE_ROM:
            snprintf(g_amiga_cfg.rom_path, sizeof(g_amiga_cfg.rom_path), "%s", fullpath);
            snprintf(s_status, sizeof(s_status), runtime ? "ROM prete (Reset requis)" : "ROM selectionnee");
            break;
        case BROWSE_EXT_ROM:
            snprintf(g_amiga_cfg.ext_rom_path, sizeof(g_amiga_cfg.ext_rom_path), "%s", fullpath);
            snprintf(s_status, sizeof(s_status), "ROM Ext selectionnee");
            break;
        default:
            break;
    }
    snprintf(g_amiga_cfg.last_dir, sizeof(g_amiga_cfg.last_dir), "%s", s_browse_dir);
    s_browse_target = BROWSE_NONE;
}

/* ---------------- Tabs & Menu ---------------- */
enum {
    TAB_MAIN = 0,
    TAB_MACHINE,
    TAB_INPUT_AUDIO,
    TAB_HELP,
    TAB_COUNT
};

static int s_tab = TAB_MAIN;
static int s_row[TAB_COUNT] = {0, 0, 0, 0};

static int tab_item_count(int tab)
{
    switch (tab) {
        case TAB_MAIN:        return 11;
        case TAB_MACHINE:     return 5;
        case TAB_INPUT_AUDIO: return 7;
        case TAB_HELP:        return 1;
        default:              return 1;
    }
}

static void draw_menu(bool runtime)
{
    fill_rect(0, 0, MENU_W, MENU_H, COL_BG);

    /* Header */
    fill_rect(0, 0, MENU_W, 24, COL_HEADER_BG);
    draw_text(1, 1, "AMIGA EMULATOR (SDL2) - PC & ANBERNIC RG40XX H", COL_ACCENT, 0);

    if (s_browse_target != BROWSE_NONE) {
        const char *title = "CHOISIR UN FICHIER";
        if (s_browse_target == BROWSE_DF0) title = "CHOISIR DISQUETTE DF0 (.ADF)";
        else if (s_browse_target == BROWSE_DF1) title = "CHOISIR DISQUETTE DF1 (.ADF)";
        else if (s_browse_target == BROWSE_DH0) title = "CHOISIR DISQUE DUR DH0 (.HDF)";
        else if (s_browse_target == BROWSE_ROM) title = "CHOISIR ROM KICKSTART (.ROM/.BIN)";
        else if (s_browse_target == BROWSE_EXT_ROM) title = "CHOISIR ROM ETENDUE (.ROM/.BIN)";

        draw_line_bg(4, COL_TAB_ACT);
        draw_text(1, 4, title, COL_FG, 0);
        char dir_line[60];
        snprintf(dir_line, sizeof(dir_line), "Dir: %.52s", s_browse_dir);
        draw_text(1, 6, dir_line, COL_DIM, 0);

        int vis = 26;
        if (s_file_sel < s_file_scroll) s_file_scroll = s_file_sel;
        if (s_file_sel >= s_file_scroll + vis) s_file_scroll = s_file_sel - vis + 1;

        for (int i = 0; i < vis; i++) {
            int idx = s_file_scroll + i;
            if (idx >= s_file_count) break;
            int r = 8 + i;
            bool sel = (idx == s_file_sel);
            if (sel) draw_line_bg(r, COL_SEL_BG);
            char line[60];
            if (s_files[idx].is_dir) {
                snprintf(line, sizeof(line), " [DIR] %.50s", s_files[idx].name);
                draw_text(1, r, line, sel ? COL_ACCENT : COL_OK, 0);
            } else {
                snprintf(line, sizeof(line), "       %.50s", s_files[idx].name);
                draw_text(1, r, line, sel ? COL_FG : COL_DIM, 0);
            }
        }

        fill_rect(0, (MENU_ROWS - 2) * 8, MENU_W, 16, COL_STATUS_BG);
        draw_text(1, MENU_ROWS - 2, "A/Entree: Ouvrir/Selectionner   B/Echap: Annuler", COL_DIM, 0);
        video_sdl2_present_menu(s_menu_fb, MENU_W, MENU_H);
        return;
    }

    /* Tab bar */
    static const char *tab_names[TAB_COUNT] = {
        " DISQUES ", " MODELE/ROM ", " AUDIO/PAD ", " AIDE "
    };
    int tx = 1;
    for (int t = 0; t < TAB_COUNT; t++) {
        uint32_t bg = (t == s_tab) ? COL_TAB_ACT : COL_TAB_IDLE;
        int len = (int)strlen(tab_names[t]);
        fill_rect(tx * 8, 4 * 8, len * 8, 12, bg);
        draw_text(tx, 4, tab_names[t], (t == s_tab) ? COL_ACCENT : COL_DIM, 0);
        tx += len + 1;
    }

    /* Body */
    int r0 = 7;
    char buf[64];
    int sel = s_row[s_tab];

    if (s_tab == TAB_MAIN) {
        const char *items[11];
        char l0[64], l1[64], l3[64], l5[64], l7[64];
        snprintf(l0, sizeof(l0), runtime ? ">> REPRENDRE L'EMULATION (sans reboot)" : ">> DEMARRER L'AMIGA");
        snprintf(l1, sizeof(l1), "DF0: %s", base_name(g_amiga_cfg.df0_path));
        snprintf(l3, sizeof(l3), "DF1: %s", base_name(g_amiga_cfg.df1_path));
        snprintf(l5, sizeof(l5), "DH0: %s", base_name(g_amiga_cfg.dh0_path));
        snprintf(l7, sizeof(l7), "Vitesse Disquette: %s", g_amiga_cfg.turbo_floppy ? "Turbo (400%)" : "Normale (100%)");

        items[0]  = l0;
        items[1]  = l1;
        items[2]  = "  Ejecter DF0:";
        items[3]  = l3;
        items[4]  = "  Ejecter DF1:";
        items[5]  = l5;
        items[6]  = "  Ejecter DH0:";
        items[7]  = l7;
        items[8]  = "Reset Chaud (Warm Reset)";
        items[9]  = "Reset Froid (Cold Reset)";
        items[10] = "Quitter l'emulateur";

        for (int i = 0; i < 11; i++) {
            int row = r0 + i * 2;
            if (i == sel) draw_line_bg(row, COL_SEL_BG);
            uint32_t col = (i == 0) ? COL_OK : (i == sel ? COL_ACCENT : COL_FG);
            snprintf(buf, sizeof(buf), "%c %.56s", (i == sel) ? '>' : ' ', items[i]);
            draw_text(1, row, buf, col, 0);
        }
    } else if (s_tab == TAB_MACHINE) {
        char m0[64], m1[64], m2[64];
        snprintf(m0, sizeof(m0), "Modele: %s", amiga_model_name(g_amiga_cfg.model));
        snprintf(m1, sizeof(m1), "ROM Kickstart: %s", base_name(g_amiga_cfg.rom_path));
        snprintf(m2, sizeof(m2), "ROM Etendue:   %s", base_name(g_amiga_cfg.ext_rom_path));
        const char *items[5] = {
            m0, m1, m2, "Detection auto ROM (./roms/)", "Sauvegarder config (amiga.cfg)"
        };
        for (int i = 0; i < 5; i++) {
            int row = r0 + i * 2;
            if (i == sel) draw_line_bg(row, COL_SEL_BG);
            snprintf(buf, sizeof(buf), "%c %.56s", (i == sel) ? '>' : ' ', items[i]);
            draw_text(1, row, buf, (i == sel) ? COL_ACCENT : COL_FG, 0);
        }
        draw_text(1, 20, "Note: Changer modele/ROM en cours de partie", COL_DIM, 0);
        draw_text(1, 22, "necessite un Reset Froid pour prendre effet.", COL_DIM, 0);
    } else if (s_tab == TAB_INPUT_AUDIO) {
        char c0[64], c1[64], c2[64], c3[64], c4[64], c5[64];
        snprintf(c0, sizeof(c0), "Sensibilite Souris Analogique: %d / 10", g_amiga_cfg.mouse_sensitivity);
        snprintf(c1, sizeof(c1), "Port Joystick: %s", g_amiga_cfg.swap_joy_mouse ? "Port 1" : "Port 2 (Standard)");
        snprintf(c2, sizeof(c2), "Audio Muet: %s", g_amiga_cfg.audio_mute ? "Oui" : "Non");
        snprintf(c3, sizeof(c3), "Volume Audio: %d%%", g_amiga_cfg.audio_volume);
        snprintf(c4, sizeof(c4), "Frequence Audio: %d Hz", g_amiga_cfg.audio_freq);
        snprintf(c5, sizeof(c5), "Frameskip: %d", g_amiga_cfg.frameskip);
        const char *items[7] = {
            c0, c1, c2, c3, c4, c5, "Sauvegarder config (amiga.cfg)"
        };
        for (int i = 0; i < 7; i++) {
            int row = r0 + i * 2;
            if (i == sel) draw_line_bg(row, COL_SEL_BG);
            snprintf(buf, sizeof(buf), "%c %.56s", (i == sel) ? '>' : ' ', items[i]);
            draw_text(1, row, buf, (i == sel) ? COL_ACCENT : COL_FG, 0);
        }
    } else {
        draw_text(1, 7,  "ANBERNIC RG40XX H :", COL_ACCENT, 0);
        draw_text(1, 9,  "  D-Pad          : Joystick Amiga (Port 2)", COL_FG, 0);
        draw_text(1, 11, "  Bouton A / X   : Bouton Fire Joystick", COL_FG, 0);
        draw_text(1, 13, "  Stick Gauche   : Emulation Souris Amiga", COL_FG, 0);
        draw_text(1, 15, "  L1 / B         : Clic Gauche Souris", COL_FG, 0);
        draw_text(1, 17, "  R1 / Y         : Clic Droit Souris", COL_FG, 0);
        draw_text(1, 19, "  MENU / SEL+STA : Ouvrir ce menu (sans reboot)", COL_OK, 0);
        draw_text(1, 22, "PC (CLAVIER & SOURIS) :", COL_ACCENT, 0);
        draw_text(1, 24, "  F12 / Home     : Ouvrir ce menu", COL_FG, 0);
        draw_text(1, 26, "  F11 / Clic     : Capturer/Liberer souris PC", COL_FG, 0);
        draw_text(1, 28, "  Fleches+RCtrl  : Joystick Port 2 (secours)", COL_FG, 0);
    }

    /* Status & Footer */
    fill_rect(0, (MENU_ROWS - 3) * 8, MENU_W, 24, COL_STATUS_BG);
    uint32_t st_col = (strncmp(s_status, "ERREUR", 6) == 0 || strncmp(s_status, "Erreur", 6) == 0) ? COL_ERR : COL_OK;
    draw_text(1, MENU_ROWS - 3, s_status, st_col, 0);
    draw_text(1, MENU_ROWS - 1, "L1/R1:Onglet  A:Valider  Gauche/Droite:Regler  B:Retour", COL_DIM, 0);

    video_sdl2_present_menu(s_menu_fb, MENU_W, MENU_H);
}

bool config_menu_run(bool runtime)
{
    if (!runtime && getenv("AMIGA_AUTOSTART") != NULL) {
        return true;
    }
    if (runtime) {
        snprintf(s_status, sizeof(s_status), "Pause - DF0: modifiable sans reboot");
    } else {
        snprintf(s_status, sizeof(s_status), "Configurez et lancez l'Amiga");
    }

    bool done = false;
    bool keep_running = true;
    bool need_redraw = true;
    input_sdl2_reset_menu_state();

    while (!done) {
        if (need_redraw) {
            draw_menu(runtime);
            need_redraw = false;
        }
        MenuNavAction act = input_sdl2_poll_menu();
        if (act != MENU_NAV_NONE) {
            need_redraw = true;
        }

        if (act == MENU_NAV_QUIT) {
            keep_running = false;
            uae_quit();
            break;
        }

        if (s_browse_target != BROWSE_NONE) {
            if (act == MENU_NAV_UP && s_file_sel > 0) s_file_sel--;
            else if (act == MENU_NAV_DOWN && s_file_sel + 1 < s_file_count) s_file_sel++;
            else if (act == MENU_NAV_BACK) s_browse_target = BROWSE_NONE;
            else if (act == MENU_NAV_OK && s_file_count > 0) {
                FileEntry *fe = &s_files[s_file_sel];
                if (fe->is_dir) {
                    if (strcmp(fe->name, "..") == 0) {
                        char resolved[512];
                        char parent[600];
                        snprintf(parent, sizeof(parent), "%s/..", s_browse_dir);
                        if (realpath(parent, resolved)) {
                            snprintf(s_browse_dir, sizeof(s_browse_dir), "%s", resolved);
                        }
                    } else {
                        char next[768];
                        if (strcmp(s_browse_dir, "/") == 0)
                            snprintf(next, sizeof(next), "/%s", fe->name);
                        else
                            snprintf(next, sizeof(next), "%s/%s", s_browse_dir, fe->name);
                        snprintf(s_browse_dir, sizeof(s_browse_dir), "%s", next);
                    }
                    scan_dir(s_browse_dir, s_browse_target);
                } else {
                    char full[768];
                    snprintf(full, sizeof(full), "%s/%s", s_browse_dir, fe->name);
                    apply_selected_file(full, runtime);
                }
            }
            SDL_Delay(16);
            continue;
        }

        if (act == MENU_NAV_TAB_PREV) {
            s_tab = (s_tab + TAB_COUNT - 1) % TAB_COUNT;
        } else if (act == MENU_NAV_TAB_NEXT) {
            s_tab = (s_tab + 1) % TAB_COUNT;
        } else if (act == MENU_NAV_BACK && runtime) {
            done = true;
            break;
        } else if (act == MENU_NAV_UP) {
            int n = tab_item_count(s_tab);
            s_row[s_tab] = (s_row[s_tab] + n - 1) % n;
        } else if (act == MENU_NAV_DOWN) {
            int n = tab_item_count(s_tab);
            s_row[s_tab] = (s_row[s_tab] + 1) % n;
        } else if (act == MENU_NAV_LEFT || act == MENU_NAV_RIGHT || act == MENU_NAV_OK) {
            int dir = (act == MENU_NAV_LEFT) ? -1 : 1;
            int r = s_row[s_tab];

            if (s_tab == TAB_MAIN && act == MENU_NAV_OK) {
                switch (r) {
                    case 0:
                        if (!runtime && (g_amiga_cfg.rom_path[0] == '\0' || access(g_amiga_cfg.rom_path, R_OK) != 0)) {
                            amiga_config_auto_rom(&g_amiga_cfg);
                        }
                        if (!runtime && (g_amiga_cfg.rom_path[0] == '\0' || access(g_amiga_cfg.rom_path, R_OK) != 0)) {
                            snprintf(s_status, sizeof(s_status), "ERREUR: ROM Kickstart introuvable! (./roms/)");
                        } else {
                            done = true;
                        }
                        break;
                    case 1: open_browser(BROWSE_DF0); break;
                    case 2:
                        g_amiga_cfg.df0_path[0] = '\0';
                        if (runtime) { disk_eject(0); changed_prefs.df[0][0] = '\0'; }
                        snprintf(s_status, sizeof(s_status), "DF0 ejecte");
                        break;
                    case 3: open_browser(BROWSE_DF1); break;
                    case 4:
                        g_amiga_cfg.df1_path[0] = '\0';
                        if (runtime) { disk_eject(1); changed_prefs.df[1][0] = '\0'; }
                        snprintf(s_status, sizeof(s_status), "DF1 ejecte");
                        break;
                    case 5: open_browser(BROWSE_DH0); break;
                    case 6:
                        g_amiga_cfg.dh0_path[0] = '\0';
                        snprintf(s_status, sizeof(s_status), "DH0 ejecte");
                        break;
                    case 7:
                        g_amiga_cfg.turbo_floppy = !g_amiga_cfg.turbo_floppy;
                        break;
                    case 8:
                        if (runtime) { uae_reset(0); done = true; }
                        break;
                    case 9:
                        if (runtime) {
                            amiga_config_apply_to_prefs(&g_amiga_cfg, &changed_prefs, true);
                            apply_dh0_to_prefs(&changed_prefs);
                            uae_reset(1);
                            done = true;
                        }
                        break;
                    case 10:
                        keep_running = false;
                        done = true;
                        if (runtime) uae_quit();
                        break;
                }
            } else if (s_tab == TAB_MAIN && r == 7 && (act == MENU_NAV_LEFT || act == MENU_NAV_RIGHT)) {
                g_amiga_cfg.turbo_floppy = !g_amiga_cfg.turbo_floppy;
            } else if (s_tab == TAB_MACHINE) {
                if (r == 0) {
                    g_amiga_cfg.model = (AmigaModel)(((int)g_amiga_cfg.model + dir + AMIGA_MODEL_COUNT) % AMIGA_MODEL_COUNT);
                    g_amiga_cfg.rom_path[0] = '\0';
                    amiga_config_auto_rom(&g_amiga_cfg);
                } else if (r == 1 && act == MENU_NAV_OK) {
                    open_browser(BROWSE_ROM);
                } else if (r == 2 && act == MENU_NAV_OK) {
                    open_browser(BROWSE_EXT_ROM);
                } else if (r == 3 && act == MENU_NAV_OK) {
                    g_amiga_cfg.rom_path[0] = '\0';
                    g_amiga_cfg.ext_rom_path[0] = '\0';
                    amiga_config_auto_rom(&g_amiga_cfg);
                    snprintf(s_status, sizeof(s_status), g_amiga_cfg.rom_path[0] ? "ROM detectee!" : "Aucune ROM trouvee");
                } else if (r == 4 && act == MENU_NAV_OK) {
                    amiga_config_save(&g_amiga_cfg, "amiga.cfg");
                    snprintf(s_status, sizeof(s_status), "Configuration sauvee (amiga.cfg)");
                }
            } else if (s_tab == TAB_INPUT_AUDIO) {
                if (r == 0) {
                    g_amiga_cfg.mouse_sensitivity += dir;
                    if (g_amiga_cfg.mouse_sensitivity < 1) g_amiga_cfg.mouse_sensitivity = 1;
                    if (g_amiga_cfg.mouse_sensitivity > 10) g_amiga_cfg.mouse_sensitivity = 10;
                } else if (r == 1) {
                    g_amiga_cfg.swap_joy_mouse = !g_amiga_cfg.swap_joy_mouse;
                    if (runtime) {
                        changed_prefs.jport0 = g_amiga_cfg.swap_joy_mouse ? JSEM_JOYS : JSEM_MICE;
                        changed_prefs.jport1 = g_amiga_cfg.swap_joy_mouse ? JSEM_MICE : JSEM_JOYS;
                        inputdevice_updateconfig(&changed_prefs);
                    }
                } else if (r == 2) {
                    g_amiga_cfg.audio_mute = !g_amiga_cfg.audio_mute;
                    changed_prefs.produce_sound = g_amiga_cfg.audio_mute ? 0 : 2;
                } else if (r == 3) {
                    g_amiga_cfg.audio_volume += dir * 5;
                    if (g_amiga_cfg.audio_volume < 0) g_amiga_cfg.audio_volume = 0;
                    if (g_amiga_cfg.audio_volume > 100) g_amiga_cfg.audio_volume = 100;
                } else if (r == 4) {
                    static const int freqs[3] = { 22050, 44100, 48000 };
                    int idx = 1;
                    for (int i = 0; i < 3; i++) if (g_amiga_cfg.audio_freq == freqs[i]) idx = i;
                    idx = (idx + dir + 3) % 3;
                    g_amiga_cfg.audio_freq = freqs[idx];
                } else if (r == 5) {
                    g_amiga_cfg.frameskip = (g_amiga_cfg.frameskip + dir + 4) % 4;
                    changed_prefs.gfx_framerate = g_amiga_cfg.frameskip + 1;
                } else if (r == 6 && act == MENU_NAV_OK) {
                    amiga_config_save(&g_amiga_cfg, "amiga.cfg");
                    snprintf(s_status, sizeof(s_status), "Configuration sauvee (amiga.cfg)");
                }
            }
        }
        SDL_Delay(16);
    }

    return keep_running;
}

static void apply_dh0_to_prefs(struct uae_prefs *p)
{
    if (!p->mountinfo) {
        p->mountinfo = alloc_mountinfo();
    }
    while (nr_units(p->mountinfo) > 0) {
        kill_filesys_unit(p->mountinfo, 0);
    }
    if (!g_amiga_cfg.dh0_path[0]) return;

    int secs = 32, surf = 1, res = 2, bs = 512;
    FILE *f = fopen(g_amiga_cfg.dh0_path, "rb");
    if (f) {
        char magic[4] = {0};
        if (fread(magic, 1, 4, f) == 4 && memcmp(magic, "RDSK", 4) == 0) {
            secs = 0; surf = 0; res = 0;
        }
        fclose(f);
    }
    const char *err = add_filesys_unit(p->mountinfo, "DH0", NULL, g_amiga_cfg.dh0_path,
                                       0, secs, surf, res, bs, 0);
    if (err) {
        fprintf(stderr, "DH0 mount error: %s\n", err);
    }
}
/* ---------------- UAE GUI Callbacks ---------------- */
int gui_init(int foo)
{
    (void)foo;
    if (!config_menu_run(false)) {
        return -2; /* Quit cleanly */
    }
    amiga_config_apply_to_prefs(&g_amiga_cfg, &changed_prefs, true);
    apply_dh0_to_prefs(&changed_prefs);
    return 0;
}

int gui_update(void) { return 0; }
void gui_exit(void) {}
void gui_fps(int fps) { (void)fps; }
void gui_led(int led, int on) { (void)led; (void)on; }
void gui_filename(int num, const char *name) { (void)num; (void)name; }
void gui_handle_events(void) {}
void gui_changesettings(void) {}
void gui_update_gfx(void) {}
void gui_lock(void) {}
void gui_unlock(void) {}
void gui_message(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    vfprintf(stderr, format, ap);
    va_end(ap);
}
void gui_display(int shortcut) { (void)shortcut; }
