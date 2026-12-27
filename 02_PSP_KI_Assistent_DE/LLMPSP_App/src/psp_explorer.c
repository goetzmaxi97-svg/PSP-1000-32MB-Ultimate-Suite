#include "psp_explorer.h"
#include "psp_ge_ui.h"
#include <pspdebug.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    char name[64];
    int is_dir;
    unsigned int size;
} ExpEntry;

#define MAX_EXP_ENTRIES 64

static int exp_open = 0;
static int exp_images_only = 0;
static int focus_pane = 1; /* 0 = Linke Laufwerksspalte (Oben/Unten), 1 = Rechte Dateiliste (Oben/Unten) */
static int drive_idx = 0;
static const char *drives[4] = { "ms0:/", "ef0:/", "disc0:/", "flash0:/" };
static const char *drive_labels[4] = { "MemoryStick", "PSPgo Int.", "UMD-Disc", "Flash0" };

static char cur_path[256] = "ms0:/";
static ExpEntry entries[MAX_EXP_ENTRIES];
static int entry_count = 0;
static int sel_idx = 0;
static int scroll_top = 0;

static void exp_round_rect(int x, int y, int w, int h, u32 col) {
    if (w < 4 || h < 4) { psp_ge_fill_rect(x, y, w, h, col); return; }
    psp_ge_fill_rect(x + 2, y, w - 4, h, col);
    psp_ge_fill_rect(x + 1, y + 1, w - 2, h - 2, col);
    psp_ge_fill_rect(x, y + 2, w, h - 4, col);
}

static int has_image_ext(const char *name) {
    size_t l = strlen(name);
    if (l < 4) return 0;
    const char *ext = name + l - 4;
    if (strcasecmp(ext, ".jpg") == 0 || strcasecmp(ext, ".png") == 0 ||
        strcasecmp(ext, ".bmp") == 0 || strcasecmp(ext, ".gif") == 0) return 1;
    if (l >= 5 && strcasecmp(name + l - 5, ".jpeg") == 0) return 1;
    return 0;
}

static void load_directory(const char *path) {
    snprintf(cur_path, sizeof(cur_path), "%s", path);
    entry_count = 0;
    sel_idx = 0;
    scroll_top = 0;

    snprintf(entries[0].name, 64, "..");
    entries[0].is_dir = 1;
    entries[0].size = 0;
    entry_count = 1;

    SceUID dfd = sceIoDopen(cur_path);
    if (dfd < 0) return;

    SceIoDirent dir;
    memset(&dir, 0, sizeof(dir));
    while (sceIoDread(dfd, &dir) > 0 && entry_count < MAX_EXP_ENTRIES) {
        if (strcmp(dir.d_name, ".") == 0 || strcmp(dir.d_name, "..") == 0) continue;
        int is_d = FIO_S_ISDIR(dir.d_stat.st_mode) ? 1 : 0;
        if (!is_d && exp_images_only && !has_image_ext(dir.d_name)) continue;

        snprintf(entries[entry_count].name, 64, "%s", dir.d_name);
        entries[entry_count].is_dir = is_d;
        entries[entry_count].size = (unsigned int)dir.d_stat.st_size;
        entry_count++;
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);
}

void explorer_open(int filter_images_only, const char *start_dir) {
    exp_open = 1;
    exp_images_only = filter_images_only;
    drive_idx = 0;
    focus_pane = 1;
    if (start_dir && start_dir[0]) {
        SceUID test = sceIoDopen(start_dir);
        if (test >= 0) {
            sceIoDclose(test);
            load_directory(start_dir);
            return;
        }
    }
    load_directory("ms0:/");
}

int explorer_is_open(void) { return exp_open; }

void explorer_move(int dx, int dy) {
    if (!exp_open) return;

    /* Links / Rechts wechselt zwischen Laufwerksspalte (links) und Dateiliste (rechts) */
    if (dx < 0) {
        focus_pane = 0;
        return;
    }
    if (dx > 0) {
        focus_pane = 1;
        return;
    }

    /* Hoch / Runter steuert je nach aktiver Spalte Laufwerke ODER Dateien */
    if (dy != 0) {
        if (focus_pane == 0) {
            drive_idx = (drive_idx + dy + 4) % 4;
            load_directory(drives[drive_idx]);
        } else if (entry_count > 0) {
            sel_idx = (sel_idx + dy + entry_count) % entry_count;
            if (sel_idx < scroll_top) scroll_top = sel_idx;
            if (sel_idx >= scroll_top + 11) scroll_top = sel_idx - 10;
        }
    }
}

void explorer_go_up(void) {
    if (!exp_open) return;
    size_t len = strlen(cur_path);
    if (len <= 5) {
        exp_open = 0;
        return;
    }
    if (cur_path[len - 1] == '/') cur_path[--len] = '\0';
    char *slash = strrchr(cur_path, '/');
    if (slash) {
        *(slash + 1) = '\0';
        load_directory(cur_path);
    } else {
        exp_open = 0;
    }
}

int explorer_press_x(char *out_prompt, size_t max_len) {
    if (!exp_open) return 0;

    /* Wenn Laufwerksspalte aktiv: Laufwerk laden & Fokus in rechte Dateiliste setzen */
    if (focus_pane == 0) {
        load_directory(drives[drive_idx]);
        focus_pane = 1;
        return 0;
    }

    if (entry_count == 0) return 0;
    ExpEntry *e = &entries[sel_idx];

    if (strcmp(e->name, "..") == 0) {
        explorer_go_up();
        return 0;
    }

    char full[320];
    size_t cl = strlen(cur_path);
    if (cl > 0 && cur_path[cl - 1] == '/') snprintf(full, sizeof(full), "%s%s", cur_path, e->name);
    else snprintf(full, sizeof(full), "%s/%s", cur_path, e->name);

    if (e->is_dir) {
        strcat(full, "/");
        load_directory(full);
        return 0;
    }

    exp_open = 0;
    if (exp_images_only || has_image_ext(e->name)) {
        snprintf(out_prompt, max_len, "bild datei %s", full);
    } else {
        snprintf(out_prompt, max_len, "datei pfad %s", full);
    }
    return 1;
}

static void exp_str(int x, int y, const char *s, u32 fg, u32 bg) {
    pspDebugScreenSetBackColor(bg);
    for (int i = 0; s[i]; ++i) pspDebugScreenPutChar(x + i * 7, y, fg, (unsigned char)s[i]);
}

void explorer_render(void) {
    if (!exp_open) return;

    u32 win_bg  = 0xFF1E1B18u;
    u32 bar_bg  = 0xFFE8731Au;
    u32 side_bg = 0xFF161311u;
    u32 addr_bg = 0xFF2B2622u;

    /* Abgerundetes Windows-Explorer-Fenster */
    exp_round_rect(14, 16, 452, 238, 0xFF66584Cu);
    exp_round_rect(15, 17, 450, 236, win_bg);

    /* Abgerundete Titelzeile */
    exp_round_rect(17, 19, 446, 14, bar_bg);
    exp_str(24, 22, exp_images_only ? "PSP Explorer - Bild waehlen" : "PSP Datei-Explorer", 0xFFFFFFFFu, bar_bg);
    exp_str(330, 22, "[</>] Spalte [X] Oeffnen", 0xFFFFEECCu, bar_bg);

    /* Abgerundete Adressleiste */
    exp_round_rect(18, 35, 444, 13, addr_bg);
    char addr_txt[72];
    snprintf(addr_txt, sizeof(addr_txt), "Adresse: %.52s", cur_path);
    exp_str(24, 38, addr_txt, 0xFF99E6FFu, addr_bg);

    /* Linke Spalte: Speicherbereiche / Laufwerke (Oben/Unten steuerbar) */
    exp_round_rect(18, 50, 102, 200, side_bg);
    exp_str(24, 54, focus_pane == 0 ? "> SPEICHER" : "  SPEICHER", focus_pane == 0 ? 0xFF66D9FFu : 0xFFFFD54Fu, side_bg);

    for (int d = 0; d < 4; ++d) {
        int dy = 68 + d * 24;
        int is_cur = (d == drive_idx);
        u32 dbg = is_cur ? (focus_pane == 0 ? 0xFFE8731Au : 0xFF3D3228u) : side_bg;
        if (is_cur) exp_round_rect(21, dy - 2, 96, 20, dbg);
        exp_str(25, dy, drives[d], is_cur ? 0xFFFFFFFFu : 0xFF88CCFFu, dbg);
        exp_str(25, dy + 9, drive_labels[d], is_cur ? 0xFFFFEECCu : 0xFF888888u, dbg);
    }

    /* Rechte Spalte: Ordner & Dateien */
    exp_str(126, 54, focus_pane == 1 ? "> Name" : "  Name", focus_pane == 1 ? 0xFF66D9FFu : 0xFFAAAAAAu, win_bg);
    exp_str(395, 54, "Groesse", 0xFFAAAAAAu, win_bg);
    psp_ge_fill_rect(124, 64, 336, 1, 0xFF3A322Cu);

    for (int row = 0; row < 11; ++row) {
        int idx = scroll_top + row;
        if (idx >= entry_count) break;
        int ry = 68 + row * 16;
        int is_sel = (idx == sel_idx && focus_pane == 1);
        u32 rbg = is_sel ? 0xFFE8731Au : win_bg;
        u32 rfg = is_sel ? 0xFFFFFFFFu : (entries[idx].is_dir ? 0xFF66D9FFu : 0xFFE6ECF2u);

        if (is_sel) exp_round_rect(123, ry - 1, 338, 14, rbg);

        char line[64];
        if (entries[idx].is_dir) {
            snprintf(line, sizeof(line), "[DIR] %.30s", entries[idx].name);
            exp_str(127, ry + 2, line, rfg, rbg);
            exp_str(395, ry + 2, "<ORDNER>", rfg, rbg);
        } else {
            snprintf(line, sizeof(line), "      %.30s", entries[idx].name);
            exp_str(127, ry + 2, line, rfg, rbg);
            char sz[16];
            if (entries[idx].size >= 1024 * 1024) snprintf(sz, sizeof(sz), "%u MB", entries[idx].size / (1024 * 1024));
            else if (entries[idx].size >= 1024) snprintf(sz, sizeof(sz), "%u KB", entries[idx].size / 1024);
            else snprintf(sz, sizeof(sz), "%u B", entries[idx].size);
            exp_str(395, ry + 2, sz, rfg, rbg);
        }
    }
}
