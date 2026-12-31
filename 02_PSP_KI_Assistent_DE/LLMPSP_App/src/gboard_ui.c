#include <pspdisplay.h>
#include <psputility.h>
#include "gboard_ui.h"
#include "psp_ge_ui.h"
#include "psp_explorer.h"
#include "psp_settings.h"
static int key_flash_frames = 0;
#include <pspdebug.h>
#include <psprtc.h>
#include <string.h>
#include <stdio.h>

static void append_token_str(char *dst, size_t max_len, const char *add);
static int eq_icase(const char *a, const char *b) {
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

static const unsigned char bmp_shift[8]   = { 0x18,0x3C,0x7E,0xFF,0x3C,0x3C,0x3C,0x00 };
static const unsigned char bmp_bksp[8]    = { 0x1F,0x3F,0x6D,0xF3,0x6D,0x3F,0x1F,0x00 };
static const unsigned char bmp_enter[8]   = { 0x03,0x03,0x23,0x63,0xFF,0x60,0x20,0x00 };
static const unsigned char bmp_smile[8]   = { 0x3C,0x42,0xA5,0x81,0xA5,0x99,0x42,0x3C };
static const unsigned char bmp_heart[8]   = { 0x00,0x66,0xFF,0xFF,0x7E,0x3C,0x18,0x00 };
static const unsigned char bmp_thumb[8]   = { 0x0C,0x0C,0x0C,0x7E,0x7F,0x7F,0x7E,0x00 };
static const unsigned char bmp_fire[8]    = { 0x18,0x1C,0x3E,0x7E,0x76,0x66,0x3C,0x00 };
static const unsigned char bmp_star[8]    = { 0x18,0x18,0xFF,0x7E,0x3C,0x66,0x42,0x00 };
static const unsigned char bmp_bulb[8]    = { 0x3C,0x7E,0x7E,0x7E,0x3C,0x18,0x3C,0x18 };
static const unsigned char bmp_check[8]   = { 0x00,0x03,0x06,0x8C,0xD8,0x70,0x20,0x00 };
static const unsigned char bmp_rocket[8]  = { 0x18,0x3C,0x3C,0x7E,0x7E,0xFF,0x5A,0x24 };
static const unsigned char bmp_note[8]    = { 0x0F,0x09,0x09,0x09,0x39,0x7B,0x73,0x00 };
static const unsigned char bmp_mic[8]     = { 0x18,0x3C,0x3C,0x3C,0x5A,0x3C,0x18,0x3C };
static const unsigned char bmp_kb_down[8] = { 0x00,0x00,0xC3,0x66,0x3C,0x18,0x00,0x00 };
static const unsigned char bmp_kb_up[8]   = { 0x00,0x00,0x18,0x3C,0x66,0xC3,0x00,0x00 };
static const unsigned char ico_img_add[8] = { 0xFE,0x82,0x92,0x82,0xAA,0xD6,0xFE,0x00 };
static const unsigned char ico_clip[8]    = { 0x3C,0x42,0x5A,0x5A,0x5A,0x42,0x3C,0x00 };
static const unsigned char ico_img_gen[8] = { 0x7E,0x81,0x99,0xBD,0x81,0x7E,0x18,0x3C };
static const unsigned char ico_canvas[8]  = { 0x7C,0x46,0x42,0x5A,0x42,0x42,0x7E,0x00 };
static const unsigned char ico_bolt[8]    = { 0x18,0x30,0x60,0xFE,0x0C,0x18,0x30,0x00 };
static const unsigned char ico_timer[8]   = { 0x3C,0x18,0x7E,0x99,0x91,0x81,0x7E,0x00 };
static const unsigned char ico_tick[8]    = { 0x00,0x02,0x04,0x88,0x50,0x20,0x00,0x00 };
static const unsigned char __attribute__((unused)) ico_lock[8]    = { 0x3C,0x42,0x42,0xFF,0xE7,0xE7,0xFF,0x00 };

typedef struct { const char *tag; const unsigned char *bmp; u32 color; } EmojiDef;
static const EmojiDef emojis[] = {
    { ":)", bmp_smile, 0xFF00D7FFu }, { ":D", bmp_smile, 0xFF00FFFFu },
    { "<3", bmp_heart, 0xFF4444FFu }, { "+1", bmp_thumb, 0xFF00D7FFu },
    { "*f*", bmp_fire, 0xFF0077FFu }, { "*s*", bmp_star,  0xFF00E5FFu },
    { "*i*", bmp_bulb, 0xFF66FFFFu }, { "[v]", bmp_check, 0xFF55EE55u },
    { "*r*", bmp_rocket,0xFFFFAA33u}, { "*m*", bmp_note,  0xFFFF66CCu }
};
#define EMOJI_COUNT 10

static int gb_mode = 0, gb_shift = 1, gb_row = 1, gb_col = 3, gb_dirty = 1, kb_hidden = 0, gb_lang = 0;
static int ptt_recording = 0, ptt_level = 0, ptt_hw_ok = 1;
static char live_prompt_copy[256] = "";
static char sug_slots[3][20] = { "Status", "Uhrzeit", "Hilfe" };
static int sug_is_autocorrect = 0;

static int plus_open = 0, plus_idx = 0, active_engine_mode = 0, code_preset_idx = 0;
static const char *plus_titles[7] = {
    "Bilder hinzufuegen", "Dateien hinzufuegen", "Bilder erstellen",
    "Canvas", "Hydrogen", "Carbon", "Code & Skripte (25)"
};
static const unsigned char *plus_icons[7] = {
    ico_img_add, ico_clip, ico_img_gen, ico_canvas, ico_bolt, ico_timer, ico_canvas
};
static const char *code_presets[25] = {
    "schreibe python script", "schreibe sdr script", "schreibe psp c programm",
    "schreibe vfpu c code", "schreibe kernel prx code", "schreibe c++ code",
    "schreibe rust code", "schreibe golang code", "schreibe mips assembler",
    "schreibe arduino esp32 code", "schreibe micropython pico code", "schreibe bash script",
    "schreibe powershell script", "schreibe fastboot adb script", "schreibe javascript code",
    "schreibe typescript code", "schreibe html webseite", "schreibe css style",
    "schreibe sql datenbank", "schreibe json config", "schreibe yaml pipeline",
    "schreibe toml config", "schreibe cmake build", "schreibe dockerfile",
    "schreibe makefile"
};

static int side_open = 0, side_idx = 0;
static const char *side_titles[8] = {
    "+ Neuer Chat", "Gem: PSP & ARK-5 Profi", "Gem: Reise & Uebersetzer",
    "Gem: Story & Kreativ", "Gespeicherte Notizen", "Stimme: Katja / Conrad",
    "KI-Modell waehlen (.fhq4)", "Einstellungen"
};

static int model_picker_open = 0, model_picker_idx = 0, model_active_idx = 0, model_total = 1;
static char model_list[6][48] = { "model.fhq4" };

typedef struct { const char *typo; const char *fix; } AutoFix;
static const AutoFix gboard_typos[] = {
    { "wsa", "was" }, { "waurm", "warum" }, { "wi", "wie" }, { "udn", "und" },
    { "ihc", "ich" }, { "ncht", "nicht" }, { "nich", "nicht" }, { "kan", "kann" },
    { "kanst", "kannst" }, { "bitet", "bitte" }, { "dnake", "danke" }, { "hllao", "hallo" },
    { "ziet", "zeit" }, { "tastertur", "tastatur" }, { "rehcner", "rechner" }, { "hilf", "hilfe" }
};
#define TYPO_COUNT (sizeof(gboard_typos) / sizeof(gboard_typos[0]))

static const char *gboard_vocab[] = {
    "Was", "Wie", "Warum", "Wann", "Wo", "Wer", "Welche", "Kannst", "Erklaere",
    "Unterschied", "zwischen", "und", "oder", "ist", "sind", "der", "die", "das",
    "PSP", "ARK", "Akku", "Status", "Uhrzeit", "Hilfe", "Timer", "Notiz",
    "Wuerfel", "Muenze", "Rechner", "Hallo", "Danke", "Bitte", "System", "WLAN"
};
#define VOCAB_COUNT (sizeof(gboard_vocab) / sizeof(gboard_vocab[0]))

static const char *row0_abc_lo[11] = { "q","w","e","r","t","z","u","i","o","p","ue" };
static const char *row0_abc_hi[11] = { "Q","W","E","R","T","Z","U","I","O","P","Ue" };
static const char *row1_abc_lo[11] = { "a","s","d","f","g","h","j","k","l","oe","ae" };
static const char *row1_abc_hi[11] = { "A","S","D","F","G","H","J","K","L","Oe","Ae" };
static const char *row2_abc_lo[9]  = { "SHF","y","x","c","v","b","n","m","BSP" };
static const char *row2_abc_hi[9]  = { "SHF","Y","X","C","V","B","N","M","BSP" };
static const char *row0_123[11]    = { "1","2","3","4","5","6","7","8","9","0","%" };
static const char *row1_123[11]    = { "@","#","$","&","*","-","+","(",")","=","/" };
static const char *row2_123[9]     = { "SHF","!","\"","'",":",";","?","_","BSP" };

void gboard_set_models(const char names[][48], int count, int active) {
    if (count < 1) return;
    if (count > 6) count = 6;
    model_total = count;
    for (int i = 0; i < count; ++i) snprintf(model_list[i], 48, "%s", names[i]);
    model_active_idx = (active >= 0 && active < count) ? active : 0;
    model_picker_idx = model_active_idx;
    gb_dirty = 1; key_flash_frames = 3; key_flash_frames = 3;
}
const char *gboard_get_selected_model(void) { return model_list[model_picker_idx % model_total]; }
void gboard_toggle_plus_menu(void) { plus_open = !plus_open; if (plus_open) { plus_idx = -1; side_open = 0; model_picker_open = 0; } gb_dirty = 1; }
int gboard_is_plus_open(void) { return plus_open; }
void gboard_toggle_side_menu(void) { side_open = !side_open; if (side_open) { plus_open = 0; model_picker_open = 0; } gb_dirty = 1; }
int gboard_is_side_open(void) { return side_open || model_picker_open; }
int gboard_is_top_menu_selected(void) { return (gb_row == -3) || side_open || model_picker_open; }
int gboard_is_mic_focused(void) { return (gb_row == -2 && gb_col == (kb_hidden ? 3 : 2)); }
int gboard_is_hidden(void) { return kb_hidden; }
void gboard_set_hidden(int hidden) {
    kb_hidden = hidden ? 1 : 0;
    if (kb_hidden) { gb_row = -2; gb_col = 0; }
    else { gb_row = 1; gb_col = 5; }
    gb_dirty = 1;
}
int gboard_get_engine_mode(void) { return active_engine_mode; }
int gboard_get_chat_icon_sel(void) { return (gb_row == -4) ? (gb_col % 5) : -1; }
void gboard_set_ptt_recording(int active, int level, int hw_ok) { ptt_recording = active; ptt_level = level; ptt_hw_ok = hw_ok; gb_dirty = 1; }
void gboard_mark_dirty(void) { gb_dirty = 1; }
void gboard_init(void) { gb_mode = 0; gb_shift = 1; gb_row = 1; gb_col = 3; gb_dirty = 1; }
void gboard_toggle_shift(void) { gb_dirty = 1; gb_shift = !gb_shift; }

static int row_len(int r) {
    if (r == -4) return 5;
    if (r == -3) return 1;
    if (r == -2) return kb_hidden ? 4 : 3;
    if (r == -1) return 3;
    if (r == 0 || r == 1) return 11;
    if (r == 2) return 9;
    return 7;
}

void gboard_toggle_mode(int mode) { gb_dirty = 1; gb_mode = mode; if (gb_col >= row_len(gb_row)) gb_col = row_len(gb_row) - 1; }

static int key_center_x(int r, int c) {
    if (r == -4) return 24 + c * 18;
    if (r == -3) return 24;
    if (r == -2) return (c == 0) ? 200 : ((c == 1) ? 31 : 451);
    if (r == -1) return 80 + c * 160;
    if (r == 0 || r == 1) return 25 + c * 43;
    if (r == 2) {
        if (c == 0) return 34;
        if (c == 8) return 446;
        return 88 + (c - 1) * 50;
    }
    static const int r3_cx[7] = { 20, 60, 104, 230, 354, 392, 444 };
    return (c >= 0 && c < 7) ? r3_cx[c] : 230;
}

static int best_col_for_x(int r, int target_x) {
    int cnt = row_len(r);
    int best_c = 0, best_d = 9999;
    for (int c = 0; c < cnt; ++c) {
        int d = key_center_x(r, c) - target_x;
        if (d < 0) d = -d;
        if (d < best_d) { best_d = d; best_c = c; }
    }
    return best_c;
}

void gboard_move(int dx, int dy) {
    gb_dirty = 1;
    if (model_picker_open) { (void)dx; model_picker_idx = (model_picker_idx + dy + model_total) % model_total; return; }
    if (side_open) { (void)dx; side_idx = (side_idx + dy + 8) % 8; return; }
    if (plus_open) {
        (void)dx;
        if (plus_idx < 0) plus_idx = (dy > 0 ? 0 : 5);
        else plus_idx = (plus_idx + dy + 6) % 6;
        return;
    }

    if (kb_hidden) {
        if (dy > 0) {
            kb_hidden = 0;
            gb_row = 1;
            gb_col = 5;
            return;
        }
        if (dy < 0) {
            gb_row += dy;
            if (gb_row < -4) gb_row = -2;
        }
    } else if (dy != 0) {
        int cur_x = key_center_x(gb_row, gb_col);
        gb_row += dy;
        if (gb_row < -3) gb_row = 3;
        if (gb_row > 3)  gb_row = -1;
        gb_col = best_col_for_x(gb_row, cur_x);
    }
    int max_c = row_len(gb_row);
    if (gb_col >= max_c) gb_col = max_c - 1;
    if (gb_col < 0) gb_col = 0;
    if (dx != 0 && max_c > 1) gb_col = (gb_col + dx + max_c) % max_c;
}

static void extract_last_word(const char *prompt, char *out, size_t max_len, size_t *start_idx) {
    size_t len = strlen(prompt), i = len;
    while (i > 0 && prompt[i - 1] != ' ' && prompt[i - 1] != '.' && prompt[i - 1] != '!' && prompt[i - 1] != '?') i--;
    *start_idx = i;
    size_t wlen = len - i;
    if (wlen >= max_len) wlen = max_len - 1;
    memcpy(out, prompt + i, wlen);
    out[wlen] = '\0';
}

static void to_lower_str(const char *in, char *out, size_t max_len) {
    size_t i = 0;
    for (; in[i] && i + 1 < max_len; ++i) out[i] = (in[i] >= 'A' && in[i] <= 'Z') ? (char)(in[i] + 32) : in[i];
    out[i] = '\0';
}

void gboard_update_suggestions(const char *prompt) {
    snprintf(live_prompt_copy, sizeof(live_prompt_copy), "%s", prompt ? prompt : "");
    char cur[24], low[24]; size_t start_idx = 0;
    extract_last_word(live_prompt_copy, cur, sizeof(cur), &start_idx); to_lower_str(cur, low, sizeof(low));
    sug_is_autocorrect = 0;
    if (low[0] == '\0') { snprintf(sug_slots[0], 20, "Status"); snprintf(sug_slots[1], 20, "Uhrzeit"); snprintf(sug_slots[2], 20, "Hilfe"); gb_dirty = 1; return; }
    int filled = 0;
    for (size_t t = 0; t < TYPO_COUNT; ++t) {
        if (strcmp(low, gboard_typos[t].typo) == 0) {
            snprintf(sug_slots[0], 20, "%s", cur); snprintf(sug_slots[1], 20, "%s", gboard_typos[t].fix);
            if (cur[0] >= 'A' && cur[0] <= 'Z' && sug_slots[1][0] >= 'a' && sug_slots[1][0] <= 'z') sug_slots[1][0] -= 32;
            sug_is_autocorrect = 1; filled = 2; break;
        }
    }
    size_t qlen = strlen(low);
    for (size_t v = 0; v < VOCAB_COUNT && filled < 3; ++v) {
        char vlow[24]; to_lower_str(gboard_vocab[v], vlow, sizeof(vlow));
        if (strncmp(vlow, low, qlen) == 0) {
            int dup = 0;
            for (int f = 0; f < filled; ++f) if (eq_icase(sug_slots[f], gboard_vocab[v])) dup = 1;
            if (!dup) { snprintf(sug_slots[filled], 20, "%s", gboard_vocab[v]); filled++; }
        }
    }
    while (filled < 3) { snprintf(sug_slots[filled], 20, filled == 0 ? "%s" : (filled == 1 ? "und" : "ist"), cur); filled++; }
    gb_dirty = 1;
}

static void append_token_str(char *dst, size_t max_len, const char *add) {
    size_t l = strlen(dst), al = strlen(add);
    if (l + al + 1 < max_len) memcpy(dst + l, add, al + 1);
}

static void apply_autocorrect_if_needed(char *prompt, size_t max_len) {
    char cur[24], low[24]; size_t start_idx = 0;
    extract_last_word(prompt, cur, sizeof(cur), &start_idx); to_lower_str(cur, low, sizeof(low));
    for (size_t t = 0; t < TYPO_COUNT; ++t) {
        if (strcmp(low, gboard_typos[t].typo) == 0) {
            char fixed[24]; snprintf(fixed, sizeof(fixed), "%s", gboard_typos[t].fix);
            if (cur[0] >= 'A' && cur[0] <= 'Z' && fixed[0] >= 'a' && fixed[0] <= 'z') fixed[0] -= 32;
            prompt[start_idx] = '\0'; append_token_str(prompt, max_len, fixed); return;
        }
    }
}

int gboard_press_current(char *prompt, size_t max_len) {
    gb_dirty = 1;
    if (model_picker_open) { model_picker_open = 0; model_active_idx = model_picker_idx; return 4; }
    if (side_open) {
        side_open = 0;
        if (side_idx == 0) { prompt[0] = '\0'; gboard_update_suggestions(prompt); return 2; }
        if (side_idx == 1) { snprintf(prompt, max_len, "PSP Hilfe: "); gb_shift = 1; gboard_update_suggestions(prompt); return 0; }
        if (side_idx == 2) { snprintf(prompt, max_len, "Uebersetze ins Englische: "); gb_shift = 1; gboard_update_suggestions(prompt); return 0; }
        if (side_idx == 3) { snprintf(prompt, max_len, "Schreibe eine Geschichte ueber "); gb_shift = 1; gboard_update_suggestions(prompt); return 0; }
        if (side_idx == 4) { snprintf(prompt, max_len, "datei lesen"); gboard_update_suggestions(prompt); return 1; }
        if (side_idx == 5) return 3;
        if (side_idx == 6) { model_picker_open = 1; return 0; }
        if (side_idx == 7) { settings_open(); return 0; }
    }
    if (plus_open) {
        if (plus_idx < 0) { plus_open = 0; return 0; }
        plus_open = 0;
        if (plus_idx == 0) { explorer_open(1, "ms0:/PICTURE"); return 0; }
        if (plus_idx == 1) { explorer_open(0, "ms0:/"); return 0; }
        if (plus_idx == 2) { snprintf(prompt, max_len, "bild erstellen "); gb_shift = 1; gboard_update_suggestions(prompt); return 0; }
        if (plus_idx == 3) { snprintf(prompt, max_len, "canvas "); gb_shift = 1; gboard_update_suggestions(prompt); return 0; }
        if (plus_idx == 4) { active_engine_mode = 0; return 6; }
        if (plus_idx == 5) { active_engine_mode = 1; return 7; }
        if (plus_idx == 6) {
            snprintf(prompt, max_len, "%s", code_presets[code_preset_idx]);
            code_preset_idx = (code_preset_idx + 1) % 25;
            gb_shift = 0; gboard_update_suggestions(prompt); return 0;
        }
    }
    if (gb_row == -4) { return 10 + (gb_col % 5); }
    if (gb_row == -3) { side_open = !side_open; plus_open = 0; return 0; }
    if (gb_row == -2) {
        if (gb_col == 1) { plus_open = !plus_open; if (plus_open) plus_idx = -1; side_open = 0; gb_row = -2; gb_col = 1; return 0; }
        if (kb_hidden) {
            if (gb_col == 2) { kb_hidden = 0; gb_row = 1; gb_col = 3; return 5; }
            if (gb_col == 3) return 8; /* Mikrofon aktivieren */
            kb_hidden = 0; gb_row = 1; return 5;
        }
        if (gb_col == 2) return 8; /* Mikrofon aktivieren */
        gb_row = 1; return 0;
    }
    if (gb_row == -1) {
        int slot = gb_col % 3;
        char cur[24]; size_t start_idx = 0;
        extract_last_word(prompt, cur, sizeof(cur), &start_idx);
        if (cur[0] == '\0') {
            const char *cmds[3] = { "status", "zeit", "hilfe" };
            snprintf(prompt, max_len, "%s", cmds[slot]); gboard_update_suggestions(prompt); return 1;
        } else {
            prompt[start_idx] = '\0'; append_token_str(prompt, max_len, sug_slots[slot]); append_token_str(prompt, max_len, " ");
            gboard_update_suggestions(prompt); return 0;
        }
    }
    if (gb_row == 3) {
        if (gb_col == 0) { kb_hidden = 1; gb_row = -2; gb_col = 0; return 5; }
        if (gb_col == 1) { gb_mode = (gb_mode == 1) ? 0 : 1; return 0; }
        if (gb_col == 2) { gb_mode = (gb_mode == 2) ? 0 : 2; return 0; }
        if (gb_col == 3) { apply_autocorrect_if_needed(prompt, max_len); append_token_str(prompt, max_len, " "); gboard_update_suggestions(prompt); return 0; }
        if (gb_col == 4) { gb_lang = !gb_lang; return 0; }
        if (gb_col == 5) { apply_autocorrect_if_needed(prompt, max_len); append_token_str(prompt, max_len, ". "); gb_shift = 1; gboard_update_suggestions(prompt); return 0; }
        if (gb_col == 6) { apply_autocorrect_if_needed(prompt, max_len); return 1; }
    }
    if (gb_row == 2) {
        if (gb_col == 0) { gb_shift = !gb_shift; return 0; }
        if (gb_col == 8) {
            size_t l = strlen(prompt);
            if (l > 0) prompt[l - 1] = '\0';
            if (strlen(prompt) == 0) gb_shift = 1;
            gboard_update_suggestions(prompt); return 0;
        }
    }
    if (gb_mode == 2) {
        int idx = (gb_row * 5 + gb_col) % EMOJI_COUNT;
        append_token_str(prompt, max_len, emojis[idx].tag); append_token_str(prompt, max_len, " ");
        gboard_update_suggestions(prompt); return 0;
    }
    const char *ch = "";
    if (gb_mode == 0) {
        if (gb_row == 0) ch = gb_shift ? row0_abc_hi[gb_col] : row0_abc_lo[gb_col];
        else if (gb_row == 1) ch = gb_shift ? row1_abc_hi[gb_col] : row1_abc_lo[gb_col];
        else if (gb_row == 2) ch = gb_shift ? row2_abc_hi[gb_col] : row2_abc_lo[gb_col];
    } else {
        if (gb_row == 0) ch = row0_123[gb_col];
        else if (gb_row == 1) ch = row1_123[gb_col];
        else if (gb_row == 2) ch = row2_123[gb_col];
    }
    append_token_str(prompt, max_len, ch);
    if (gb_mode == 0 && gb_shift) gb_shift = 0;
    gboard_update_suggestions(prompt);
    return 0;
}

static void gb_rect(int x, int y, int w, int h, u32 abgr) { psp_ge_fill_rect(x, y, w, h, abgr); }
static void gb_round_rect(int x, int y, int w, int h, u32 abgr) {
    if (w < 4 || h < 4) { gb_rect(x, y, w, h, abgr); return; }
    gb_rect(x + 2, y, w - 4, h, abgr);
    gb_rect(x + 1, y + 1, w - 2, h - 2, abgr);
    gb_rect(x, y + 2, w, h - 4, abgr);
}
static void gb_key_cap(int x, int y, int w, int h, u32 bg, int selected) {
    if (selected) bg = 0xFFE8731Au;
    gb_round_rect(x, y, w, h, bg);
    if (selected) { gb_rect(x + 2, y, w - 4, 1, 0xFFFFFFFFu); gb_rect(x + 2, y + h - 1, w - 4, 1, 0xFFFFFFFFu); }
}
static void gb_draw_bmp(int x, int y, const unsigned char *bmp, u32 fg, u32 bg) {
    u32 *vram = (u32 *)0x44000000;
    for (int r = 0; r < 8; ++r) {
        unsigned char bits = bmp[r];
        for (int c = 0; c < 8; ++c) {
            int px = x + c, py = y + r;
            if (px >= 0 && px < 480 && py >= 0 && py < 272) vram[py * 512 + px] = (bits & (0x80 >> c)) ? fg : bg;
        }
    }
}
static void gb_draw_str(int x, int y, const char *s, u32 fg, u32 bg) {
    pspDebugScreenSetBackColor(bg);
    for (int i = 0; s[i]; ++i) pspDebugScreenPutChar(x + i * 7, y, fg, (unsigned char)s[i]);
}


static void draw_gemini_sparkle_icon(int cx, int cy, int r, u32 col) {
    /* 4-zackiger Gemini-Stern (vertikaler & horizontaler Diamant + feiner Glanzkern) */
    for (int d = -r; d <= r; ++d) {
        int ad = d < 0 ? -d : d;
        int w = (r - ad) / 2 + 1;
        psp_ge_fill_rect(cx - w + 1, cy + d, w * 2 - 1, 1, col);
        psp_ge_fill_rect(cx + d, cy - w + 1, 1, w * 2 - 1, col);
    }
    psp_ge_fill_rect(cx, cy, 2, 2, 0xFFFFFFFFu);
}

void gboard_render(const char *current_prompt) {
    if (current_prompt) snprintf(live_prompt_copy, sizeof(live_prompt_copy), "%s", current_prompt);
    static int last_blink = -1;
    ScePspDateTime now_dt;
    sceRtcGetCurrentClockLocalTime(&now_dt);
    int blink_on = ((now_dt.microsecond / 500000) % 2) == 0;

    if (!gb_dirty && !(((gb_row == -2 && gb_col == 0) || live_prompt_copy[0] != '\0') && blink_on != last_blink)) return;
    gb_dirty = 0;
    last_blink = blink_on;

    u32 th_bg = 0xFF141313u, th_card = 0xFF282624u, th_key = 0xFF2E2C2Au, th_acc = 0xFFE8731Au;
    settings_get_theme_colors(&th_bg, &th_card, &th_key, &th_acc);

    static int last_kb_hidden = -1, last_scale = -1, last_theme = -1;
    if (last_kb_hidden != kb_hidden || last_scale != cfg_ui_scale || last_theme != cfg_theme_idx) {
        gb_rect(0, 130, 480, 142, th_bg);
        last_kb_hidden = kb_hidden;
        last_scale = cfg_ui_scale;
        last_theme = cfg_theme_idx;
    }
    int is_big = 1;
    int card_y = kb_hidden ? (is_big ? 228 : 236) : (is_big ? 136 : 154);
    gb_rect(0, card_y - 2, 480, kb_hidden ? 38 : 120, th_bg);

    u32 card_bd = 0xFF4A4642u, card_bg = th_card;
    int ch = is_big ? 36 : 30;
    gb_round_rect(12, card_y, 456, ch, card_bd);
    gb_round_rect(13, card_y + 1, 454, ch - 2, card_bg);

    int cx = 22;
    if (live_prompt_copy[0] == '\0') {
        if (!(gb_row == -2 && gb_col == 0)) gb_draw_str(22, card_y + 3, "Frage stellen", 0xFF9AA0A6u, card_bg);
    } else {
        size_t plen = strlen(live_prompt_copy);
        const char *show = plen > 58 ? (live_prompt_copy + plen - 58) : live_prompt_copy;
        gb_draw_str(22, card_y + 4, show, 0xFFFFFFFFu, card_bg);
        cx = 22 + (int)strlen(show) * 7;
    }
    if (((gb_row == -2 && gb_col == 0) || live_prompt_copy[0] != '\0') && blink_on) {
        gb_rect(cx, card_y + 3, 2, 9, 0xFFFFFFFFu);
    }

    int plus_sel = (gb_row == -2 && gb_col == 1) || plus_open;
    u32 p_col = plus_sel ? 0xFFE8731Au : 0xFF3A3734u;
    gb_round_rect(19, card_y + (is_big ? 20 : 16), 24, 12, p_col);
    gb_draw_str(28, card_y + (is_big ? 22 : 18), "+", 0xFFFFFFFFu, p_col);

    if (kb_hidden) {
        int up_sel = (gb_row == -2 && gb_col == 2);
        u32 up_col = up_sel ? 0xFFE8731Au : 0xFF3A3734u;
        gb_round_rect(48, card_y + (is_big ? 20 : 16), 22, 12, up_col);
        gb_draw_bmp(55, card_y + (is_big ? 22 : 18), bmp_kb_up, 0xFFFFFFFFu, up_col);
    }

    int mic_sel = (gb_row == -2 && gb_col == (kb_hidden ? 3 : 2)) || ptt_recording;
    if (mic_sel) {
        gb_round_rect(440, card_y + (is_big ? 20 : 16), 22, 12, 0xFFE8731Au);
        gb_draw_bmp(447, card_y + (is_big ? 22 : 18), bmp_mic, 0xFFFFFFFFu, 0xFFE8731Au);
    } else {
        gb_draw_bmp(447, card_y + (is_big ? 22 : 18), bmp_mic, 0xFFE2E6ECu, card_bg);
    }

    if (!kb_hidden) {
        gb_rect(0, 186, 480, 11, 0xFF1A1613u);
        for (int i = 0; i < 3; ++i) {
            int cx_s = i * 160, sel = (gb_row == -1 && gb_col == i), is_fix = (sug_is_autocorrect && i == 1);
            u32 cbg = sel ? 0xFFE8731Au : (is_fix ? 0xFF35281Eu : 0xFF1A1613u);
            if (sel || is_fix) gb_round_rect(cx_s + 4, 187, 152, 9, cbg);
            int tx = cx_s + (160 - (int)strlen(sug_slots[i]) * 7) / 2;
            gb_draw_str(tx < cx_s + 4 ? cx_s + 4 : tx, 188, sug_slots[i], (sel || is_fix) ? 0xFFFFFFFFu : 0xFFCCCCCCu, cbg);
        }

        u32 key_bg = th_key, func_bg = th_card, ent_bg = 0xFF3A3734u;
        for (int c = 0; c < 11; ++c) {
            int x = 6 + c * 43, y = 199, sel = (gb_row == 0 && gb_col == c);
            u32 bg = sel ? 0xFFE8731Au : key_bg;
            gb_key_cap(x, y, 39, 15, bg, sel);
            if (gb_mode == 2) gb_draw_bmp(x + 15, y + 4, emojis[c % EMOJI_COUNT].bmp, emojis[c % EMOJI_COUNT].color, bg);
            else { const char *lbl = (gb_mode == 0) ? (gb_shift ? row0_abc_hi[c] : row0_abc_lo[c]) : row0_123[c]; gb_draw_str(x + (strlen(lbl) > 1 ? 12 : 16), y + 4, lbl, 0xFFF2F5F8u, bg); }
        }
        for (int c = 0; c < 11; ++c) {
            int x = 6 + c * 43, y = 217, sel = (gb_row == 1 && gb_col == c);
            u32 bg = sel ? 0xFFE8731Au : key_bg;
            gb_key_cap(x, y, 39, 15, bg, sel);
            if (gb_mode == 2) gb_draw_bmp(x + 15, y + 4, emojis[(c + 5) % EMOJI_COUNT].bmp, emojis[(c + 5) % EMOJI_COUNT].color, bg);
            else { const char *lbl = (gb_mode == 0) ? (gb_shift ? row1_abc_hi[c] : row1_abc_lo[c]) : row1_123[c]; gb_draw_str(x + (strlen(lbl) > 1 ? 12 : 16), y + 4, lbl, 0xFFF2F5F8u, bg); }
        }
        for (int c = 0; c < 9; ++c) {
            int w = (c == 0 || c == 8) ? 56 : 44, x = (c == 0) ? 6 : (c == 8 ? 418 : (66 + (c - 1) * 50)), y = 235, sel = (gb_row == 2 && gb_col == c);
            u32 bg = sel ? 0xFFE8731Au : ((c == 0 || c == 8) ? func_bg : key_bg);
            if (c == 0 && gb_shift && !sel) bg = 0xFF55483Du;
            gb_key_cap(x, y, w, 15, bg, sel);
            if (c == 0) gb_draw_bmp(x + 24, y + 4, bmp_shift, 0xFFF2F5F8u, bg);
            else if (c == 8) gb_draw_bmp(x + 24, y + 4, bmp_bksp, 0xFFF2F5F8u, bg);
            else { const char *lbl = (gb_mode == 0) ? (gb_shift ? row2_abc_hi[c] : row2_abc_lo[c]) : row2_123[c]; gb_draw_str(x + 18, y + 4, lbl, 0xFFF2F5F8u, bg); }
        }
        int r3_x[7] = { 6, 38, 86, 126, 338, 374, 414 };
        int r3_w[7] = { 28, 44, 36, 208, 32, 36, 60 };
        for (int c = 0; c < 7; ++c) {
            int sel = (gb_row == 3 && gb_col == c);
            u32 bg = sel ? 0xFFE8731Au : (c == 6 ? ent_bg : (c == 3 ? key_bg : func_bg));
            gb_key_cap(r3_x[c], 253, r3_w[c], 15, bg, sel);
            if (c == 0) gb_draw_bmp(r3_x[c] + 10, 256, bmp_kb_down, 0xFFFFFFFFu, bg);
            else if (c == 1) gb_draw_str(r3_x[c] + 11, 257, (gb_mode == 1) ? "ABC" : "123", 0xFFD0D8E0u, bg);
            else if (c == 2) gb_draw_bmp(r3_x[c] + 14, 256, bmp_smile, 0xFFD0D8E0u, bg);
            else if (c == 3) { }
            else if (c == 4) gb_draw_str(r3_x[c] + 9, 256, gb_lang == 0 ? "DE" : "EN", 0xFFAABBCCu, bg);
            else if (c == 5) gb_draw_str(r3_x[c] + 15, 257, ".", 0xFFD0D8E0u, bg);
            else if (c == 6) gb_draw_bmp(r3_x[c] + 26, 256, bmp_enter, 0xFFFFFFFFu, bg);
        }
    }

    if (ptt_recording) {
        u32 v_bg = 0xFF221E1Bu, v_bd = 0xFFE8731Au;
        int vx = 95, vy = 54, vw = 290, vh = 74;
        gb_round_rect(vx, vy, vw, vh, v_bd); gb_round_rect(vx + 1, vy + 1, vw - 2, vh - 2, v_bg);
        gb_round_rect(vx + 14, vy + 10, 20, 18, 0xFF3333EEu); gb_draw_bmp(vx + 20, vy + 15, bmp_mic, 0xFFFFFFFFu, 0xFF3333EEu);
        gb_draw_str(vx + 42, vy + 11, ptt_hw_ok ? "PSP-MIKROFON NIMMT AUF..." : "SPRACHEINGABE (X HALTEN)", 0xFFFFFFFFu, v_bg);
        gb_draw_str(vx + 42, vy + 22, "Jetzt sprechen, X loslassen = Laden", 0xFF99DDFFu, v_bg);
        gb_rect(vx + 14, vy + 40, vw - 28, 12, 0xFF14110Eu);
        int bar_w = ((vw - 32) * ptt_level) / 100;
        gb_rect(vx + 16, vy + 42, bar_w < 6 ? 6 : bar_w, 8, 0xFFE8731Au);
    }
    if (side_open) {
        u32 sb_bg = 0xFF221E1Bu, sb_bd = 0xFF4A3E35u;
        gb_round_rect(4, 15, 224, 134, sb_bd); gb_round_rect(5, 16, 222, 132, sb_bg);
        gb_draw_str(14, 19, "PSP-KI MENU  (X = Auswaehlen)", 0xFF88CCFFu, sb_bg);
        gb_rect(10, 30, 212, 1, 0xFF3D342Eu);
        for (int s = 0; s < 8; ++s) {
            int sy = 33 + s * 14, sel = (s == side_idx);
            u32 rbg = sel ? 0xFF3E3A37u : sb_bg, rfg = sel ? 0xFFFFFFFFu : 0xFFE6ECF2u;
            if (sel) gb_round_rect(8, sy, 216, 12, rbg);
            gb_draw_str(16, sy + 2, side_titles[s], rfg, rbg);
        }
    }
    if (model_picker_open) {
        u32 mp_bg = 0xFF26221Eu, mp_bd = 0xFF55483Du;
        int mx = 28, my = 28, mw = 260, mh = 28 + model_total * 15;
        gb_round_rect(mx, my, mw, mh, mp_bd); gb_round_rect(mx + 1, my + 1, mw - 2, mh - 2, mp_bg);
        gb_draw_str(mx + 10, my + 5, "KI-MODELL WAEHLEN (X = Laden)", 0xFFFFD54Fu, mp_bg);
        for (int i = 0; i < model_total; ++i) {
            int iy = my + 21 + i * 15, sel = (i == model_picker_idx);
            u32 rbg = sel ? 0xFF3E3A37u : mp_bg;
            if (sel) gb_round_rect(mx + 5, iy, mw - 10, 13, rbg);
            gb_draw_str(mx + 12, iy + 2, model_list[i], 0xFFFFFFFFu, rbg);
            if (i == model_active_idx) gb_draw_bmp(mx + mw - 18, iy + 2, ico_tick, 0xFF88FFAAu, rbg);
        }
    }
    if (plus_open) {
        u32 pop_bg = 0xFF282522u, pop_bd = 0xFF46403Bu, sep_cl = 0xFF3E3833u;
        int px = 10, py = 36, pw = 216, ph = 102;
        gb_round_rect(px, py, pw, ph, pop_bd); gb_round_rect(px + 1, py + 1, pw - 2, ph - 2, pop_bg);
        gb_rect(px + 6, py + 29, pw - 12, 1, sep_cl); gb_rect(px + 6, py + 57, pw - 12, 1, sep_cl);
        for (int m = 0; m < 7; ++m) {
            int my = py + 4 + m * 13 + (m >= 2 ? 3 : 0) + (m >= 4 ? 3 : 0), sel = (m == plus_idx);
            u32 rbg = sel ? 0xFF3E3A37u : pop_bg, rfg = sel ? 0xFFFFFFFFu : 0xFFE2E6ECu;
            if (sel) gb_round_rect(px + 4, my - 1, pw - 8, 11, rbg);
            gb_draw_bmp(px + 10, my + 1, plus_icons[m], sel ? 0xFFFFFFFFu : 0xFFCCCCCCu, rbg);
            gb_draw_str(px + 26, my + 1, plus_titles[m], rfg, rbg);
            if (m == 4 && active_engine_mode == 0) gb_draw_bmp(px + pw - 18, my + 1, ico_tick, 0xFF88FFAAu, rbg);
            else if (m == 5 && active_engine_mode == 1) {
                gb_draw_bmp(px + pw - 18, my + 1, ico_tick, 0xFF88FFAAu, rbg);
            }
        }
    }
}


static const unsigned char DE_UMLAUT_GLYPHS[7][8] = {
    { 0x28, 0x00, 0x38, 0x44, 0x7C, 0x44, 0x44, 0x00 }, /* 0x80: Ae */
    { 0x28, 0x00, 0x38, 0x44, 0x44, 0x44, 0x38, 0x00 }, /* 0x81: Oe */
    { 0x28, 0x00, 0x44, 0x44, 0x44, 0x44, 0x38, 0x00 }, /* 0x82: Ue */
    { 0x00, 0x28, 0x00, 0x38, 0x04, 0x3C, 0x44, 0x3C }, /* 0x83: ae */
    { 0x00, 0x28, 0x00, 0x38, 0x44, 0x44, 0x38, 0x00 }, /* 0x84: oe */
    { 0x00, 0x28, 0x00, 0x44, 0x44, 0x44, 0x3C, 0x00 }, /* 0x85: ue */
    { 0x00, 0x38, 0x44, 0x58, 0x44, 0x58, 0x40, 0x40 }  /* 0x86: ss */
};

void psp_draw_char_de(int x, int y, u32 fg, u32 bg, unsigned char ch) {
    if (ch >= 0x80 && ch <= 0x86) {
        gb_draw_bmp(x, y, DE_UMLAUT_GLYPHS[ch - 0x80], fg, bg);
    } else {
        pspDebugScreenSetBackColor(bg);
        pspDebugScreenPutChar(x, y, fg, ch);
    }
}

void gboard_render_emojis_in_text(int x, int y, const char *line, u32 fg, u32 bg) {
    int cx = x; size_t len = strlen(line);
    pspDebugScreenSetBackColor(bg);
    for (size_t i = 0; i < len && cx < 472; ++i) {
        int matched = 0;
        for (int e = 0; e < EMOJI_COUNT; ++e) {
            size_t tl = strlen(emojis[e].tag);
            if (strncmp(line + i, emojis[e].tag, tl) == 0) {
                gb_draw_bmp(cx, y, emojis[e].bmp, emojis[e].color, bg);
                cx += 8; i += tl - 1; matched = 1; break;
            }
        }
        if (!matched) { psp_draw_char_de(cx, y, fg, bg, (unsigned char)line[i]); cx += 7; }
    }
}


int gboard_open_sony_osk(char *prompt_buf, size_t max_len) {
    (void)prompt_buf; (void)max_len;
    kb_hidden = 0; gb_dirty = 1;
    return 0;
}
