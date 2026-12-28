#include "psp_settings.h"
#include "psp_ge_ui.h"
#include "psp_mic.h"
#include "psp_tts.h"
#include <pspdebug.h>
#include <psppower.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <pspsdk.h>
#include <pspumd.h>
struct sircs_data { u8 type; u8 cmd; u16 dev; }; extern int sceSircsSend(struct sircs_data *sd, int count);
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>

int cfg_auto_speak      = 1;
int cfg_cpu_powersave   = 1;
int cfg_analog_turbo    = 1;
int cfg_chat_log        = 1;
int cfg_max_tokens_idx  = 1;
int cfg_temp_idx        = 0;
int cfg_autocorrect     = 1;
int cfg_boot_chime      = 1;
int cfg_theme_idx       = 0;
int cfg_ui_scale        = 0;
int cfg_show_disclaimer = 1;
int cfg_show_footer_bar = 1;
int cfg_auto_caps       = 1;
int cfg_bat_volt_mode   = 0;
int cfg_default_engine  = 0;
int cfg_ram_mode        = 0; /* 0=Auto, 1=32MB PSP-1001, 2=64MB */

static int cfg_persona_idx  = 0;
static int cfg_rlhf_use     = 1;
static int cfg_kb_layout    = 0;
static int cfg_kb_boot_hide = 0;
static int cfg_kb_autohide  = 1;
static int cfg_key_click    = 0;
static int cfg_tts_speed    = 1;
static int cfg_tts_pitch    = 1;
int cfg_audio_boost  = 2;
static int cfg_tts_pause    = 1;
static int cfg_font_bold    = 0;
int cfg_kb_height    = 1;
int cfg_line_space   = 1;
int cfg_bubble_width = 1;
int cfg_key_gap = 1;
int cfg_settings_spacious = 1;
static int cfg_clock_mode   = 0;
static int cfg_bubble_style = 0;
static int cfg_vfpu_turbo   = 1;
static int cfg_me_dsp_mode  = 1;
static int cfg_ge_vsync     = 1;
static int cfg_umd_standby  = 1;
static int cfg_wlan_save    = 1;
static int cfg_lcd_nodim    = 1;
static int cfg_ms_readahead = 1;
static int cfg_scratchpad   = 1;
static int cfg_audio_out    = 0;
static int cfg_power_guard  = 1;

static int st_open = 0;
static int tab_idx = 0;
static int item_idx = 0;
static int scroll_off = 0;
static int voice_label_idx = 0;
static int usb_live_active = 0;
static int toast_code = 0;

static const char *tab_names[7] = { "Allgem.", "Eingabe", "Sprache", "Training", "Anzeige", "Hardware", "System" };

static int get_tab_item_count(int t) {
    if (t == 3) return 5;
    if (t == 4) return 11;
    if (t == 5) return 15;
    return 8;
}

static void st_round_rect(int x, int y, int w, int h, u32 col) {
    if (w < 4 || h < 4) { psp_ge_fill_rect(x, y, w, h, col); return; }
    psp_ge_fill_rect(x + 2, y, w - 4, h, col);
    psp_ge_fill_rect(x + 1, y + 1, w - 2, h - 2, col);
    psp_ge_fill_rect(x, y + 2, w, h - 4, col);
}

static void st_str(int x, int y, const char *s, u32 fg, u32 bg) {
    pspDebugScreenSetBackColor(bg);
    for (int i = 0; s[i]; ++i) pspDebugScreenPutChar(x + i * 7, y, fg, (unsigned char)s[i]);
}

void settings_load(void) {
    FILE *uf = fopen("ms0:/PSP/GAME/CAT_01_KI-Assistent/user_prefs.cfg", "rb");
    if (!uf) uf = fopen("user_prefs.cfg", "rb");
    if (!uf) return;
    char line[64];
    int v = 0;
    while (fgets(line, sizeof(line), uf)) {
        if (sscanf(line, "auto_speak=%d", &v) == 1) cfg_auto_speak = v;
        else if (sscanf(line, "cpu_powersave=%d", &v) == 1) cfg_cpu_powersave = v;
        else if (sscanf(line, "analog_turbo=%d", &v) == 1) cfg_analog_turbo = v;
        else if (sscanf(line, "chat_log=%d", &v) == 1) cfg_chat_log = v;
        else if (sscanf(line, "autocorrect=%d", &v) == 1) cfg_autocorrect = v;
        else if (sscanf(line, "theme=%d", &v) == 1) cfg_theme_idx = v;
        else if (sscanf(line, "ui_scale=%d", &v) == 1) {
            if (v >= 1 && v <= 3) cfg_ui_scale = (v == 1) ? 115 : ((v == 2) ? 130 : 85);
            else if (v >= 0 && v <= 200) cfg_ui_scale = v;
            else cfg_ui_scale = 100;
        }
        else if (sscanf(line, "kb_h=%d", &v) == 1) cfg_kb_height = v;
        else if (sscanf(line, "line_sp=%d", &v) == 1) cfg_line_space = v;
        else if (sscanf(line, "bub_w=%d", &v) == 1) cfg_bubble_width = v;
        else if (sscanf(line, "voice=%d", &v) == 1) voice_label_idx = v;
        else if (sscanf(line, "max_tok=%d", &v) == 1) cfg_max_tokens_idx = v;
        else if (sscanf(line, "temp=%d", &v) == 1) cfg_temp_idx = v;
        else if (sscanf(line, "disclaimer=%d", &v) == 1) cfg_show_disclaimer = v;
        else if (sscanf(line, "footer_bar=%d", &v) == 1) cfg_show_footer_bar = v;
        else if (sscanf(line, "auto_caps=%d", &v) == 1) cfg_auto_caps = v;
        else if (sscanf(line, "bat_volt=%d", &v) == 1) cfg_bat_volt_mode = v;
        else if (sscanf(line, "engine=%d", &v) == 1) cfg_default_engine = v;
        else if (sscanf(line, "ram_mode=%d", &v) == 1) cfg_ram_mode = v;
        else if (sscanf(line, "boost=%d", &v) == 1) cfg_audio_boost = v;
        else if (sscanf(line, "persona=%d", &v) == 1) cfg_persona_idx = v;
        else if (sscanf(line, "tts_speed=%d", &v) == 1) cfg_tts_speed = v;
    }
    fclose(uf);
}

void settings_open(void) { st_open = 1; item_idx = 0; scroll_off = 0; toast_code = 0; }
int  settings_is_open(void) { return st_open; }
void settings_close(void) { st_open = 0; }

void settings_move(int dx, int dy) {
    if (!st_open) return;
    toast_code = 0;
    if (dx != 0) { tab_idx = (tab_idx + dx + 7) % 7; item_idx = 0; scroll_off = 0; }
    int max_items = get_tab_item_count(tab_idx);
    if (dy != 0) {
        item_idx = (item_idx + dy + max_items) % max_items;
        int vis_rows = cfg_settings_spacious ? 4 : 5;
        if (item_idx < scroll_off) scroll_off = item_idx;
        if (item_idx >= scroll_off + vis_rows) scroll_off = item_idx - (vis_rows - 1);
    }
}

static void save_all_configs(void) {
    int tok_vals[5] = { 16, 24, 36, 56, 80 };
    const char *temp_vals[5] = { "0.0", "0.2", "0.4", "0.7", "1.0" };

    FILE *cf = fopen("ms0:/PSP/GAME/CAT_01_KI-Assistent/llmpsp_config.cfg", "wb");
    if (!cf) cf = fopen("llmpsp_config.cfg", "wb");
    if (cf) {
        fprintf(cf,
                "cache_mb = 36\nvolatile_mem = 1\nprefetch = 1\nstripe = 1\nctx = 96\nfit = 1\nstate_f16 = 1\n"
                "temperature = %s\ntop_p = 0.95\ntop_k = 20\nmax_reply_tokens = %d\nkeyboard = 1\n",
                temp_vals[cfg_temp_idx % 5], tok_vals[cfg_max_tokens_idx % 5]);
        fclose(cf);
    }

    FILE *uf = fopen("ms0:/PSP/GAME/CAT_01_KI-Assistent/user_prefs.cfg", "wb");
    if (!uf) uf = fopen("user_prefs.cfg", "wb");
    if (uf) {
        fprintf(uf,
                "auto_speak=%d\ncpu_powersave=%d\nanalog_turbo=%d\nchat_log=%d\nautocorrect=%d\n"
                "theme=%d\nui_scale=%d\nvoice=%d\nmax_tok=%d\ntemp=%d\ndisclaimer=%d\nfooter_bar=%d\n"
                "auto_caps=%d\nbat_volt=%d\nengine=%d\nboost=%d\npersona=%d\ntts_speed=%d\nram_mode=%d\n"
                "kb_h=%d\nline_sp=%d\nbub_w=%d\n",
                cfg_auto_speak, cfg_cpu_powersave, cfg_analog_turbo, cfg_chat_log, cfg_autocorrect,
                cfg_theme_idx, cfg_ui_scale, voice_label_idx, cfg_max_tokens_idx, cfg_temp_idx,
                cfg_show_disclaimer, cfg_show_footer_bar, cfg_auto_caps, cfg_bat_volt_mode,
                cfg_default_engine, cfg_audio_boost, cfg_persona_idx, cfg_tts_speed, cfg_ram_mode,
                cfg_kb_height, cfg_line_space, cfg_bubble_width);
        fclose(uf);
    }
}

int settings_press_x(void) {
    if (!st_open) return 0;
    toast_code = 0;

    if (tab_idx == 0) { /* Allgemein (8 Optionen) */
        if (item_idx == 0) cfg_default_engine = (cfg_default_engine + 1) % 3;
        else if (item_idx == 1) cfg_max_tokens_idx = (cfg_max_tokens_idx + 1) % 5;
        else if (item_idx == 2) cfg_temp_idx = (cfg_temp_idx + 1) % 5;
        else if (item_idx == 3) cfg_persona_idx = (cfg_persona_idx + 1) % 4;
        else if (item_idx == 4) cfg_chat_log = !cfg_chat_log;
        else if (item_idx == 5) cfg_show_disclaimer = !cfg_show_disclaimer;
        else if (item_idx == 6) cfg_rlhf_use = !cfg_rlhf_use;
        else if (item_idx == 7) st_open = 0;
    } else if (tab_idx == 1) { /* Eingabe (8 Optionen) */
        if (item_idx == 0) cfg_kb_layout = (cfg_kb_layout + 1) % 3;
        else if (item_idx == 1) cfg_autocorrect = (cfg_autocorrect + 1) % 3;
        else if (item_idx == 2) cfg_auto_caps = !cfg_auto_caps;
        else if (item_idx == 3) cfg_analog_turbo = (cfg_analog_turbo + 1) % 3;
        else if (item_idx == 4) cfg_kb_boot_hide = !cfg_kb_boot_hide;
        else if (item_idx == 5) cfg_kb_autohide = !cfg_kb_autohide;
        else if (item_idx == 6) { cfg_key_click = !cfg_key_click; if (cfg_key_click) psp_tts_beep(900, 15); }
        else if (item_idx == 7) st_open = 0;
    } else if (tab_idx == 2) { /* Sprache (8 Optionen) */
        if (item_idx == 0) { voice_label_idx = (voice_label_idx + 1) % 3; return 1; }
        else if (item_idx == 1) {
            cfg_tts_speed = (cfg_tts_speed + 1) % 4;
            psp_tts_change_speed(cfg_tts_speed == 0 ? -0.3f : 0.15f);
        }
        else if (item_idx == 2) cfg_tts_pitch = (cfg_tts_pitch + 1) % 3;
        else if (item_idx == 3) cfg_auto_speak = (cfg_auto_speak + 1) % 3;
        else if (item_idx == 4) cfg_audio_boost = (cfg_audio_boost + 1) % 3;
        else if (item_idx == 5) cfg_boot_chime = (cfg_boot_chime + 1) % 3;
        else if (item_idx == 6) cfg_tts_pause = (cfg_tts_pause + 1) % 3;
        else if (item_idx == 7) { toast_code = 3; return 2; }
    } else if (tab_idx == 3) { /* Training (5 Optionen) */
        if (item_idx >= 0 && item_idx < 5) return 10 + item_idx;
    } else if (tab_idx == 4) { /* Anzeige & Erweiterte Skalierung (11 Optionen) */
        if (item_idx == 0) cfg_theme_idx = (cfg_theme_idx + 1) % 12;
        else if (item_idx == 1) { cfg_ui_scale += 10; if (cfg_ui_scale > 200) cfg_ui_scale = 0; }
        else if (item_idx == 2) cfg_kb_height = (cfg_kb_height + 1) % 4;
        else if (item_idx == 3) cfg_key_gap = (cfg_key_gap + 1) % 3;
        else if (item_idx == 4) cfg_line_space = (cfg_line_space + 1) % 4;
        else if (item_idx == 5) cfg_bubble_width = (cfg_bubble_width + 1) % 3;
        else if (item_idx == 6) { cfg_settings_spacious = !cfg_settings_spacious; scroll_off = 0; }
        else if (item_idx == 7) cfg_bat_volt_mode = (cfg_bat_volt_mode + 1) % 3;
        else if (item_idx == 8) cfg_clock_mode = (cfg_clock_mode + 1) % 3;
        else if (item_idx == 9) cfg_show_footer_bar = !cfg_show_footer_bar;
        else if (item_idx == 10) st_open = 0;
    } else if (tab_idx == 5) { /* Hardware (10 Chips) */
        if (item_idx == 0) {
            cfg_cpu_powersave = (cfg_cpu_powersave + 1) % 6;
            if (cfg_cpu_powersave == 0) scePowerSetClockFrequency(333, 333, 166);
            else if (cfg_cpu_powersave == 1) scePowerSetClockFrequency(133, 133, 66);
            else if (cfg_cpu_powersave == 2) scePowerSetClockFrequency(133, 133, 66);
            else if (cfg_cpu_powersave == 3) scePowerSetClockFrequency(222, 222, 111);
            else if (cfg_cpu_powersave == 4) scePowerSetClockFrequency(266, 266, 133);
            else if (cfg_cpu_powersave == 5) scePowerSetClockFrequency(300, 300, 150);
        } else if (item_idx == 1) cfg_vfpu_turbo = !cfg_vfpu_turbo;
        else if (item_idx == 2) cfg_me_dsp_mode = !cfg_me_dsp_mode;
        else if (item_idx == 3) cfg_ge_vsync = !cfg_ge_vsync;
        else if (item_idx == 4) toast_code = 8;
        else if (item_idx == 5) {
            cfg_umd_standby = !cfg_umd_standby;
            if (cfg_umd_standby && sceUmdCheckMedium() != 0) sceUmdDeactivate(1, "disc0:");
        } else if (item_idx == 6) {
            if (!usb_live_active) {
                pspSdkLoadStartModule("flash0:/kd/semawm.prx", PSP_MEMORY_PARTITION_KERNEL);
                pspSdkLoadStartModule("flash0:/kd/usbstor.prx", PSP_MEMORY_PARTITION_KERNEL);
                pspSdkLoadStartModule("flash0:/kd/usbstormgr.prx", PSP_MEMORY_PARTITION_KERNEL);
                pspSdkLoadStartModule("flash0:/kd/usbstorms.prx", PSP_MEMORY_PARTITION_KERNEL);
                pspSdkLoadStartModule("flash0:/kd/usbstoreboot.prx", PSP_MEMORY_PARTITION_KERNEL);
                sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
                sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, 0);
                sceUsbstorBootSetCapacity(0x800000);
                sceIoDevctl("fatms0:", 0x0240D81E, NULL, 0, NULL, 0);
                sceUsbActivate(0x1c8);
                usb_live_active = 1;
            } else {
                sceUsbDeactivate(0x1c8);
                sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0);
                sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
                sceIoDevctl("fatms0:", 0x0240D822, NULL, 0, NULL, 0);
                usb_live_active = 0;
            }
        } else if (item_idx == 7) cfg_wlan_save = !cfg_wlan_save;
        else if (item_idx == 8) {
            struct sircs_data ir_cmd = { 12, 1, 0x15 };
            sceSircsSend(&ir_cmd, 1);
            toast_code = 9;
        } else if (item_idx == 9) {
            cfg_lcd_nodim = !cfg_lcd_nodim;
            if (cfg_lcd_nodim) scePowerTick(PSP_POWER_TICK_DISPLAY);
        } else if (item_idx == 10) {
            cfg_ms_readahead = !cfg_ms_readahead;
        } else if (item_idx == 11) {
            cfg_scratchpad = !cfg_scratchpad;
        } else if (item_idx == 12) {
            cfg_audio_out = !cfg_audio_out;
        } else if (item_idx == 13) {
            cfg_power_guard = !cfg_power_guard;
            if (cfg_power_guard) scePowerTick(PSP_POWER_TICK_ALL);
        } else if (item_idx == 14) {
            cfg_cpu_powersave = 0;
            scePowerSetClockFrequency(333, 333, 166);
            cfg_vfpu_turbo = 1; cfg_me_dsp_mode = 1; cfg_scratchpad = 1; cfg_ms_readahead = 1;
            toast_code = 10;
        }
    } else if (tab_idx == 6) { /* System (8 Optionen) */
        if (item_idx == 0) { save_all_configs(); toast_code = 1; }
        else if (item_idx == 1) {
            cfg_max_tokens_idx = 1; cfg_temp_idx = 0; cfg_theme_idx = 0; cfg_ui_scale = 100; cfg_kb_height = 2; cfg_line_space = 1; cfg_bubble_width = 1;
            toast_code = 4;
        }
        else if (item_idx == 2) { remove("ms0:/PSP/GAME/CAT_01_KI-Assistent/notes.txt"); remove("notes.txt"); toast_code = 5; }
        else if (item_idx == 3) { remove("ms0:/PSP/GAME/CAT_01_KI-Assistent/chat_history.txt"); remove("chat_history.txt"); toast_code = 6; }
        else if (item_idx == 4) { remove("ms0:/PSP/GAME/CAT_01_KI-Assistent/ai_feedback.dat"); remove("ai_feedback.dat"); psp_mic_reset_training(); toast_code = 2; }
        else if (item_idx == 5) toast_code = 7;
        else if (item_idx == 6) toast_code = 8;
        else if (item_idx == 7) st_open = 0;
    }
    return 0;
}

void settings_get_theme_colors(u32 *bg_main, u32 *card_bg, u32 *key_bg, u32 *accent) {
    static const u32 pal[12][4] = {
        { 0xFF141313u, 0xFF282624u, 0xFF2E2C2Au, 0xFFE8731Au },
        { 0xFF000000u, 0xFF161618u, 0xFF1E1E22u, 0xFFE8731Au },
        { 0xFF2E180Au, 0xFF462610u, 0xFF543016u, 0xFFFFAA22u },
        { 0xFF240D16u, 0xFF381624u, 0xFF461D2Eu, 0xFFCC44FFu },
        { 0xFF0C1408u, 0xFF162610u, 0xFF1F3416u, 0xFF44DD55u },
        { 0xFF0D131Au, 0xFF1A2430u, 0xFF243242u, 0xFF2299FFu },
        { 0xFF2A221Cu, 0xFF3B3028u, 0xFF473A30u, 0xFFD0C088u },
        { 0xFF261E1Eu, 0xFF382C2Cu, 0xFF463737u, 0xFFF993BDu },
        { 0xFF100D1Eu, 0xFF1E1634u, 0xFF2A1E46u, 0xFF4444FFu },
        { 0xFF101316u, 0xFF1E242Au, 0xFF2A323Au, 0xFF33D4FFu },
        { 0xFF181122u, 0xFF2A1D3Au, 0xFF36254Au, 0xFF5577FFu },
        { 0xFF201C0Au, 0xFF322C10u, 0xFF403816u, 0xFFCCDD33u }
    };
    int idx = cfg_theme_idx % 12;
    if (idx < 0) idx = 0;
    if (bg_main) *bg_main = pal[idx][0];
    if (card_bg) *card_bg = pal[idx][1];
    if (key_bg)  *key_bg  = pal[idx][2];
    if (accent)  *accent  = pal[idx][3];
}

void settings_render(void) {
    if (!st_open) return;

    u32 win_bg = 0xFF1E1B18u, win_bd = 0xFF5A4E44u, hdr_bg = 0xFFE8731Au;
    int total_items = get_tab_item_count(tab_idx);

    st_round_rect(14, 18, 452, 214, win_bd);
    st_round_rect(15, 19, 450, 212, win_bg);

    psp_ge_fill_rect(17, 21, 446, 16, hdr_bg);
    st_str(24, 25, "PSP-KI EINSTELLUNGEN", 0xFFFFFFFFu, hdr_bg);
    char pos_hdr[48];
    snprintf(pos_hdr, sizeof(pos_hdr), "[</>] Tab  [%d/%d]  [X] Wahl", item_idx + 1, total_items);
    st_str(260, 25, pos_hdr, 0xFFFFEECCu, hdr_bg);

    for (int t = 0; t < 7; ++t) {
        int tx = 18 + t * 63;
        int is_t = (t == tab_idx);
        u32 tbg = is_t ? 0xFF3E3A37u : 0xFF141210u;
        u32 tfg = is_t ? 0xFFFFFFFFu : 0xFF999999u;
        st_round_rect(tx, 40, 61, 14, tbg);
        if (is_t) psp_ge_fill_rect(tx + 3, 52, 55, 2, hdr_bg);
        st_str(tx + 4, 43, tab_names[t], tfg, tbg);
    }
    psp_ge_fill_rect(18, 55, 444, 1, 0xFF3D342Eu);

    const char *all_lbl[15] = { "", "", "", "", "", "", "", "", "", "", "", "", "", "", "" };
    char all_val[15][26];
    for (int k = 0; k < 15; ++k) all_val[k][0] = '\0';

    if (tab_idx == 0) {
        const char *eng_s[3] = { "[ HYDROGEN ]", "[ CARBON ]", "[ AUTO-SMART ]" };
        const char *tok_s[5] = { "[ MINI 16 ]", "[ KURZ 24 ]", "[ MITTEL 36 ]", "[ LANG 56 ]", "[ MAX 80 ]" };
        const char *tmp_s[5] = { "[ 0.0 PRAEZISE ]", "[ 0.2 FOKUS ]", "[ 0.4 BALANCED ]", "[ 0.7 KREATIV ]", "[ 1.0 FREI ]" };
        const char *per_s[4] = { "[ ASSISTENT ]", "[ PSP-PROFI ]", "[ KURZ & KNAPP ]", "[ ERKLARER ]" };
        all_lbl[0] = "Standard-KI-Engine beim Start";       snprintf(all_val[0], 26, "%s", eng_s[cfg_default_engine % 3]);
        all_lbl[1] = "KI-Antwortlaenge (Max Tokens)";       snprintf(all_val[1], 26, "%s", tok_s[cfg_max_tokens_idx % 5]);
        all_lbl[2] = "KI-Kreativitaet (Temperatur)";        snprintf(all_val[2], 26, "%s", tmp_s[cfg_temp_idx % 5]);
        all_lbl[3] = "Assistenten-Persoenlichkeit";         snprintf(all_val[3], 26, "%s", per_s[cfg_persona_idx % 4]);
        all_lbl[4] = "Chat-Verlauf automatisch sichern";    snprintf(all_val[4], 26, "%s", cfg_chat_log ? "[ AN ]" : "[ AUS ]");
        all_lbl[5] = "KI-Hinweiszeile unter Antworten";     snprintf(all_val[5], 26, "%s", cfg_show_disclaimer ? "[ ANZEIGEN ]" : "[ AUS ]");
        all_lbl[6] = "RLHF-Lern-Gedaechnis einbeziehen";    snprintf(all_val[6], 26, "%s", cfg_rlhf_use ? "[ AKTIV ]" : "[ AUS ]");
        all_lbl[7] = "Einstellungen schliessen";            snprintf(all_val[7], 26, "[ ZURUECK ]");
    } else if (tab_idx == 1) {
        const char *lay_s[3] = { "[ QWERTZ (DE) ]", "[ QWERTY (EN) ]", "[ ABC-GROSS ]" };
        const char *sug_s[3] = { "[ 3 VORSCHLAEGE ]", "[ NUR KORREKTUR ]", "[ AUS ]" };
        const char *ana_s[3] = { "[ SANFT ]", "[ NORMAL ]", "[ TURBO ]" };
        all_lbl[0] = "Tastatur-Belegung (Layout)";          snprintf(all_val[0], 26, "%s", lay_s[cfg_kb_layout % 3]);
        all_lbl[1] = "Wortvorschlaege & Autokorrektur";     snprintf(all_val[1], 26, "%s", sug_s[cfg_autocorrect % 3]);
        all_lbl[2] = "Automatische Grossschreibung";        snprintf(all_val[2], 26, "%s", cfg_auto_caps ? "[ AN ]" : "[ AUS ]");
        all_lbl[3] = "Analog-Stick Cursor-Speed";           snprintf(all_val[3], 26, "%s", ana_s[cfg_analog_turbo % 3]);
        all_lbl[4] = "Tastatur beim App-Start";             snprintf(all_val[4], 26, "%s", cfg_kb_boot_hide ? "[ AUSGEBLENDET ]" : "[ SICHTBAR ]");
        all_lbl[5] = "Tastatur beim Antworten einklappen";  snprintf(all_val[5], 26, "%s", cfg_kb_autohide ? "[ AUTO-HIDE ]" : "[ BLEIBT AN ]");
        all_lbl[6] = "Tastatur-Klickton beim Tippen";       snprintf(all_val[6], 26, "%s", cfg_key_click ? "[ AN ]" : "[ AUS ]");
        all_lbl[7] = "Einstellungen schliessen";            snprintf(all_val[7], 26, "[ ZURUECK ]");
    } else if (tab_idx == 2) {
        const char *voi_s[3] = { "[ KATJA (DE) ]", "[ CONRAD (DE) ]", "[ HYBRID AUTO ]" };
        const char *spd_s[4] = { "[ 0.8x LANGSAM ]", "[ 1.0x NORMAL ]", "[ 1.2x SCHNELL ]", "[ 1.4x TURBO ]" };
        const char *pit_s[3] = { "[ TIEF ]", "[ NORMAL ]", "[ HOCH ]" };
        const char *spk_s[3] = { "[ AUS ]", "[ IMMER ]", "[ NUR KURZE ]" };
        const char *bst_s[3] = { "[ NORMAL ]", "[ +3dB KLAR ]", "[ +6dB MAX ]" };
        const char *chm_s[3] = { "[ STUMM ]", "[ GONG ]", "[ PIEP ]" };
        const char *pau_s[3] = { "[ KURZ ]", "[ NORMAL ]", "[ LANG ]" };
        all_lbl[0] = "Deutsche KI-Stimme waehlen";          snprintf(all_val[0], 26, "%s", voi_s[voice_label_idx % 3]);
        all_lbl[1] = "Sprechgeschwindigkeit";               snprintf(all_val[1], 26, "%s", spd_s[cfg_tts_speed % 4]);
        all_lbl[2] = "Stimmhoehe (Pitch-Modulation)";       snprintf(all_val[2], 26, "%s", pit_s[cfg_tts_pitch % 3]);
        all_lbl[3] = "Antworten automatisch vorlesen";      snprintf(all_val[3], 26, "%s", spk_s[cfg_auto_speak % 3]);
        all_lbl[4] = "Lautsprecher-Verstaerkung";           snprintf(all_val[4], 26, "%s", bst_s[cfg_audio_boost % 3]);
        all_lbl[5] = "Start-Signalton beim Hochfahren";     snprintf(all_val[5], 26, "%s", chm_s[cfg_boot_chime % 3]);
        all_lbl[6] = "Satzzeichen-Pausenlaenge";            snprintf(all_val[6], 26, "%s", pau_s[cfg_tts_pause % 3]);
        all_lbl[7] = "Stimmen-Test jetzt abspielen";        snprintf(all_val[7], 26, "%s", toast_code == 3 ? "[ LAEUFT... ]" : "[ TESTEN ]");
    } else if (tab_idx == 3) {
        const char *tr_lbl[5] = {
            "1. Satz: 'Hallo!' einsprechen",
            "2. Satz: 'Wie spaet ist es?'",
            "3. Befehl: 'Status' einsprechen",
            "4. Befehl: 'Hilfe' einsprechen",
            "5. Satz: 'Wie wird das Wetter?'"
        };
        for (int s = 0; s < 5; ++s) {
            all_lbl[s] = tr_lbl[s];
            snprintf(all_val[s], 26, "%s", psp_mic_is_slot_trained(s) ? "[ TRAINIERT ]" : "[ X HALTEN ]");
        }
    } else if (tab_idx == 4) {
        const char *th_s[12] = {
            "[ GEMINI DARK ]", "[ OLED BLACK ]", "[ PSP XMB BLAU ]", "[ CYBER NEON ]",
            "[ MATRIX GRUEN ]", "[ WARM AMBER ]", "[ NORD ARCTIC ]", "[ DRACULA VIOLET ]",
            "[ RUBIN CRIMSON ]", "[ GOLD CARBON ]", "[ SUNSET CORAL ]", "[ OCEAN TEAL ]"
        };
        const char *scl_s[4] = { "[ 100% NORMAL ]", "[ 115% LUFTIG ]", "[ 130% GROSS ]", "[ 85% KOMPAKT ]" };
        const char *kbh_s[4] = { "[ MINI (76px) ]", "[ FLACH (88px) ]", "[ NORMAL 102px ]", "[ HOCH (116px) ]" };
        const char *gap_s[3] = { "[ ENG (1px) ]", "[ NORMAL (2px) ]", "[ LUFTIG (4px) ]" };
        const char *lsp_s[4] = { "[ ENG (10px) ]", "[ NORMAL (12px) ]", "[ WEIT (15px) ]", "[ EXTRA (18px) ]" };
        const char *bwd_s[3] = { "[ SCHMAL (72%) ]", "[ NORMAL (85%) ]", "[ BREIT (95%) ]" };
        const char *bat_s[3] = { "[ PROZENT ]", "[ VOLT (mV) ]", "[ RESTZEIT ]" };
        const char *clk_s[3] = { "[ 24-STUNDEN ]", "[ 12-STUNDEN ]", "[ + SEKUNDEN ]" };
        all_lbl[0] = "Farbschema (12 Designs)";           snprintf(all_val[0], 26, "%s", th_s[cfg_theme_idx % 12]);
        all_lbl[1] = "Skalierung (0-200%)";              snprintf(all_val[1], 26, cfg_ui_scale == 100 ? "[ 100%% OPTIMAL ]" : "[ %d%% ]", cfg_ui_scale);
        all_lbl[2] = "Tastatur-Hoehe (Pixel)";            snprintf(all_val[2], 26, "%s", kbh_s[cfg_kb_height % 4]);
        all_lbl[3] = "Tasten-Abstand (Key-Gap)";          snprintf(all_val[3], 26, "%s", gap_s[cfg_key_gap % 3]);
        all_lbl[4] = "Chat-Zeilenabstand";                snprintf(all_val[4], 26, "%s", lsp_s[cfg_line_space % 4]);
        all_lbl[5] = "Sprechblasen-Breite";               snprintf(all_val[5], 26, "%s", bwd_s[cfg_bubble_width % 3]);
        all_lbl[6] = "Menue-Ansicht (Abstaende)";         snprintf(all_val[6], 26, "%s", cfg_settings_spacious ? "[ 4x LUFTIG ]" : "[ 5x KOMPAKT ]");
        all_lbl[7] = "Akku-Anzeige oben rechts";          snprintf(all_val[7], 26, "%s", bat_s[cfg_bat_volt_mode % 3]);
        all_lbl[8] = "Uhrzeit-Format oben rechts";        snprintf(all_val[8], 26, "%s", clk_s[cfg_clock_mode % 3]);
        all_lbl[9] = "5er-Aktionsleiste im Chat";         snprintf(all_val[9], 26, "%s", cfg_show_footer_bar ? "[ SICHTBAR ]" : "[ AUS ]");
        all_lbl[10]= "Einstellungen schliessen";          snprintf(all_val[10],26, "[ ZURUECK ]");
    } else if (tab_idx == 5) {
        const char *cpu_s[6] = {
            "[ 333/166 MAX OC ]", "[ 133/333 AUTO ]", "[ 133/66 ECO ]",
            "[ 222/111 STOCK ]", "[ 266/133 BOOST ]", "[ 300/150 TURBO ]"
        };
        int cpu = scePowerGetCpuClockFrequency();
        int volt = scePowerGetBatteryVolt();
        int temp = scePowerGetBatteryTemp();
        all_lbl[0] = "MIPS R4000 CPU & Bus-Takt (OC)";     snprintf(all_val[0], 26, "%s", cpu_s[cfg_cpu_powersave % 6]);
        all_lbl[1] = "VFPU Vektor-Koprozessor (128-Bit)";   snprintf(all_val[1], 26, "%s", cfg_vfpu_turbo ? "[ AKTIV / TURBO ]" : "[ STANDARD ]");
        all_lbl[2] = "Media Engine & Audio-DSP (VME)";      snprintf(all_val[2], 26, "%s", cfg_me_dsp_mode ? "[ 166MHz DSP ]" : "[ STROMSPAR ]");
        all_lbl[3] = "GE Grafik-Chip (sceGu Hardware)";     snprintf(all_val[3], 26, "%s", cfg_ge_vsync ? "[ DMA + VSYNC ]" : "[ DMA FAST ]");
        const char *ram_s[2] = { "[ PSP-1000 14MB ]", "[ PSP-1000 12MB ]" };
        all_lbl[4] = "PSP-1000 RAM-Cache Profil";        snprintf(all_val[4], 26, "%s", ram_s[cfg_ram_mode % 2]);
        all_lbl[5] = "UMD-Laufwerk Stromspar-Standby";      snprintf(all_val[5], 26, "%s", cfg_umd_standby ? "[ STANDBY AN ]" : "[ BEREIT ]");
        all_lbl[6] = "USB-Controller (ms0: Kartenleser)";   snprintf(all_val[6], 26, "%s", usb_live_active ? "[ VERBUNDEN ]" : "[ STARTEN ]");
        all_lbl[7] = "WLAN-Chip (802.11b Auto-Sleep)";      snprintf(all_val[7], 26, "%s", cfg_wlan_save ? "[ AUTO-SLEEP ]" : "[ IMMER AN ]");
        all_lbl[8] = "SIRCS Infrarot-Chip (TV-Signal)";     snprintf(all_val[8], 26, "%s", toast_code == 9 ? "[ GESENDET! ]" : "[ IR SENDEN ]");
        all_lbl[9] = "LCD-Backlight Anti-Dimming";          snprintf(all_val[9], 26, "%s", cfg_lcd_nodim ? "[ DAUER-HELL ]" : "[ AUTO-DIMM ]");
        all_lbl[10] = "Memory Stick Read-Ahead Cache";      snprintf(all_val[10], 26, "%s", cfg_ms_readahead ? "[ 128KB TURBO ]" : "[ 64KB NORMAL ]");
        all_lbl[11] = "CPU-Scratchpad SRAM (0x00010000)";   snprintf(all_val[11], 26, "%s", cfg_scratchpad ? "[ AKTIV (16KB) ]" : "[ STANDARD ]");
        all_lbl[12] = "Audio-DAC Ausgangs-Profil";          snprintf(all_val[12], 26, "%s", cfg_audio_out ? "[ MONO LAUTSP. ]" : "[ STEREO 44.1K ]");
        all_lbl[13] = "Syscon Schlaf-Sperre (PowerGuard)";  snprintf(all_val[13], 26, "%s", cfg_power_guard ? "[ KEIN SLEEP ]" : "[ NORMAL ]");
        all_lbl[14] = "Hardware-Chips Optimal-Reset";       snprintf(all_val[14], 26, "%s", toast_code == 10 ? "[ OPTIMIERT! ]" : "[ RESET 333MHz ]");
    } else if (tab_idx == 6) {
        all_lbl[0] = "Alle 55 Einstellungen speichern";     snprintf(all_val[0], 26, "%s", toast_code == 1 ? "[ GESPEICHERT! ]" : "[ SPEICHERN ]");
        all_lbl[1] = "Werkseinstellungen wiederherstellen"; snprintf(all_val[1], 26, "%s", toast_code == 4 ? "[ ZURUECKGESETZT ]" : "[ RESET ALL ]");
        all_lbl[2] = "Gespeicherte Notizen leeren";         snprintf(all_val[2], 26, "%s", toast_code == 5 ? "[ GELEERT! ]" : "[ LOESCHEN ]");
        all_lbl[3] = "Chat-Protokoll (chat_history) leeren";snprintf(all_val[3], 26, "%s", toast_code == 6 ? "[ GELEERT! ]" : "[ LOESCHEN ]");
        all_lbl[4] = "KI-Lern- & Stimmprofil Reset";        snprintf(all_val[4], 26, "%s", toast_code == 2 ? "[ GELOESCHT! ]" : "[ RESET ]");
        all_lbl[5] = "Syscon Live (Takt / Temp / mV)";      snprintf(all_val[5], 26, "[ %dMHz %dC %dmV ]", scePowerGetCpuClockFrequency(), scePowerGetBatteryTemp(), scePowerGetBatteryVolt());
        all_lbl[6] = "Laufzeit-Umgebung & Firmware";        snprintf(all_val[6], 26, "[ PSP CFW 6.60 ]");
        all_lbl[7] = "Einstellungen schliessen";            snprintf(all_val[7], 26, "[ ZURUECK ]");
    }

    int vis_rows = cfg_settings_spacious ? 4 : 5;
    int row_step = cfg_settings_spacious ? 35 : 27;
    int row_box_h = cfg_settings_spacious ? 28 : 22;
    int txt_off_y = cfg_settings_spacious ? 10 : 7;

    for (int i = 0; i < vis_rows; ++i) {
        int idx = scroll_off + i;
        if (idx >= total_items) break;
        int ry = 62 + i * row_step;
        int sel = (idx == item_idx);
        u32 rbg = sel ? 0xFF3B3734u : 0xFF25221Fu;
        st_round_rect(22, ry, 436, row_box_h, rbg);
        if (sel) psp_ge_fill_rect(23, ry + 4, 3, row_box_h - 8, 0xFFF48542u);
        st_str(32, ry + txt_off_y, all_lbl[idx], 0xFFFFFFFFu, rbg);

        /* Abgesetzte Wert-Pille rechts fuer maximale Uebersichtlichkeit */
        int vw = (int)strlen(all_val[idx]) * 7 + 10;
        int vx_box = 452 - vw;
        u32 vpill = sel ? 0xFF26384Du : 0xFF1B1E22u;
        st_round_rect(vx_box, ry + 3, vw, row_box_h - 6, vpill);
        st_str(vx_box + 5, ry + txt_off_y, all_val[idx], sel ? 0xFF88CCFFu : 0xFF88FFAAu, vpill);
    }

    char foot_s[64];
    snprintf(foot_s, sizeof(foot_s), "[</>] Kartei | [^/v] Scrollen (%d/%d) | [X] Aendern", item_idx + 1, total_items);
    st_str(24, 216, foot_s, 0xFF9AA0A6u, win_bg);
}
