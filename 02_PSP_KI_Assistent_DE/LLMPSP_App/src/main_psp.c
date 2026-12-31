#include <kubridge.h>
#include "psp_ki_accel.h"
#include "psp_calc_ui.h"
#include "psp_imggen.h"
#include "psp_knowledge.h"
#include "falcon_h1.h"
#include "falcon_ui.h"
#include "psp_tts.h"
#include "gboard_ui.h"
#include "psp_ge_ui.h"
#include "psp_hw_ext.h"
#include "psp_explorer.h"
#include "psp_rlhf.h"
#include "psp_settings.h"
static int __attribute__((unused)) footer_sel = 1;
static int mic_rec_mode = 0;
static int mic_rec_frames = 0;
static int train_rec_slot = -1;
static int train_rec_frames = 0;
static char last_user_q[256] = "";
static char last_ai_a[512] = "";
#include "psp_mic.h"
static int __attribute__((unused)) ptt_held = 0;
static int __attribute__((unused)) ptt_hw = 0;
static const char *g_live_prompt = "";
#include <psploadexec.h>
static char current_model_label[48];

#include <psppower.h>
#include <psprtc.h>
#include <pspsysmem.h>
#include <pspiofilemgr.h>
#include <stdlib.h>


#include <pspctrl.h>
#include <pspdebug.h>
#include <pspkernel.h>
#include <psppower.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspsysmem.h>
#include <pspsuspend.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

PSP_MODULE_INFO("LLMPSP", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-2048);

#define PROMPT_BYTES 768
#define TOKEN_CAPACITY 512

static volatile int exiting;
/* Latched by the power-guard thread so a short Circle tap between
 * token boundaries still cancels the reply; cleared at turn start. */
static volatile int stop_requested;
static int volatile_locked;

/* ------------------------------------------------------------------ */
/* Crash-forensics trace                                               */
/* ------------------------------------------------------------------ */

/* Written with raw sceIo calls and reopened after each flush so the last
 * line always reaches the card, even if the console dies immediately
 * afterwards. llmpsp_trace.txt sits next to EBOOT.PBP. */
static SceUID trace_fd = -1;
static char trace_path[512];

static void trace_line(const char *format, ...) {
    char line[256];
    int length;
    va_list args;
    if (trace_fd < 0) return;
    va_start(args, format);
    length = vsnprintf(line, sizeof(line) - 2, format, args);
    va_end(args);
    if (length < 0) return;
    if (length > (int)sizeof(line) - 2) length = (int)sizeof(line) - 2;
    line[length++] = '\n';
    sceIoWrite(trace_fd, line, length);
}

static void __attribute__((unused)) trace_sync(void) {
    if (trace_fd < 0) return;
    sceIoClose(trace_fd);
    trace_fd = sceIoOpen(trace_path,
                         PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
}

static void trace_open(int argc, char **argv) {
    /* Raw sceIo paths must be absolute (device-prefixed): derive the
     * EBOOT directory from argv[0], falling back to the newlib cwd. */
    char *slash;
    trace_path[0] = '\0';
    if (argc > 0 && argv[0] && strlen(argv[0]) + 24 < sizeof(trace_path)) {
        strcpy(trace_path, argv[0]);
        slash = strrchr(trace_path, '/');
        if (!slash) slash = strrchr(trace_path, '\\');
        if (slash) strcpy(slash + 1, "llmpsp_trace.txt");
        else trace_path[0] = '\0';
    }
    if (!trace_path[0]) {
        if (!getcwd(trace_path, sizeof(trace_path) - 24)) return;
        strcat(trace_path, "/llmpsp_trace.txt");
    }
    trace_fd = sceIoOpen(trace_path,
                         PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
}

static void trace_power_state(const char *when) {
    trace_line("[battery] %s: percent %d, ac %d, low %d", when,
               scePowerGetBatteryLifePercent(), scePowerIsPowerOnline(),
               scePowerIsLowBattery());
}

/* ------------------------------------------------------------------ */
/* System setup                                                        */
/* ------------------------------------------------------------------ */

/* Disable every FPU exception enable bit and flush denormals to zero.
 * The real fix for the on-device overflow crash is the numerically
 * stable silu() in falcon_h1.c; this removes the remaining trap
 * surface. */
static void setup_fpu(void) {
    unsigned int fcr;
    __asm__ volatile ("cfc1 %0, $31" : "=r"(fcr));
    fcr &= ~0x00000f80u;
    fcr |= 0x01000000u;
    __asm__ volatile ("ctc1 %0, $31" : : "r"(fcr));
}

/* The CPU runs at least at 333 MHz: homebrew often starts at 222, so a
 * lower clock is raised to 333/166. A clock already at or above 333 (CFW
 * setting or overclock plugin) is left exactly as it is, never lowered.
 * Returns what it did, for the trace. */
static const char *ensure_min_clock(void) {
    if (scePowerGetCpuClockFrequency() >= 333) return "left as set";
    scePowerSetClockFrequency(333, 333, 166);
    
    return "raised to the 333 minimum";
}

/* Real CPU speed, for the trace: an overclock plugin may not change what
 * scePowerGetCpuClockFrequency reports. Times a three-instruction loop
 * whose taken branch makes it 5.04 cycles per iteration (measured on a
 * PSP-2000, tools/bench_psp.c); about 30 ms at 333 MHz. */
static unsigned int measure_mhz(void) {
    unsigned int n = 2000000u, started, elapsed;
    started = sceKernelGetSystemTimeLow();
    __asm__ volatile (
        ".set push\n"
        ".set noreorder\n"
        "1:\n"
        "addiu  %[n], %[n], -1\n"
        "bnez   %[n], 1b\n"
        "nop\n"
        ".set pop\n"
        : [n] "+r"(n));
    elapsed = sceKernelGetSystemTimeLow() - started;
    if (!elapsed) return 0;
    return (unsigned int)(2000000.0 * 5.04 / (double)elapsed);
}

static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    exiting = 1;
    return 0;
}

static int power_callback(int unknown, int power_info, void *common) {
    (void)unknown; (void)common;
    trace_line("[power] event 0x%08x%s%s%s%s%s", power_info,
               (power_info & PSP_POWER_CB_SUSPENDING) ? " SUSPENDING" : "",
               (power_info & PSP_POWER_CB_STANDBY) ? " STANDBY" : "",
               (power_info & PSP_POWER_CB_RESUMING) ? " RESUMING" : "",
               (power_info & PSP_POWER_CB_BATTERY_LOW) ? " BATTERY_LOW" : "",
               (power_info & PSP_POWER_CB_POWER_SWITCH) ? " POWER_SWITCH" : "");
    /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    int callback;
    (void)args; (void)argp;
    callback = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    if (callback >= 0) sceKernelRegisterExitCallback(callback);
    callback = sceKernelCreateCallback("Power Callback", power_callback, NULL);
    if (callback >= 0) scePowerRegisterCallback(0, callback);
    sceKernelSleepThreadCB();
    return 0;
}
static void setup_callbacks(void) {
    int thread = sceKernelCreateThread("update_thread", callback_thread,
                                       0x11, 0x2000, PSP_THREAD_ATTR_USER, NULL);
    if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
}

static int power_guard_thread(SceSize args, void *argp) {
    int ticks = 0;
    (void)args; (void)argp;
    while (!exiting) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_CIRCLE) stop_requested = 1;
        if (++ticks >= 25) {
            scePowerTick(PSP_POWER_TICK_ALL);
            ticks = 0;
        }
        sceKernelDelayThread(20000);
    }
    return 0;
}
static int setup_power_guard(void) {
    int thread = sceKernelCreateThread("power_guard", power_guard_thread,
                                       0x18, 0x4000, PSP_THREAD_ATTR_USER, NULL);
    if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
    return thread;
}

/* ------------------------------------------------------------------ */
/* Screen                                                              */
/* ------------------------------------------------------------------ */

/* White, the colour pspDebugScreenPrintf uses by default. */
#define UI_TEXT_COLOR 0xFFFFFFFFu

static char ui_grid[UI_ROWS][UI_COLS + 1];
static char ui_shadow[UI_ROWS][UI_COLS + 1];
static int ui_shadow_valid;
static FalconUiState ui_state;
static char status_text[UI_COLS + 1];

/* Composes the screen and blits only the rows that actually changed,
 * which keeps redraws during generation down to a line or two.
 *
 * Rows sit at the explicit pixel positions falcon_ui_row_y() gives them
 * (chat lines carry leading; see falcon_ui.h), not on the debug screen's
 * own 8-pixel row pitch, so they cannot go through the cursor-based
 * pspDebugScreenPrintf. pspDebugScreenPutChar takes pixel coordinates
 * and paints the whole 7x8 cell, background included, so a redrawn row
 * still needs no separate clear and the leading between rows keeps the
 * background pspDebugScreenClear() left there. */

#include <pspge.h>

static void ui_fill_rect(int x, int y, int w, int h, u32 abgr) {
    u32 *vram = (u32 *)0x44000000;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x;
    if (y + h > 272) h = 272 - y;
    for (int py = y; py < y + h; ++py) {
        u32 *row_ptr = vram + py * 512 + x;
        for (int px = 0; px < w; ++px) {
            row_ptr[px] = abgr;
        }
    }
}

static void __attribute__((unused)) ui_draw_box(int x, int y, int w, int h, u32 fill_col, u32 border_col) {
    ui_fill_rect(x, y, w, h, fill_col);
    ui_fill_rect(x, y, w, 1, border_col);
    ui_fill_rect(x, y + h - 1, w, 1, border_col);
    ui_fill_rect(x, y, 1, h, border_col);
    ui_fill_rect(x + w - 1, y, 1, h, border_col);
}


static void draw_analog_clock_icon(int x, int y, u32 col) {
    u32 *vram = (u32 *)0x44000000;
    /* 9x9 Kreis-Zifferblatt */
    static const unsigned short ring[9] = {
        0x07C, 0x082, 0x101, 0x101, 0x101, 0x101, 0x101, 0x082, 0x07C
    };
    for (int r = 0; r < 9; ++r) {
        for (int c = 0; c < 9; ++c) {
            if (ring[r] & (1 << (8 - c))) {
                vram[(y + r) * 512 + (x + c)] = col;
            }
        }
    }
    /* Zeiger (12 Uhr & 3 Uhr) */
    vram[(y + 2) * 512 + (x + 4)] = col;
    vram[(y + 3) * 512 + (x + 4)] = col;
    vram[(y + 4) * 512 + (x + 4)] = col;
    vram[(y + 4) * 512 + (x + 5)] = col;
    vram[(y + 4) * 512 + (x + 6)] = col;
}



static void chat_round_rect(int x, int y, int w, int h, u32 col) {
    if (w < 4 || h < 4) { psp_ge_fill_rect(x, y, w, h, col); return; }
    psp_ge_fill_rect(x + 2, y, w - 4, h, col);
    psp_ge_fill_rect(x + 1, y + 1, w - 2, h - 2, col);
    psp_ge_fill_rect(x, y + 2, w, h - 4, col);
}


static void set_status(const char *format, ...);

static void __attribute__((unused)) perform_full_chat_reset(char *prompt_buf, size_t prompt_sz) {
    prompt_buf[0] = '\0';
    gboard_update_suggestions(prompt_buf);
    ui_shadow_valid = 0;
    gboard_mark_dirty();
}

static void execute_footer_action(int idx) {
    const char *q = last_user_q[0] ? last_user_q : "Begruessung";
    const char *a = last_ai_a[0] ? last_ai_a : "Hallo! Ich bin dein PSP-KI-Assistent.";
    if (idx == 0) {
        FILE *cf = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/clipboard.txt", "wb");
        if (!cf) cf = fopen("clipboard.txt", "wb");
        if (cf) { fprintf(cf, "%s\n", a); fclose(cf); }
        set_status("Letzter Antwort-Block kopiert (clipboard.txt)!");
    } else if (idx == 1) {
        FILE *sf = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/shared_reply.txt", "wb");
        if (!sf) sf = fopen("shared_reply.txt", "wb");
        if (sf) { fprintf(sf, "Frage: %s\nAntwort: %s\n", q, a); fclose(sf); }
        set_status("Antwort geteilt (shared_reply.txt)!");
    } else if (idx == 2) {
        rlhf_record_feedback(q, a, 1);
        set_status("Daumen hoch! KI hat diesen guten Stil gelernt.");
    } else if (idx == 3) {
        rlhf_record_feedback(q, a, -1);
        set_status("Daumen runter! KI vermeidet diesen Stil kuenftig.");
    } else {
        int g = 0, b = 0;
        rlhf_get_stats(&g, &b);
        char st[96];
        snprintf(st, sizeof(st), "KI-Lernstand: %d gute / %d verbesserte Antworten", g, b);
        set_status(st);
    }
    ui_shadow_valid = 0;
}

static void draw_chat_footer_icons(int x, int y, u32 col, u32 bg) {
    u32 *vram = (u32 *)0x44000000;
    static const unsigned char icons[5][8] = {
        { 0x3E,0x22,0x6A,0x4A,0x4E,0x40,0x78,0x00 }, /* 0: Ganzen Antwort-Block kopieren */
        { 0x0C,0x14,0x64,0x98,0x64,0x14,0x0C,0x00 }, /* 1: Teilen */
        { 0x0C,0x0C,0x0C,0x7E,0x7F,0x7F,0x7E,0x00 }, /* 2: Daumen hoch (Gut gelernt) */
        { 0x7E,0x7F,0x7F,0x7E,0x0C,0x0C,0x0C,0x00 }, /* 3: Daumen runter (Vermeiden) */
        { 0x18,0x18,0x00,0x18,0x18,0x00,0x18,0x18 }  /* 4: Drei Punkte (Lern-Status) */
    };
    for (int k = 0; k < 5; ++k) {
        int bx = x + k * 18;
        int cur_f_sel = gboard_get_chat_icon_sel();
        int is_sel = (k == cur_f_sel);
        u32 ibg = is_sel ? 0xFFE8731Au : bg;
        u32 icol = is_sel ? 0xFFFFFFFFu : col;
        if (is_sel) psp_ge_fill_rect(bx - 2, y - 1, 12, 10, ibg);
        for (int r = 0; r < 8; ++r) {
            for (int c = 0; c < 8; ++c) {
                int px = bx + c, py = y + r;
                if (px >= 0 && px < 480 && py >= 0 && py < 272) {
                    vram[py * 512 + px] = (icons[k][r] & (0x80 >> c)) ? icol : ibg;
                }
            }
        }
    }
}

static void draw_bolt_icon(int x, int y, u32 col) {
    u32 *vram = (u32 *)0x44000000;
    static const unsigned char bolt[8] = {
        0x18, 0x30, 0x60, 0xFE, 0x0C, 0x18, 0x30, 0x00
    };
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            if (bolt[r] & (0x80 >> c)) {
                vram[(y + r) * 512 + (x + c)] = col;
            }
        }
    }
}

static void draw_battery_icon(int x, int y, int percent, u32 col) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    /* Batterie-Gehaeuse (13x8 px) + Pluspol rechts (2x4 px) */
    ui_fill_rect(x, y, 13, 1, col);
    ui_fill_rect(x, y + 7, 13, 1, col);
    ui_fill_rect(x, y, 1, 8, col);
    ui_fill_rect(x + 12, y, 1, 8, col);
    ui_fill_rect(x + 13, y + 2, 2, 4, col);

    /* Fuellstand innen (max. 9 px breit) */
    int fill_w = (percent * 9 + 50) / 100;
    if (percent > 0 && fill_w < 1) fill_w = 1;
    if (fill_w > 0) {
        ui_fill_rect(x + 2, y + 2, fill_w, 4, col);
    }
}

static void draw_gemini_home_backdrop(void) {
    u32 *vram = (u32 *)0x44000000;
    for (int py = 96; py < 146; py += 4) {
        for (int px = 12; px < 468; px += 5) {
            int dx = px - 240, dy = py - 146;
            int dist2 = (dx * dx) / 6 + dy * dy;
            if (dist2 < 3200) {
                u32 dot_col = (px < 240) ? 0xFF662244u : 0xFF773322u;
                if (dist2 < 1400) dot_col = 0xFF994455u;
                vram[py * 512 + px] = dot_col;
            }
        }
    }
    int cx = 240, cy = 46;
    for (int dy = -8; dy <= 8; ++dy) {
        int span = 8 - (dy < 0 ? -dy : dy);
        span = (span * span) / 8;
        for (int dx = -span; dx <= span; ++dx) {
            u32 col = 0xFFFF8833u;
            if (dx < 0 && dy <= 0) col = 0xFF3344EEu;
            else if (dx < 0 && dy > 0) col = 0xFF22BBFFu;
            else if (dx >= 0 && dy > 0) col = 0xFF55CC44u;
            vram[(cy + dy) * 512 + (cx + dx)] = col;
        }
    }
    const char *hero = "Worauf wollen wir uns konzentrieren?";
    int hx = (480 - (int)strlen(hero) * UI_FONT_WIDTH) / 2;
    pspDebugScreenSetBackColor(0xFF0C0A08u);
    for (int i = 0; hero[i]; ++i) {
        pspDebugScreenPutChar(hx + i * UI_FONT_WIDTH, 64, 0xFFF4F6F8u, (unsigned char)hero[i]);
    }
}

static void ui_refresh(void) {
    int row;
    static int last_min = -1, last_bat = -999;
    ScePspDateTime dt;
    sceRtcGetCurrentClockLocalTime(&dt);
    int charging = scePowerIsBatteryCharging();
    int raw_pct  = scePowerGetBatteryLifePercent();
    int raw_volt = scePowerGetBatteryVolt();
    int has_bat  = (raw_pct >= 0 && raw_pct <= 100) || (raw_volt > 3000);
    int bat      = raw_pct;
    if (has_bat && (bat < 0 || bat > 100)) {
        bat = ((raw_volt - 3400) * 100) / 750;
        if (bat < 1) bat = 1;
        if (bat > 100) bat = 100;
    }

    ui_state.status = status_text;
    falcon_ui_compose(&ui_state, ui_grid);

    u32 chat_th_bg = 0xFF141313u, chat_th_card = 0xFF282624u, chat_th_key = 0xFF2E2C2Au, chat_th_acc = 0xFFE8731Au;
    settings_get_theme_colors(&chat_th_bg, &chat_th_card, &chat_th_key, &chat_th_acc);
    if (!ui_shadow_valid) {
        ui_fill_rect(0, 0, 480, 272, chat_th_bg);
        gboard_mark_dirty();
        last_min = -1;
    }

    int has_chat_msgs = 0;
    for (row = UI_ROW_CHAT; row < UI_ROW_SEP_KEYS - 2; ++row) {
        if (strncmp(ui_grid[row], "> DU:", 5) == 0 || strncmp(ui_grid[row], "< KI:", 5) == 0) {
            has_chat_msgs = 1;
            break;
        }
    }

    int active_speaker = 0; /* 1 = DU (rechts), 2 = KI (links) */
    int row_h_step = falcon_ui_row_y(UI_ROW_CHAT + 1) - falcon_ui_row_y(UI_ROW_CHAT);
    if (row_h_step < 9) row_h_step = 9;
    int max_bub_chars = (cfg_bubble_width == 0) ? 38 : ((cfg_bubble_width == 2) ? 54 : 46);
    for (row = 0; row < UI_ROWS; ++row) {
        int y;
        u32 row_color = 0xFFF2F5F8u, bg_color = 0xFF0C0A08u;
        if (!gboard_is_hidden() && row >= UI_ROW_SEP_KEYS) continue;

        if (row == UI_ROW_HEADER) {
            if (ui_shadow_valid && dt.minute == last_min && bat == last_bat) continue;
            last_min = dt.minute; last_bat = bat;
            ui_fill_rect(0, 0, 480, 15, 0xFF0C0A08u);
            ui_fill_rect(8, 2, 16, 11, 0xFF221E1Au);
            pspDebugScreenSetBackColor(0xFF221E1Au);
            pspDebugScreenPutChar(12, 4, 0xFFCCCCCCu, '=');

            pspDebugScreenSetBackColor(0xFF0C0A08u);
            const char *mname = current_model_label;
            for (int i = 0; mname[i]; ++i) {
                pspDebugScreenPutChar(32 + i * UI_FONT_WIDTH, 4, 0xFFE2E6ECu, (unsigned char)mname[i]);
            }

            u32 bat_col = 0xFF55FF55u;          /* Gruen (> 25%) */
            if (!has_bat) bat_col = 0xFFFFFFFFu;       /* Weiss bei reinem Netzteilbetrieb */
            else if (bat <= 8) bat_col = 0xFF3333FFu;  /* Rot (<= 8%) */
            else if (bat <= 25) bat_col = 0xFF33E5FFu; /* Gelb (<= 25%) */

            char time_str[12], bat_str[12];
            snprintf(time_str, sizeof(time_str), "%02d:%02d", dt.hour, dt.minute);
            if (has_bat) snprintf(bat_str, sizeof(bat_str), "%d%%", bat);
            else snprintf(bat_str, sizeof(bat_str), "AC");

            int total_w = (int)strlen(time_str) * UI_FONT_WIDTH + 14 +
                          (int)strlen(bat_str) * UI_FONT_WIDTH + (charging ? 29 : 18);
            int bx = 480 - total_w - 8;
            ui_fill_rect(bx - 4, 2, 480 - bx - 2, 11, 0xFF221E1Au);
            pspDebugScreenSetBackColor(0xFF221E1Au);

            int cx_pos = bx;
            for (int i = 0; time_str[i]; ++i) {
                pspDebugScreenPutChar(cx_pos, 4, 0xFFFFFFFFu, (unsigned char)time_str[i]);
                cx_pos += UI_FONT_WIDTH;
            }
            draw_analog_clock_icon(cx_pos + 2, 3, 0xFFFFFFFFu);
            cx_pos += 15;

            for (int i = 0; bat_str[i]; ++i) {
                pspDebugScreenPutChar(cx_pos, 4, bat_col, (unsigned char)bat_str[i]);
                cx_pos += UI_FONT_WIDTH;
            }
            draw_battery_icon(cx_pos + 2, 4, has_bat ? bat : 100, bat_col);
            if (charging) { draw_bolt_icon(cx_pos + 19, 4, 0xFF33E5FFu); }
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        }

        if (row == UI_ROW_TOPSTATUS) {
            if (ui_shadow_valid && memcmp(ui_shadow[row], ui_grid[row], UI_COLS) == 0) continue;
            ui_fill_rect(0, 15, 480, 10, 0xFF0C0A08u);
            pspDebugScreenSetBackColor(0xFF0C0A08u);
            for (int column = 0; column < UI_COLS; ++column) {
                pspDebugScreenPutChar(10 + column * UI_FONT_WIDTH, 16, 0xFF88AACC,
                                      (unsigned char)ui_grid[row][column]);
            }
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        }

        if (!has_chat_msgs) {
            if (!ui_shadow_valid && row == UI_ROW_CHAT) draw_gemini_home_backdrop();
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        }

        if (ui_shadow_valid && memcmp(ui_shadow[row], ui_grid[row], UI_COLS) == 0) continue;

        y = falcon_ui_row_y(row);
        int max_chat_y = gboard_is_hidden() ? 236 : 136;
        if (y < 27 || y > max_chat_y) { memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1); continue; }

        if (strncmp(ui_grid[row], "> ", 2) == 0 && strncmp(ui_grid[row], "> DU:", 5) != 0) {
            /* Live-Entwurf oben komplett unterdruecken -> erscheint nur in Frag PSP-KI Pill! */
            ui_fill_rect(0, y - 1, 480, 10, 0xFF0C0A08u);
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        }
        u32 gem_bg = chat_th_bg, gem_card = chat_th_card, gem_acc = chat_th_acc;
        if (strncmp(ui_grid[row], "----", 4) == 0 || strncmp(ui_grid[row], "====", 4) == 0) {
            active_speaker = 0;
            psp_ge_fill_rect(0, y - 2, 480, row_h_step, gem_bg);
            pspDebugScreenSetBackColor(gem_bg);
            if (cfg_show_disclaimer) {
                const char *disc = "KI-Antworten koennen Fehler enthalten.";
                for (int ci = 0; disc[ci]; ++ci) pspDebugScreenPutChar(26 + ci * 7, y, 0xFF777B80u, (unsigned char)disc[ci]);
            }
            if (cfg_show_footer_bar) {
                draw_chat_footer_icons(378, y, 0xFF9AA0A6u, gem_bg);
            }
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        }

        int is_du_head = (strncmp(ui_grid[row], "> DU:", 5) == 0);
        int is_ki_head = (strncmp(ui_grid[row], "< KI:", 5) == 0);
        if (is_du_head) active_speaker = 1;
        else if (is_ki_head) active_speaker = 2;

        const char *txt_ptr = ui_grid[row];
        if (is_du_head || is_ki_head) {
            txt_ptr += 5;
            while (*txt_ptr == ' ') txt_ptr++;
        } else {
            while (*txt_ptr == ' ') txt_ptr++;
        }

        int tlen = (int)strlen(txt_ptr);
        while (tlen > 0 && txt_ptr[tlen - 1] == ' ') tlen--;

        psp_ge_fill_rect(0, y - 2, 480, row_h_step, gem_bg);
        if (tlen == 0) {
            active_speaker = 0;
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        }

        if (tlen > max_bub_chars) tlen = max_bub_chars;
        char line_clean[64];
        memcpy(line_clean, txt_ptr, (size_t)tlen);
        line_clean[tlen] = 0;

        if (active_speaker == 1) {
            /* Nutzer-Sprechblase rechtsbuendig mit farbigem Randstreifen */
            int bw = tlen * 7 + 18;
            if (bw < 40) bw = 40;
            int bx = 470 - bw;
            chat_round_rect(bx, y - 2, bw, row_h_step, gem_card);
            psp_ge_fill_rect(bx + bw - 3, y - 1, 2, row_h_step - 2, gem_acc);
            pspDebugScreenSetBackColor(gem_card);
            for (int ci = 0; ci < tlen; ++ci) {
                pspDebugScreenPutChar(bx + 8 + ci * 7, y + 1, 0xFFFFFFFFu, (unsigned char)line_clean[ci]);
            }
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        } else {
            /* KI-Sprechblase linksbuendig mit KI-Badge & linkem Akzentstreifen */
            if (is_ki_head) {
                chat_round_rect(8, y - 2, 16, 11, gem_acc);
                pspDebugScreenSetBackColor(gem_acc);
                pspDebugScreenPutChar(10, y, 0xFF101010u, 'K');
                pspDebugScreenPutChar(17, y, 0xFF101010u, 'I');
            }
            int bx = 28;
            int bw = tlen * 7 + 16;
            if (bw < 44) bw = 44;
            u32 ki_bub_bg = (gem_card & 0xFEFEFEu) >> 1 | 0xFF101010u;
            chat_round_rect(bx, y - 2, bw, row_h_step, ki_bub_bg);
            psp_ge_fill_rect(bx + 1, y - 1, 2, row_h_step - 2, gem_acc);
            gboard_render_emojis_in_text(bx + 8, y + 1, line_clean, 0xFFE8EAEDu, ki_bub_bg);
            memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
            continue;
        }

        gboard_render_emojis_in_text(14, y, ui_grid[row], row_color, bg_color);
        pspDebugScreenSetBackColor(0xFF0C0A08u);
        memcpy(ui_shadow[row], ui_grid[row], UI_COLS + 1);
    }
    /* Flackerfreier Status des [=] Doppelstrich-Menues oben links (zeichnet nur bei Statuswechsel!) */
    {
        static int prev_eq_sel = -1;
        int top_sel = gboard_is_top_menu_selected();
        if (!ui_shadow_valid || top_sel != prev_eq_sel) {
            prev_eq_sel = top_sel;
            u32 eq_bg = top_sel ? 0xFFE8731Au : 0xFF221E1Au;
            psp_ge_fill_rect(7, 1, 18, 13, top_sel ? 0xFFFFFFFFu : 0xFF0C0A08u);
            psp_ge_fill_rect(8, 2, 16, 11, eq_bg);
            pspDebugScreenSetBackColor(eq_bg);
            pspDebugScreenPutChar(12, 4, top_sel ? 0xFFFFFFFFu : 0xFFCCCCCCu, '=');
        }
    }
    /* Live-Sync fuer die 5 Symbole unter dem Chat (Kopieren, Teilen, Daumen hoch/runter, :) */
    {
        static int prev_chat_ico = -2;
        int now_ico = gboard_get_chat_icon_sel();
        if (now_ico != prev_chat_ico) {
            prev_chat_ico = now_ico;
            ui_shadow_valid = 0;
        }
    }
    psp_ge_fill_rect(0, gboard_is_hidden() ? 222 : 144, 480, 10, 0xFF141313u);
    gboard_render(g_live_prompt);
    explorer_render();
    psp_tool_modal_render();
        settings_render();
    ui_shadow_valid = 1;
}

static void set_status(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(status_text, sizeof(status_text), format, args);
    va_end(args);
}

static void scroll_to_end(void) {
    ui_state.scroll = falcon_ui_max_scroll();
}

/* ------------------------------------------------------------------ */
/* Generation                                                          */
/* ------------------------------------------------------------------ */

static int turn_start_position;
static int turn_prompt_tokens;
static unsigned int turn_started_us;
static unsigned int reply_started_us;
static int reply_tokens;

static char reply_speech_buf[2048];
static size_t reply_speech_len = 0;
static size_t spoken_offset = 0;
static int tts_enabled = 1;
static unsigned long long timer_end_tick = 0;
static int timer_active = 0;

static void format_float_de(double val, char *buf, size_t max_len) {
    long whole = (long)val;
    double frac = val - (double)whole;
    if (frac < 0) frac = -frac;
    int dec = (int)(frac * 100.0 + 0.5);
    if (dec >= 100) { whole += (val >= 0 ? 1 : -1); dec -= 100; }
    if (dec == 0) snprintf(buf, max_len, "%ld", whole);
    else snprintf(buf, max_len, "%ld,%02d", whole, dec);
}

static uint32_t fnv1a_hash_norm(const char *s) {
    uint32_t h = 2166136261u;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == '?' || c == '!' || c == '.' || c == ',' || c == ' ') continue;
        h ^= (uint8_t)c;
        h *= 16777619u;
    }
    return h;
}

static int llm_cache_lookup(const char *q, char *out, size_t max_len) {
    uint32_t h = fnv1a_hash_norm(q);
    char path[96];
    snprintf(path, sizeof(path), "ms0:/CACHE_KI/%08X.txt", (unsigned)h);
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0) return 0;
    int r = sceIoRead(fd, out, (int)max_len - 1);
    sceIoClose(fd);
    if (r > 4) { out[r] = '\0'; return 1; }
    return 0;
}

static void llm_cache_store(const char *q, const char *ans) {
    if (!q || !ans || strlen(ans) < 8) return;
    sceIoMkdir("ms0:/CACHE_KI", 0777);
    uint32_t h = fnv1a_hash_norm(q);
    char path[96];
    snprintf(path, sizeof(path), "ms0:/CACHE_KI/%08X.txt", (unsigned)h);
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, ans, (int)strlen(ans)); sceIoClose(fd); }
}

static int try_instant_hardware_tool(const char *prompt, char *out_buf, size_t max_len) {
    char low[256];
    size_t n = strlen(prompt);
    if (n >= sizeof(low)) n = sizeof(low) - 1;
    for (size_t i = 0; i < n; i++) {
        char c = prompt[i];
        low[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
    }
    low[n] = '\0';

    if (strcmp(low, "hallo") == 0 || strcmp(low, "hi") == 0 || strcmp(low, "servus") == 0 || strcmp(low, "hey") == 0) {
        snprintf(out_buf, max_len, "Hallo! Ich bin dein PSP-KI-Assistent. Wie kann ich dir heute helfen?");
        return 1;
    }
    if (strstr(low, "guten morgen") || strstr(low, "guten tag") || strstr(low, "guten abend")) {
        snprintf(out_buf, max_len, "Hallo! Schoenen Tag dir. Was steht an?");
        return 1;
    }
    if (strstr(low, "wie geht")) {
        snprintf(out_buf, max_len, "Mir geht es super, mein Akku und Speicher laufen auf Hochtouren. Und dir?");
        return 1;
    }
    if (strcmp(low, "danke") == 0 || strcmp(low, "vielen dank") == 0) {
        snprintf(out_buf, max_len, "Sehr gerne! Wenn du noch etwas brauchst, sag einfach Bescheid.");
        return 1;
    }
    if (strncmp(low, "bild datei ", 11) == 0) {
        const char *fpath = prompt + 11;
        SceUID fd = sceIoOpen(fpath, PSP_O_RDONLY, 0777);
        if (fd >= 0) {
            unsigned char hdr[32] = {0};
            int r = sceIoRead(fd, hdr, sizeof(hdr));
            int sz = (int)sceIoLseek(fd, 0, PSP_SEEK_END);
            sceIoClose(fd);
            if (r >= 24 && hdr[0] == 0x89 && hdr[1] == 'P' && hdr[2] == 'N' && hdr[3] == 'G') {
                unsigned int w = ((unsigned int)hdr[16]<<24)|((unsigned int)hdr[17]<<16)|((unsigned int)hdr[18]<<8)|hdr[19];
                unsigned int h = ((unsigned int)hdr[20]<<24)|((unsigned int)hdr[21]<<16)|((unsigned int)hdr[22]<<8)|hdr[23];
                snprintf(out_buf, max_len, "Bild geladen (%.200s): PNG-Grafik, %u x %u Pixel, %d KB.", fpath, w, h, sz / 1024);
            } else if (r >= 2 && hdr[0] == 0xFF && hdr[1] == 0xD8) {
                snprintf(out_buf, max_len, "Bild geladen (%.200s): JPEG-Foto, %d KB. Bereit fuer Fragen!", fpath, sz / 1024);
            } else {
                snprintf(out_buf, max_len, "Bilddatei geladen (%.200s): %d KB.", fpath, sz / 1024);
            }
        } else {
            snprintf(out_buf, max_len, "Bild konnte nicht geoeffnet werden: %.420s", fpath);
        }
        return 1;
    }
    if (strncmp(low, "datei pfad ", 11) == 0) {
        const char *fpath = prompt + 11;
        FILE *f = fopen(fpath, "rb");
        if (f) {
            char buf[260];
            size_t n = fread(buf, 1, sizeof(buf) - 1, f);
            fclose(f);
            buf[n] = '\0';
            for (size_t i = 0; i < n; ++i) if ((unsigned char)buf[i] < 32 && buf[i] != '\n') buf[i] = ' ';
            snprintf(out_buf, max_len, "Datei %.120s: %.360s", fpath, n > 0 ? buf : "(leere Datei)");
        } else {
            snprintf(out_buf, max_len, "Datei konnte nicht gelesen werden: %.420s", fpath);
        }
        return 1;
    }

    if (strncmp(low, "bild erstellen ", 15) == 0) {
        const char *subj = low + 15;
        if (strstr(subj, "rakete") || strstr(subj, "raumschiff")) {
            snprintf(out_buf, max_len, "Bild erstellt:   /\\   |  |  /==\\ |====|  /\\/\\  (Rakete gestartet!)");
        } else if (strstr(subj, "katze") || strstr(subj, "hund")) {
            snprintf(out_buf, max_len, "Bild erstellt:  /\\_/\\  ( o.o )  > ^ <  (Suesses Haustier!)");
        } else if (strstr(subj, "herz") || strstr(subj, "liebe")) {
            snprintf(out_buf, max_len, "Bild erstellt:  .:::. .:::.  ::::::.::::::  ':::::::::'   ':::::'     ':'");
        } else {
            snprintf(out_buf, max_len, "Pixel-Kunstwerk fuer '%.420s' erstellt: [ * + * ]  <3  *r*", prompt + 15);
        }
        return 1;
    }
    if (strncmp(low, "bild analyse", 12) == 0) {
        SceUID dfd = sceIoDopen("ms0:/PICTURE");
        if (dfd < 0) dfd = sceIoDopen("ms0:/PSP/PHOTO");
        if (dfd >= 0) {
            SceIoDirent dir;
            memset(&dir, 0, sizeof(dir));
            char found_img[64] = "";
            while (sceIoDread(dfd, &dir) > 0) {
                if (dir.d_name[0] != '.') { snprintf(found_img, sizeof(found_img), "%.63s", dir.d_name); break; }
            }
            sceIoDclose(dfd);
            if (found_img[0]) snprintf(out_buf, max_len, "Bild aus Stick geladen: %s (Bereit zur Beschreibung)", found_img);
            else snprintf(out_buf, max_len, "Ordner ms0:/PICTURE ist leer. Lege ein JPG/PNG hinein.");
        } else {
            snprintf(out_buf, max_len, "Kein Bilder-Ordner gefunden (ms0:/PICTURE oder ms0:/PSP/PHOTO).");
        }
        return 1;
    }
    if (strcmp(low, "datei lesen") == 0) {
        FILE *f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/notizen.txt", "rb");
        if (!f) f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/notizen.txt", "rb");
        if (f) {
            char buf[260];
            size_t n = fread(buf, 1, sizeof(buf) - 1, f);
            fclose(f);
            buf[n] = '\0';
            if (n > 0) snprintf(out_buf, max_len, "Datei-Inhalt: %s", buf);
            else snprintf(out_buf, max_len, "Die Datei notizen.txt ist aktuell leer.");
        } else {
            snprintf(out_buf, max_len, "Keine Datei gefunden. Speichere zuerst etwas mit Canvas oder Notiz.");
        }
        return 1;
    }
    if (strncmp(low, "canvas ", 7) == 0) {
        FILE *f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/canvas_export.txt", "wb");
        if (!f) f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/canvas_export.txt", "wb");
        if (f) {
            fprintf(f, "=== PSP-KI CANVAS DOKUMENT ===\n%s\n", prompt + 7);
            fclose(f);
            snprintf(out_buf, max_len, "Canvas gespeichert als canvas_export.txt: %.420s", prompt + 7);
        } else {
            snprintf(out_buf, max_len, "Canvas konnte nicht auf den Stick geschrieben werden.");
        }
        return 1;
    }
    if (psp_hw_try_command(low, out_buf, max_len)) return 1;
    if (strcmp(low, "hilfe") == 0 || strcmp(low, "?") == 0) {
        snprintf(out_buf, max_len, "Befehle: zeit, status, wuerfel, muenze, timer [Min], notiz [Text], notizen, Rechner (12*8, 19%% von 200, 30 c in f). Tasten: Note=Vorlesen, L+Note=Stimme.");
        return 1;
    }
    if (strncmp(low, "notizen loeschen", 16) == 0 || strncmp(low, "notiz loeschen", 14) == 0) {
        FILE *f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/notizen.txt", "w");
        if (f) fclose(f);
        snprintf(out_buf, max_len, "Alle gespeicherten Notizen wurden geloescht.");
        return 1;
    }
    if (strncmp(low, "notizen", 7) == 0) {
        FILE *f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/notizen.txt", "r");
        if (!f) { snprintf(out_buf, max_len, "Du hast aktuell keine gespeicherten Notizen."); return 1; }
        char buf[380];
        size_t r = fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        buf[r] = '\0';
        if (r == 0) snprintf(out_buf, max_len, "Deine Notizliste ist leer.");
        else snprintf(out_buf, max_len, "Deine Notizen: %s", buf);
        return 1;
    }
    if (strncmp(low, "notiz ", 6) == 0 && strlen(prompt) > 6) {
        FILE *f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/notizen.txt", "a");
        if (f) {
            fprintf(f, "%s. ", prompt + 6);
            fclose(f);
            snprintf(out_buf, max_len, "Notiz gespeichert: %.450s", prompt + 6);
        } else snprintf(out_buf, max_len, "Fehler beim Speichern auf dem Memory Stick.");
        return 1;
    }
    if (strncmp(low, "timer", 5) == 0) {
        int mins = atoi(low + 5);
        if (mins <= 0) mins = 1;
        unsigned long long now_tick = 0;
        sceRtcGetCurrentTick(&now_tick);
        unsigned int res = sceRtcGetTickResolution();
        timer_end_tick = now_tick + (unsigned long long)mins * 60ULL * (unsigned long long)res;
        timer_active = 1;
        snprintf(out_buf, max_len, "Timer auf %d Minuten gestartet!", mins);
        return 1;
    }
    const char *calc_p = low;
    if (strncmp(calc_p, "rechner", 7) == 0) calc_p += 7;
    while (*calc_p == ' ') calc_p++;

    if ((*calc_p >= '0' && *calc_p <= '9') || *calc_p == '-') {
        char *end1 = NULL;
        double a = strtod(calc_p, &end1);
        if (end1 && end1 != calc_p) {
            while (*end1 == ' ') end1++;
            char res_str[64];
            if (strncmp(end1, "c in f", 6) == 0 || strncmp(end1, "grad in f", 9) == 0) {
                format_float_de(a * 1.8 + 32.0, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g Grad Celsius sind exakt %s Grad Fahrenheit.", a, res_str);
                return 1;
            }
            if (strncmp(end1, "f in c", 6) == 0) {
                format_float_de((a - 32.0) / 1.8, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g Grad Fahrenheit sind ungefaehr %s Grad Celsius.", a, res_str);
                return 1;
            }
            if (strncmp(end1, "kmh in mph", 10) == 0 || strncmp(end1, "km/h in mph", 11) == 0) {
                format_float_de(a * 0.621371, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g km/h entsprechen %s Meilen pro Stunde.", a, res_str);
                return 1;
            }
            if (strncmp(end1, "mph in kmh", 10) == 0 || strncmp(end1, "mph in km/h", 11) == 0) {
                format_float_de(a * 1.60934, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g mph entsprechen %s Kilometern pro Stunde.", a, res_str);
                return 1;
            }
            if (strncmp(end1, "zoll in cm", 10) == 0) {
                format_float_de(a * 2.54, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g Zoll entsprechen %s Zentimetern.", a, res_str);
                return 1;
            }
            if (strncmp(end1, "cm in zoll", 10) == 0) {
                format_float_de(a / 2.54, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g Zentimeter entsprechen %s Zoll.", a, res_str);
                return 1;
            }
            if (strncmp(end1, "mb in gb", 8) == 0) {
                format_float_de(a / 1024.0, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g Megabyte entsprechen %s Gigabyte.", a, res_str);
                return 1;
            }
            if (strncmp(end1, "gb in mb", 8) == 0) {
                format_float_de(a * 1024.0, res_str, sizeof(res_str));
                snprintf(out_buf, max_len, "%g Gigabyte entsprechen %s Megabyte.", a, res_str);
                return 1;
            }
            if (*end1 == '%') {
                end1++;
                while (*end1 == ' ') end1++;
                if (strncmp(end1, "von", 3) == 0) end1 += 3;
                while (*end1 == ' ') end1++;
                char *end2 = NULL;
                double b = strtod(end1, &end2);
                if (end2 && end2 != end1) {
                    format_float_de((a / 100.0) * b, res_str, sizeof(res_str));
                    snprintf(out_buf, max_len, "Das Ergebnis ist %s.", res_str);
                    return 1;
                }
            }
            char op = *end1;
            if (op == '+' || op == '-' || op == '*' || op == 'x' || op == '/') {
                end1++;
                while (*end1 == ' ') end1++;
                char *end2 = NULL;
                double b = strtod(end1, &end2);
                if (end2 && end2 != end1) {
                    double res = 0.0;
                    if (op == '+') res = a + b;
                    else if (op == '-') res = a - b;
                    else if (op == '*' || op == 'x') res = a * b;
                    else if (op == '/') {
                        if (b == 0.0) { snprintf(out_buf, max_len, "Teilen durch null ist nicht moeglich."); return 1; }
                        res = a / b;
                    }
                    format_float_de(res, res_str, sizeof(res_str));
                    snprintf(out_buf, max_len, "Das Ergebnis ist %s.", res_str);
                    return 1;
                }
            }
        }
    }
    /* Zuverlaessiger Rechner fuer "Rechne 256 * 4" oder "256 * 4" */
    {
        const char *expr = low;
        if (strncmp(expr, "rechne ", 7) == 0) expr += 7;
        else if (strncmp(expr, "berechne ", 9) == 0) expr += 9;
        while (*expr == ' ') expr++;
        char *end1 = NULL;
        double a = strtod(expr, &end1);
        if (end1 && end1 > expr) {
            while (*end1 == ' ') end1++;
            char op = *end1;
            if (op == '+' || op == '-' || op == '*' || op == 'x' || op == '/' || op == ':') {
                const char *p2 = end1 + 1;
                while (*p2 == ' ') p2++;
                char *end2 = NULL;
                double b = strtod(p2, &end2);
                if (end2 && end2 > p2) {
                    double res = 0.0;
                    if (op == '+') res = a + b;
                    else if (op == '-') res = a - b;
                    else if (op == '*' || op == 'x') res = a * b;
                    else if (op == '/' || op == ':') {
                        if (b == 0.0) { snprintf(out_buf, max_len, "Teilen durch null ist nicht moeglich."); return 1; }
                        res = a / b;
                    }
                    char res_str[64];
                    format_float_de(res, res_str, sizeof(res_str));
                    snprintf(out_buf, max_len, "Das Ergebnis ist %s.", res_str);
                    return 1;
                }
            }
        }
    }

    if (strcmp(low, "hallo") == 0 || strcmp(low, "hi") == 0 || strstr(low, "guten tag") || strstr(low, "guten morgen") || strstr(low, "guten abend")) {
        ScePspDateTime t; sceRtcGetCurrentClockLocalTime(&t);
        const char *gr = (t.hour >= 5 && t.hour < 11) ? "Guten Morgen!" : ((t.hour >= 18 || t.hour < 5) ? "Guten Abend!" : "Guten Tag!");
        snprintf(out_buf, max_len, "%s Ich bin bereit. Worueber moechtest du heute sprechen?", gr);
        return 1;
    }
    if (strstr(low, "zeit") || strstr(low, "uhr") || strstr(low, "datum")) {
        ScePspDateTime t;
        sceRtcGetCurrentClockLocalTime(&t);
        snprintf(out_buf, max_len, "Es ist %d Uhr %02d am %d.%d.%d.", t.hour, t.minute, t.day, t.month, t.year);
        return 1;
    }
    if (strstr(low, "status") || strstr(low, "akku")) {
        int pct = scePowerGetBatteryLifePercent();
        int charging = scePowerIsBatteryCharging();
        unsigned int free_kb = sceKernelTotalFreeMemSize() / 1024;
        if (pct < 0) pct = 100;
        snprintf(out_buf, max_len, "Akku bei %d Prozent (%s). Freier RAM: %u KB.", pct, charging ? "laedt" : "Batterie", free_kb);
        return 1;
    }
    if (strstr(low, "wuerfel")) {
        snprintf(out_buf, max_len, "Der Wuerfel zeigt eine %d!", (rand() % 6) + 1);
        return 1;
    }
    if (strstr(low, "muenze") || strstr(low, "kopf")) {
        snprintf(out_buf, max_len, "Die Muenze zeigt: %s!", (rand() % 2) ? "Kopf" : "Zahl");
        return 1;
    }

    if (psp_knowledge_lookup(prompt, out_buf, max_len)) {
        return 1;
    }
    if (llm_cache_lookup(prompt, out_buf, max_len)) {
        return 1;
    }
    /* Nicht in wissen.bin -> direkt an das lokale Falcon-H1 Sprachmodell uebergeben! */
    return 0;
}


/* Runs for every layer of every token. The power tick and Circle poll
 * stay per-layer (cheap syscalls, and PROJECT.md requires the tick), but
 * the screen compose/blit and the synced trace write are throttled: the
 * UI redraws four times per token and the heartbeat reaches the card
 * every eighth token, which keeps the per-token card-sync cost off the
 * generation loop now that on-device stability is confirmed. */
#define HEARTBEAT_TOKENS 8

static void inference_progress(int position, int layer,
                               int total_layers, void *user) {
    int relative = position - turn_start_position;
    SceCtrlData pad;
    (void)user;
    scePowerTick(PSP_POWER_TICK_ALL);
    sceCtrlPeekBufferPositive(&pad, 1);
    if (pad.Buttons & PSP_CTRL_CIRCLE) stop_requested = 1;
    if (layer % 6 != 0) return;
    if (relative < turn_prompt_tokens) {
        int total_steps = turn_prompt_tokens * total_layers;
        int done_steps = relative * total_layers +
                         (layer < total_layers ? layer : total_layers);
        set_status("Prompt processing... %d%%",
                   total_steps ? 100 * done_steps / total_steps : 0);
    } else if (reply_tokens > 1) {
        /* The clock starts at the FIRST emitted token, so the rate is
         * intervals (tokens - 1) over elapsed; counting the first token
         * inflated the early readings up to 2x. */
        unsigned int elapsed = sceKernelGetSystemTimeLow() - reply_started_us;
        unsigned int tps_tenths = elapsed ?
            (unsigned)(reply_tokens - 1) * 10000000u / elapsed : 0;
        set_status("Generating reply... %d words, %u.%u t/s",
                   reply_tokens, tps_tenths / 10u, tps_tenths % 10u);
    } else {
        set_status("Generating reply...");
    }
    ui_refresh();
    if (layer == 0 && relative % HEARTBEAT_TOKENS == 0) {
        trace_line("[heartbeat] pos %d (%s), bat %d%%", position + 1,
                   relative < turn_prompt_tokens ? "prompt" : "reply",
                   scePowerGetBatteryLifePercent());
        /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
    }
}

static unsigned int clock_us_hook(void) {
    return sceKernelGetSystemTimeLow();
}

static int output_token(int token, const uint8_t *piece,
                        size_t piece_len, void *user) {
    SceCtrlData pad;
    (void)token; (void)user;
    if (reply_tokens == 0) reply_started_us = sceKernelGetSystemTimeLow();
    ++reply_tokens;
    if (piece && piece_len) {
        falcon_ui_append((const char *)piece, piece_len);
        if (reply_speech_len + piece_len < sizeof(reply_speech_buf) - 1) {
            memcpy(reply_speech_buf + reply_speech_len, piece, piece_len);
            reply_speech_len += piece_len;
            reply_speech_buf[reply_speech_len] = '\0';
            /* Sprachausgabe erfolgt erst nach kompletter Generierung */
        }
    }
    if ((reply_tokens % 3) == 1) {
        scroll_to_end();
        ui_refresh();
    }
    sceCtrlPeekBufferPositive(&pad, 1);
    if (pad.Buttons & PSP_CTRL_CIRCLE) stop_requested = 1;
    if (reply_tokens >= 6 && reply_speech_len > 0) {
        char last_c = reply_speech_buf[reply_speech_len - 1];
        if (last_c == '.' || last_c == '!' || last_c == '?' || last_c == '\n') stop_requested = 1;
    }
    /* Direct-Repeat-Guard */
    if (reply_tokens >= 8 && reply_speech_len > 18) {
        const char *tail = reply_speech_buf + reply_speech_len - 18;
        if (strstr(tail, "Funktions Funktions") || strstr(tail, " zu zu ") || strstr(tail, " und und ")) stop_requested = 1;
    }
    return !stop_requested && !exiting;
}

/* ------------------------------------------------------------------ */
/* Configuration and model discovery                                   */
/* ------------------------------------------------------------------ */

static int read_config_int(const char *model_path, const char *filename,
                           int fallback) {
    char path[512];
    char *slash;
    FILE *file;
    int value = fallback;
    if (strlen(model_path) + strlen(filename) + 4 >= sizeof(path)) return value;
    strcpy(path, model_path);
    slash = strrchr(path, '/');
    if (!slash) slash = strrchr(path, '\\');
    if (slash) strcpy(slash + 1, filename);
    else strcpy(path, filename);
    file = fopen(path, "r");
    if (file) {
        int configured;
        if (fscanf(file, "%d", &configured) == 1) value = configured;
        fclose(file);
    }
    return value;
}

/* ------------------------------------------------------------------ */
/* llmpsp.cfg                                                          */
/* ------------------------------------------------------------------ */

/* All user-tunable settings live in llmpsp_config.cfg beside the EBOOT
 * as simple "key = value" lines ('#' starts a comment). The legacy
 * cache_mb.txt file is still honored when present but
 * the config file overrides them. Every value is clamped to a safe
 * range. */
typedef struct {
    int cache_mb;        /* heap weight-cache target, 0..46 MiB */
    int volatile_mem;    /* 1 = borrow the firmware's 4 MiB volatile RAM */
    int prefetch;        /* 1 = async weight reads; measured useless on the
                          * PSP-2000 memory stick (CPU-bound driver), so
                          * the default is 0 */
    int stripe;          /* 1 = spread cache holes across layers; only
                          * sensible together with prefetch on hardware
                          * whose card reads truly overlap compute */
    int context;         /* 128..1024, default 384; smaller frees KV RAM
                          * for the cache. Startup backs off further if
                          * the runtime state does not fit. */
    int fit;             /* 1 = give up to 25% of the context if that lets
                          * every weight block be cached (section 2.10) */
    int state_f16;       /* 1 = Mamba recurrent state as float16 */
    int top_k;           /* 1..64 */
    int max_reply_tokens;/* 8..1024 per reply; the context still bounds it */
    int keyboard;        /* UI_LAYOUT_ABC or UI_LAYOUT_QWERTY */
    float temperature;   /* 0 = deterministic greedy */
    float top_p;
    float repetition_penalty;
} AppConfig;

static float clamp_float(float value, float low, float high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}
static int clamp_int(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static void load_config(const char *model_path, AppConfig *cfg) {
    char path[512];
    char *slash;
    FILE *file;
    cfg->cache_mb = read_config_int(model_path, "cache_mb.txt", 44);
    cfg->volatile_mem = 1;
    cfg->prefetch = 0;
    cfg->stripe = 0;
    cfg->context = 384;
    cfg->fit = 1;
    cfg->state_f16 = 1;
    cfg->top_k = 32;
    cfg->max_reply_tokens = 384;
    cfg->keyboard = UI_LAYOUT_ABC;
    cfg->temperature = 0.3f;
    cfg->top_p = 0.9f;
    cfg->repetition_penalty = 1.08f;
    if (strlen(model_path) + 24 < sizeof(path)) {
        strcpy(path, model_path);
        slash = strrchr(path, '/');
        if (!slash) slash = strrchr(path, '\\');
        if (slash) strcpy(slash + 1, "llmpsp_config.cfg");
        else strcpy(path, "llmpsp_config.cfg");
        file = fopen(path, "r");
        if (file) {
            char line[128], key[32], value[32];
            while (fgets(line, sizeof(line), file)) {
                if (sscanf(line, " %31[A-Za-z_] = %31s", key, value) != 2)
                    continue;
                if (key[0] == '#') continue;
                if (!strcmp(key, "cache_mb")) cfg->cache_mb = atoi(value);
                else if (!strcmp(key, "volatile_mem"))
                    cfg->volatile_mem = atoi(value) != 0;
                else if (!strcmp(key, "prefetch"))
                    cfg->prefetch = atoi(value) != 0;
                else if (!strcmp(key, "stripe"))
                    cfg->stripe = atoi(value) != 0;
                else if (!strcmp(key, "context")) cfg->context = atoi(value);
                else if (!strcmp(key, "fit")) cfg->fit = atoi(value) != 0;
                else if (!strcmp(key, "state_f16"))
                    cfg->state_f16 = atoi(value) != 0;
                else if (!strcmp(key, "top_k")) cfg->top_k = atoi(value);
                else if (!strcmp(key, "max_reply_tokens"))
                    cfg->max_reply_tokens = atoi(value);
                else if (!strcmp(key, "keyboard"))
                    cfg->keyboard = (value[0] == 'q' || value[0] == 'Q' ||
                                     value[0] == '1') ?
                                    UI_LAYOUT_QWERTY : UI_LAYOUT_ABC;
                else if (!strcmp(key, "temperature"))
                    cfg->temperature = (float)atof(value);
                else if (!strcmp(key, "top_p"))
                    cfg->top_p = (float)atof(value);
                else if (!strcmp(key, "repetition_penalty"))
                    cfg->repetition_penalty = (float)atof(value);
            }
            fclose(file);
        }
    }
    cfg->cache_mb = clamp_int(cfg->cache_mb, 0, 46);
    cfg->context = clamp_int(cfg->context, FALCON_MIN_CONTEXT,
                             FALCON_MAX_CONTEXT);
    cfg->top_k = clamp_int(cfg->top_k, 1, 64);
    cfg->max_reply_tokens = clamp_int(cfg->max_reply_tokens, 8,
                                      FALCON_MAX_CONTEXT);
    cfg->temperature = clamp_float(cfg->temperature, 0.0f, 2.0f);
    cfg->top_p = clamp_float(cfg->top_p, 0.05f, 1.0f);
    cfg->repetition_penalty =
        clamp_float(cfg->repetition_penalty, 1.0f, 2.0f);
}

static int append_tokens(const FalconModel *model, const char *text,
                         int *tokens, int count) {
    int made;
    if (count < 0) return -1;
    made = falcon_tokenize(&model->tokenizer, text, tokens + count,
                           TOKEN_CAPACITY - count);
    return made < 0 ? -1 : count + made;
}

static int locate_model(char *path, size_t size, int argc, char **argv) {
    FILE *probe = fopen("model.fhq4", "rb");
    if (probe) {
        fclose(probe);
        strncpy(path, "model.fhq4", size - 1);
        path[size - 1] = '\0';
        return 1;
    }
    if (argc > 0 && argv[0] && strlen(argv[0]) + 16 < size) {
        char *slash;
        strncpy(path, argv[0], size - 1);
        path[size - 1] = '\0';
        slash = strrchr(path, '/');
        if (!slash) slash = strrchr(path, '\\');
        if (slash) {
            strcpy(slash + 1, "model.fhq4");
            probe = fopen(path, "rb");
            if (probe) {
                fclose(probe);
                return 1;
            }
        }
    }
    return 0;
}

/* Shows an unrecoverable startup problem and waits for the HOME menu. */
static void fatal_screen(const char *title, const char *detail) {
    SceCtrlData pad;
    pspDebugScreenSetBackColor(0xFF1E140Eu);
    pspDebugScreenClear();
    pspDebugScreenSetXY(0, 0);
    pspDebugScreenPrintf("Falcon-H1 Tiny 90M\n\n%s\n\n%s\n\n", title, detail);
    pspDebugScreenPrintf("Press the PS/HOME button to quit.\n");
    while (!exiting) {
        sceCtrlReadBufferPositive(&pad, 1);
        sceDisplayWaitVblankStart();
    }
}

/* ------------------------------------------------------------------ */


static char current_model_label[48] = "PSP-KI 90M v";



static int analyze_file_for_llm(const char *fpath, int is_image, char *llm_prompt_out, size_t max_len, char *status_banner, size_t b_len) {
    SceUID fd = sceIoOpen(fpath, PSP_O_RDONLY, 0777);
    if (fd < 0) return 0;
    int sz = (int)sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);

    if (is_image) {
        unsigned char buf[1024];
        int r = sceIoRead(fd, buf, sizeof(buf));
        sceIoClose(fd);

        unsigned int w = 0, h = 0;
        const char *fmt = "Bilddatei";
        const char *tone = "ausgewogene Helligkeit";

        if (r >= 24 && buf[0] == 0x89 && buf[1] == 'P' && buf[2] == 'N' && buf[3] == 'G') {
            fmt = "PNG-Grafik";
            w = ((unsigned int)buf[16]<<24)|((unsigned int)buf[17]<<16)|((unsigned int)buf[18]<<8)|buf[19];
            h = ((unsigned int)buf[20]<<24)|((unsigned int)buf[21]<<16)|((unsigned int)buf[22]<<8)|buf[23];
        } else if (r >= 26 && buf[0] == 'B' && buf[1] == 'M') {
            fmt = "BMP-Bitmap";
            w = (unsigned int)buf[18] | ((unsigned int)buf[19]<<8) | ((unsigned int)buf[20]<<16) | ((unsigned int)buf[21]<<24);
            h = (unsigned int)buf[22] | ((unsigned int)buf[23]<<8) | ((unsigned int)buf[24]<<16) | ((unsigned int)buf[25]<<24);
            if (r > 120) {
                long b_sum = 0, g_sum = 0, r_sum = 0;
                for (int p = 54; p + 2 < r; p += 3) { b_sum += buf[p]; g_sum += buf[p+1]; r_sum += buf[p+2]; }
                if (b_sum > r_sum && b_sum > g_sum) tone = "kuehle Blau-/Himmeltoene";
                else if (g_sum > r_sum && g_sum > b_sum) tone = "natuerliche Gruentoene";
                else if (r_sum > b_sum) tone = "warme Rot-/Gelbtoene";
            }
        } else if (r >= 4 && buf[0] == 0xFF && buf[1] == 0xD8) {
            fmt = "JPEG-Foto";
            for (int i = 2; i + 8 < r; ++i) {
                if (buf[i] == 0xFF && (buf[i+1] == 0xC0 || buf[i+1] == 0xC2)) {
                    h = ((unsigned int)buf[i+5]<<8) | buf[i+6];
                    w = ((unsigned int)buf[i+7]<<8) | buf[i+8];
                    break;
                }
            }
        }

        const char *fname = strrchr(fpath, '/');
        fname = fname ? (fname + 1) : fpath;
        if (w > 0 && h > 0) {
            snprintf(status_banner, b_len, "[Bild geladen: %.50s | %.16s %ux%u px, %d KB]", fname, fmt, w, h, sz / 1024);
            snprintf(llm_prompt_out, max_len,
                     "Analysiere dieses Bild fuer den Nutzer auf Deutsch: Dateiname '%s', Format %s, Aufloesung %u mal %u Pixel, Dateigroesse %d KB, Farbstimmung: %s.",
                     fname, fmt, w, h, sz / 1024, tone);
        } else {
            snprintf(status_banner, b_len, "[Bild geladen: %.50s | %.16s, %d KB]", fname, fmt, sz / 1024);
            snprintf(llm_prompt_out, max_len,
                     "Analysiere dieses Bild fuer den Nutzer auf Deutsch: Dateiname '%s', Format %s, Dateigroesse %d KB.",
                     fname, fmt, sz / 1024);
        }
        return 1;
    } else {
        char txt[360];
        int r = sceIoRead(fd, txt, sizeof(txt) - 1);
        sceIoClose(fd);
        if (r < 0) r = 0;
        txt[r] = '\0';
        for (int i = 0; i < r; ++i) {
            if ((unsigned char)txt[i] < 32) txt[i] = ' ';
        }
        const char *fname = strrchr(fpath, '/');
        fname = fname ? (fname + 1) : fpath;
        snprintf(status_banner, b_len, "[Datei geladen: %.64s | %d Bytes]", fname, sz);
        snprintf(llm_prompt_out, max_len,
                 "Fasse den Inhalt der Datei '%s' kurz und verstaendlich auf Deutsch zusammen: %s",
                 fname, r > 0 ? txt : "(leere Datei)");
        return 1;
    }
}

static void __attribute__((unused)) append_chat_history(const char *role, const char *text) {
    if (!cfg_chat_log || !text || !text[0]) return;
    FILE *f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/chat_history.txt", "ab");
    if (!f) f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/chat_history.txt", "ab");
    if (f) {
        ScePspDateTime dt;
        sceRtcGetCurrentClockLocalTime(&dt);
        fprintf(f, "[%02d.%02d.%04d %02d:%02d] %s: %s\n",
                dt.day, dt.month, dt.year, dt.hour, dt.minute, role, text);
        fclose(f);
    }
}

static void scan_available_models(const char *active_model_path) {
    char names[6][48];
    int count = 0, active_idx = 0;
    const char *dirs[3] = { ".", "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE", "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE" };

    for (int d = 0; d < 3 && count == 0; ++d) {
        SceUID dfd = sceIoDopen(dirs[d]);
        if (dfd >= 0) {
            SceIoDirent ent;
            memset(&ent, 0, sizeof(ent));
            while (sceIoDread(dfd, &ent) > 0 && count < 6) {
                size_t len = strlen(ent.d_name);
                if (len > 5 && strcmp(ent.d_name + len - 5, ".fhq4") == 0) {
                    snprintf(names[count], 48, "%s", ent.d_name);
                    if (active_model_path && strstr(active_model_path, ent.d_name)) {
                        active_idx = count;
                    }
                    count++;
                }
            }
            sceIoDclose(dfd);
        }
    }
    if (count > 0) {
        gboard_set_models(names, count, active_idx);
        snprintf(current_model_label, sizeof(current_model_label), "%s v", names[active_idx]);
    }
}

static void switch_model_and_reload(const char *new_model_file) {
    const char *cfg_paths[2] = {
        "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/llmpsp_config.cfg",
        "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/llmpsp_config.cfg"
    };
    for (int i = 0; i < 2; ++i) {
        FILE *f = fopen(cfg_paths[i], "rb");
        if (f) {
            char buf[1024];
            size_t n = fread(buf, 1, sizeof(buf) - 1, f);
            fclose(f);
            buf[n] = '\0';

            FILE *out = fopen(cfg_paths[i], "wb");
            if (out) {
                char *line = strtok(buf, "\r\n");
                int wrote_model = 0;
                while (line) {
                    if (strncmp(line, "model", 5) == 0 && (line[5] == ' ' || line[5] == '=')) {
                        fprintf(out, "model = %s\n", new_model_file);
                        wrote_model = 1;
                    } else {
                        fprintf(out, "%s\n", line);
                    }
                    line = strtok(NULL, "\r\n");
                }
                if (!wrote_model) fprintf(out, "model = %s\n", new_model_file);
                fclose(out);
            }
            break;
        }
    }
    /* Nahtloser Neustart der EBOOT mit dem neu gewaehlten Modell */
    const char *eboots[2] = {
        "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/EBOOT.PBP",
        "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/EBOOT.PBP"
    };
    for (int i = 0; i < 2; ++i) {
        SceUID fd = sceIoOpen(eboots[i], PSP_O_RDONLY, 0777);
        if (fd >= 0) {
            sceIoClose(fd);
            struct SceKernelLoadExecParam param;
            memset(&param, 0, sizeof(param));
            param.size = sizeof(param);
            param.args = (SceSize)(strlen(eboots[i]) + 1);
            param.argp = (void *)eboots[i];
            param.key = "game";
            psp_hw_shutdown();
    psp_tts_shutdown();
            sceKernelLoadExec(eboots[i], &param);
        }
    }
}

int main(int argc, char **argv) {
    FalconModel model;
    FalconRuntime runtime;
    FalconSampler sampler;
    AppConfig config;
    char error[192], model_path[512];
    char prompt[PROMPT_BYTES] = "";
    int tokens[TOKEN_CAPACITY];
    int conv_position = 0, conv_pending = -1, requested_context;
    int lock_rc, guard_rc, scroll_hold = 0, draft_changed = 0;
    unsigned int previous = 0;
    SceCtrlData pad;

    setup_fpu();
    setup_callbacks();
    guard_rc = setup_power_guard();
    pspDebugScreenInit();
    psp_tts_init();
    pspDebugScreenSetBackColor(0xFF1E140Eu);
    
    psp_ge_init();
    settings_load();
    gboard_init();
    if (cfg_cpu_powersave) scePowerSetClockFrequency(133, 133, 66); /* Stromsparmodus im Leerlauf */
    g_live_prompt = prompt;
    scan_available_models(model_path);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    /* Block automatic and switch-initiated suspend for the whole session:
     * suspending with CFW extra RAM in use is not survivable. */
    lock_rc = scePowerLock(0);

    pspDebugScreenPrintf("Falcon-H1 Tiny 90M  v1.4\nStarting...\n");
    trace_open(argc, argv);
    if (!locate_model(model_path, sizeof(model_path), argc, argv)) {
        trace_line("[fail] model.fhq4 not found");
        /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
        fatal_screen("model.fhq4 was not found next to EBOOT.PBP.",
                     "Copy the whole LLMPSP folder to ms0:/PSP/GAME/.");
        psp_hw_shutdown();
    psp_tts_shutdown();
    sceKernelExitGame();
        return 1;
    }
    trace_line("=== boot LLMPSP v1.4 ===");
    trace_line("[stage] power lock rc 0x%08x, guard thread 0x%08x",
               lock_rc, guard_rc);
    load_config(model_path, &config);
    trace_line("[cfg] cache %d MiB, volatile %d, prefetch %d, "
               "stripe %d, ctx %d, fit %d, state_f16 %d, temp %d.%02d, "
               "max reply %d",
               config.cache_mb, config.volatile_mem,
               config.prefetch, config.stripe, config.context, config.fit,
               config.state_f16, (int)config.temperature,
               (int)(config.temperature * 100.0f) % 100,
               config.max_reply_tokens);
    {
        int before = scePowerGetCpuClockFrequency();
        const char *action = ensure_min_clock();
        trace_line("[stage] clock %d -> %d/%d MHz (%s), measured about "
                   "%u MHz, free partition %u KiB", before,
                   scePowerGetCpuClockFrequency(),
                   scePowerGetBusClockFrequency(), action, measure_mhz(),
                   (unsigned)(sceKernelTotalFreeMemSize() / 1024));
    }
    trace_power_state("boot");
    /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */

    if (!falcon_model_open(&model, model_path, error, sizeof(error))) {
        trace_line("[fail] model open: %s", error);
        /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
        fatal_screen("The model file could not be opened.", error);
        sceKernelExitGame();
        return 1;
    }
    trace_line("[stage] model open ok, raw stream %d",
               model.stream_fd >= 0);
    /* A smaller context shrinks the KV cache before runtime_init, which
     * frees heap that the weight cache then claims automatically. */
    config.context = 96;
    model.config.context = 96;
    falcon_ui_set_layout(config.keyboard);
    model.state_mode = config.state_f16 ? FALCON_STATE_F16 : FALCON_STATE_F32;
    pspDebugScreenPrintf("Model tables: %.2f MiB\n",
                         (double)falcon_model_resident_bytes(&model) / 1048576.0);
    pspDebugScreenPrintf("Allocating recurrent state and %d-token cache...\n",
                         model.config.context);
    {
        /* If the runtime state does not fit (a console with less free
         * RAM), back off in 16-token steps and run with the largest
         * context that fits instead of refusing to start. Everything
         * downstream reads model.config.context, the granted value. */
        int granted;
        requested_context = model.config.context;
        granted = falcon_runtime_init_fit(&runtime, &model,
                                          FALCON_MIN_CONTEXT, 16,
                                          error, sizeof(error));
        trace_line("[stage] context requested %d, granted %d",
                   requested_context, granted);
        if (!granted) {
            trace_line("[fail] runtime init: %s", error);
            /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
            falcon_model_close(&model);
            fatal_screen("There is not enough memory to start the model.",
                         error);
            sceKernelExitGame();
            return 1;
        }
    }
    trace_line("[stage] runtime init ok, %u KiB",
               (unsigned)(falcon_runtime_resident_bytes(&runtime) / 1024));
    falcon_runtime_set_progress(&runtime, inference_progress, NULL);
    runtime.clock_us = clock_us_hook;

    {
        int cache_mib = config.cache_mb;
        size_t cached;
        int holes = 0, i;
        void *volatile_mem = NULL;
        int volatile_size = 0, volatile_rc;
        int prefetch_ready = 0;
        /* The 4 MiB volatile partition (idle UMD cache) is a retail user-
         * mode API on every firmware and CFW; when the lock fails the app
         * simply runs with the heap cache alone. scePowerLock is already
         * held for the whole session, so suspend cannot wipe it mid-run.
         * cache_mb 0 keeps its documented meaning of "no cache at all",
         * the minimum-memory troubleshooting mode. */
        volatile_rc = config.volatile_mem && cache_mib > 0 ?
            sceKernelVolatileMemTryLock(0, &volatile_mem, &volatile_size) :
            -1;
        if (volatile_rc < 0 || !volatile_mem || volatile_size <= 0) {
            volatile_mem = NULL;
            volatile_size = 0;
        }
        volatile_locked = volatile_mem != NULL;
        trace_line("[stage] volatile mem rc 0x%08x, %d KiB",
                   volatile_rc, volatile_size / 1024);
        /* The prefetch double buffer must be allocated before the cache
         * greedily takes the rest of the heap. */
        if (config.prefetch)
            prefetch_ready = falcon_prefetch_open(model_path);
        pspDebugScreenPrintf("Loading weights into RAM (%d+%d MiB)...\n",
                             cache_mib, volatile_size / 1048576);
        trace_line("[stage] caching weights, target %d MiB", cache_mib);
        /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
        /* The default prefix layout keeps the streamed tail one
         * sequential scan, which is what the memory stick reads
         * fastest. Striping only pays off with a prefetcher whose reads
         * genuinely overlap compute, which the stock memory-stick
         * driver does not provide (section 2.6 of PROJECT.md). */
        cached = falcon_model_cache_weights_extra(&model,
                                           (size_t)cache_mib * 1024u * 1024u,
                                           (uint8_t *)volatile_mem,
                                           (size_t)volatile_size,
                                           (prefetch_ready && config.stripe) ?
                                               1 : 0,
                                           error, sizeof(error));
        trace_line("[stage] cache filled, %u KiB, %d blocks uncached",
                   (unsigned)(cached / 1024),
                   falcon_model_uncached_blocks(&model));
        if (cache_mib > 0) {
            /* Fit policy (section 2.10): if blocks stayed on the card and
             * giving up at most 25% of the requested context frees enough
             * RAM, run with the largest such context and cache all. */
            char reason[128];
            int floor_context = requested_context - requested_context / 4;
            int before = model.config.context, granted;
            if (floor_context < FALCON_MIN_CONTEXT)
                floor_context = FALCON_MIN_CONTEXT;
            if (config.fit) {
                granted = falcon_fit_context(&model, &runtime,
                                             before - floor_context,
                                             FALCON_MIN_CONTEXT,
                                             reason, sizeof(reason));
            } else {
                granted = before;
                snprintf(reason, sizeof(reason), "fit = 0 in config");
            }
            trace_line("[stage] fit: context requested %d, granted %d (%s)",
                       requested_context, granted, reason);
            if (!granted) {
                trace_line("[fail] runtime restore after fit");
                /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
                falcon_model_close(&model);
                fatal_screen("There is not enough memory to start the model.",
                             reason);
                sceKernelExitGame();
                return 1;
            }
            cached = model.weight_cache_bytes;
        }
        /* The 128 KiB raw read window exists only if something streams. */
        trace_line("[stage] raw read window %s",
                   falcon_model_stream_prepare(&model) ?
                       (model.stream_ready ? "allocated" : "not needed") :
                       "unavailable, stdio streaming");
        cached = model.weight_cache_bytes;
        for (i = 0; i < model.weight_cache_blocks; ++i)
            if (!model.weight_cache[i]) ++holes;
        if (prefetch_ready) {
            falcon_prefetch_configure(&model);
            trace_line("[stage] prefetch on, streaming %u KiB in %d holes",
                       (unsigned)((model.file_size - model.weights_offset -
                                   cached) / 1024u), holes);
        } else {
            falcon_prefetch_close();
            trace_line("[stage] prefetch off");
        }
        trace_line("[stage] cache ready, %u KiB in %d blocks, %d uncached",
                   (unsigned)(cached / 1024),
                   model.weight_cache_blocks - holes, holes);
        /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
        set_status("Bereit. %u MiB RAM-Cache, %u MiB Streaming.",
                   (unsigned)(cached / 1048576),
                   (unsigned)((model.file_size - model.weights_offset -
                               cached) / 1048576));
    }

    falcon_ui_reset();
    falcon_ui_set_draft(prompt);
    ui_state.cursor = 0;
    ui_state.upper = 0;
    ui_state.context_total = model.config.context;
    ui_state.context_used = 0;
    ui_state.scroll = 0;
    ui_state.busy = 0;
    pspDebugScreenClear();
    ui_shadow_valid = 0;
    ui_refresh();

    while (!exiting) {
        unsigned int pressed;
        size_t prompt_length;
        int __attribute__((unused)) row, __attribute__((unused)) column;
        sceCtrlReadBufferPositive(&pad, 1);
        pressed = pad.Buttons & ~previous;
        previous = pad.Buttons;

        static int analog_cd = 0;
        if (analog_cd > 0) analog_cd--;
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && analog_cd == 0) {
            int adx = 0, ady = 0;
            if (pad.Lx < 64) adx = -1;
            else if (pad.Lx > 192) adx = 1;
            if (pad.Ly < 64) ady = -1;
            else if (pad.Ly > 192) ady = 1;
            if (adx != 0 || ady != 0) {
                gboard_move(adx, ady);
                analog_cd = 6;
            }
        }

        if (train_rec_slot >= 0) {
            int lvl = psp_mic_poll_level();
            train_rec_frames++;
            gboard_set_ptt_recording(1, lvl, 1);
            if ((!(pad.Buttons & PSP_CTRL_CROSS) && train_rec_frames > 15) || train_rec_frames >= 130) {
                psp_mic_train_slot(train_rec_slot);
                gboard_set_ptt_recording(0, 0, 1);
                char ok_msg[96];
                snprintf(ok_msg, sizeof(ok_msg), "Stimmprofil gespeichert fuer: '%s'", psp_mic_get_train_phrase(train_rec_slot));
                set_status(ok_msg);
                train_rec_slot = -1;
                ui_shadow_valid = 0;
            }
        }

        if (train_rec_slot >= 0) {
            int lvl = psp_mic_poll_level();
            train_rec_frames++;
            gboard_set_ptt_recording(1, lvl, 1);
            if ((!(pad.Buttons & PSP_CTRL_CROSS) && train_rec_frames > 15) || train_rec_frames >= 130) {
                psp_mic_train_slot(train_rec_slot);
                gboard_set_ptt_recording(0, 0, 1);
                char ok_msg[96];
                snprintf(ok_msg, sizeof(ok_msg), "Stimmprofil gespeichert fuer: '%s'", psp_mic_get_train_phrase(train_rec_slot));
                set_status(ok_msg);
                train_rec_slot = -1;
                ui_shadow_valid = 0;
            }
        }

        if (mic_rec_mode) {
            int lvl = psp_mic_poll_level();
            mic_rec_frames++;
            gboard_set_ptt_recording(1, lvl, 1);
            /* Wenn X losgelassen wurde (nach mind. 15 Frames) oder 140 Frames (~2.3 Sek.) erreicht sind -> Text einfuegen & fragen! */
            if ((!(pad.Buttons & PSP_CTRL_CROSS) && mic_rec_frames > 18) || mic_rec_frames >= 140) {
                mic_rec_mode = 0;
                gboard_set_ptt_recording(0, 0, 1);
                if (psp_mic_stop_and_transcribe(prompt, sizeof(prompt))) {
                    prompt_length = strlen(prompt);
                    gboard_update_suggestions(prompt);
                    ui_shadow_valid = 0;
                    set_status("Sprache erkannt -> Sende Frage an KI...");
                    pressed |= PSP_CTRL_START;
                }
            }
        }

        if (psp_tool_modal_is_open()) {
            if (pressed & PSP_CTRL_UP)    psp_tool_modal_move(0, -1);
            if (pressed & PSP_CTRL_DOWN)  psp_tool_modal_move(0, 1);
            if (pressed & PSP_CTRL_LEFT)  psp_tool_modal_move(-1, 0);
            if (pressed & PSP_CTRL_RIGHT) psp_tool_modal_move(1, 0);
            if (pressed & PSP_CTRL_CIRCLE) psp_tool_modal_close();
            if (pressed & PSP_CTRL_CROSS) {
                char spk[64];
                if (psp_tool_modal_press_x(spk, sizeof(spk)) && tts_enabled) psp_tts_speak(spk);
            }
            ui_refresh();
            previous = pad.Buttons;
            continue;
        }
        if (settings_is_open()) {
            if (pressed & PSP_CTRL_LEFT)  { settings_move(-1, 0); }
            if (pressed & PSP_CTRL_RIGHT) { settings_move(1, 0);  }
            if (pressed & PSP_CTRL_UP)    { settings_move(0, -1); }
            if (pressed & PSP_CTRL_DOWN)  { settings_move(0, 1);  }
            if ((pressed & PSP_CTRL_TRIANGLE) && (pad.Buttons & PSP_CTRL_LTRIGGER)) {
                size_t len = strlen(prompt);
                while (len > 0 && prompt[len - 1] == ' ') prompt[--len] = '\0';
                while (len > 0 && prompt[len - 1] != ' ') prompt[--len] = '\0';
                falcon_ui_set_draft(prompt);
                gboard_update_suggestions(prompt);
                ui_refresh();
            } else if (pressed & PSP_CTRL_TRIANGLE) { settings_close(); ui_shadow_valid = 0; }
            if (pressed & PSP_CTRL_CROSS) {
                int st_act = settings_press_x();
                if (st_act == 1) {
                    int nv = psp_tts_toggle_voice();
                    set_status(nv == 0 ? "Stimme: Katja (Edge DE)" : "Stimme: Conrad (Edge DE)");
                } else if (st_act == 2) {
                    int tch = -1, tw = 0;
                    psp_tts_speak("Hallo ich bin bereit und kann dir heute gerne helfen.");
                    psp_tts_get_diag(&tch, &tw);
                    int hits = psp_tts_get_last_hits();
                    char st_msg[96];
                    if (tw <= 0) {
                        snprintf(st_msg, sizeof(st_msg), "FEHLER: voice_edge.bin fehlt in PSP/GAME/02_PSP_KI_Assistent_DE!");
                    } else {
                        snprintf(st_msg, sizeof(st_msg), "Stimmen-Test OK: Bank=%d | Gespielt=%d Woerter", tw, hits);
                    }
                    set_status(st_msg); ui_shadow_valid = 0;
                } else if (st_act >= 10 && st_act <= 14) {
                    psp_mic_start();
                    train_rec_slot = st_act - 10;
                    train_rec_frames = 0;
                    set_status("Stimmtraining: Halte X gedrueckt und sprich den Satz!");
                } else if (st_act >= 10 && st_act <= 14) {
                    psp_mic_start();
                    train_rec_slot = st_act - 10;
                    train_rec_frames = 0;
                    set_status("Stimmtraining: Halte X gedrueckt und sprich den Satz!");
                }
                ui_shadow_valid = 0; gboard_mark_dirty();
            }
            if (settings_is_open()) {
                sceDisplayWaitVblankStart();
                psp_tool_modal_render();
        settings_render();
                continue;
            }
        }

        if (explorer_is_open()) {
            if (pressed & PSP_CTRL_LEFT)  { explorer_move(-1, 0); }
            if (pressed & PSP_CTRL_RIGHT) { explorer_move(1, 0);  }
            if (pressed & PSP_CTRL_UP)    { explorer_move(0, -1); }
            if (pressed & PSP_CTRL_DOWN)  { explorer_move(0, 1);  }
            if (pressed & PSP_CTRL_TRIANGLE) { explorer_go_up(); if (!explorer_is_open()) ui_shadow_valid = 0; }
            if (pressed & PSP_CTRL_CROSS) {
                if (explorer_press_x(prompt, sizeof(prompt))) {
                    char banner[128] = "";
                    char ai_query[512] = "";
                    if (strncmp(prompt, "bild datei ", 11) == 0 &&
                        analyze_file_for_llm(prompt + 11, 1, ai_query, sizeof(ai_query), banner, sizeof(banner))) {
                        snprintf(prompt, sizeof(prompt), "%s", ai_query);
                    } else if (strncmp(prompt, "datei pfad ", 11) == 0 &&
                               analyze_file_for_llm(prompt + 11, 0, ai_query, sizeof(ai_query), banner, sizeof(banner))) {
                        snprintf(prompt, sizeof(prompt), "%s", ai_query);
                    }
                    prompt_length = strlen(prompt);
                    gboard_update_suggestions(prompt);
                    pressed |= PSP_CTRL_START;
                }
                if (!explorer_is_open()) ui_shadow_valid = 0;
            }
            if (explorer_is_open()) {
                explorer_render();
                sceDisplayWaitVblankStart();
                continue;
            }
        }

        static uint32_t dpad_last_dir = 0;
        static int dpad_hold_ticks = 0;
        uint32_t cur_dir = pad.Buttons & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_UP | PSP_CTRL_DOWN);
        if (cur_dir != 0) {
            if (cur_dir != dpad_last_dir) {
                dpad_last_dir = cur_dir;
                dpad_hold_ticks = 0;
            } else {
                dpad_hold_ticks++;
                if (dpad_hold_ticks >= 14 && ((dpad_hold_ticks - 14) % 4 == 0)) {
                    pressed |= cur_dir;
                }
            }
        } else {
            dpad_last_dir = 0;
            dpad_hold_ticks = 0;
        }
        if (pressed & PSP_CTRL_LEFT)  { gboard_move(-1, 0); }
        if (pressed & PSP_CTRL_RIGHT) { gboard_move(1, 0); }
        if (pressed & PSP_CTRL_UP)    { gboard_move(0, -1); }
        if (pressed & PSP_CTRL_DOWN)  { gboard_move(0, 1); }
        if (pressed & PSP_CTRL_LTRIGGER) gboard_toggle_shift();

        /* Analog stick scrolls the transcript, repeating while held. */
        if (pad.Ly < 64 || pad.Ly > 192) {
            if (scroll_hold == 0) {
                int maximum = falcon_ui_max_scroll();
                ui_state.scroll += pad.Ly < 64 ? -1 : 1;
                if (ui_state.scroll < 0) ui_state.scroll = 0;
                if (ui_state.scroll > maximum) ui_state.scroll = maximum;
            }
            scroll_hold = (scroll_hold + 1) % 4;
        } else {
            scroll_hold = 0;
        }

        prompt_length = strlen(prompt);
        if (pressed & PSP_CTRL_CROSS) {
            int had_overlay = gboard_is_plus_open() || gboard_is_side_open();
            int act = gboard_press_current(prompt, sizeof(prompt));
            int has_overlay = gboard_is_plus_open() || gboard_is_side_open();
            prompt_length = strlen(prompt);
            gboard_update_suggestions(prompt);

            if (had_overlay || has_overlay) {
                ui_shadow_valid = 0;
                gboard_mark_dirty();
            }

            if (act == 1) {
                pressed |= PSP_CTRL_START;
            } else if (act == 2) {
                memset(&ui_state, 0, sizeof(ui_state));
                prompt[0] = '\0';
                prompt_length = 0;
                gboard_update_suggestions(prompt);
                ui_shadow_valid = 0;
                set_status("Neuer Chat gestartet.");
            } else if (act == 3) {
                int next_v = psp_tts_toggle_voice();
                ui_shadow_valid = 0;
                set_status(next_v == 0 ? "Stimme: Katja (Edge DE)" : "Stimme: Conrad (Edge DE)");
            } else if (act == 4) {
                const char *mfile = gboard_get_selected_model();
                switch_model_and_reload(mfile);
                ui_shadow_valid = 0;
            } else if (act >= 10 && act <= 14) {
                execute_footer_action(act - 10);
            } else if (act == 5) {
                ui_shadow_valid = 0;
            } else if (act == 6) {
                cfg_max_tokens_idx = 0; /* Hydrogen: Kompakte, schnelle Alltagsantworten */
                ui_shadow_valid = 0;
                set_status("Hydrogen: Schneller Standard fuer Alltag, Mails & Coding");
            } else if (act == 7) {
                cfg_max_tokens_idx = 2; /* Carbon: Ausfuehrliches Deep-Reasoning */
                ui_shadow_valid = 0;
                set_status("Carbon: Tiefes Reasoning fuer Architektur, Audits & Bugs");
            } else if (act == 8) {
                psp_mic_start();
                mic_rec_mode = 1;
                mic_rec_frames = 0;
                gboard_set_ptt_recording(1, 20, 1);
                set_status("Mikrofon aktiv: Jetzt Frage sprechen!");
            } else if (had_overlay && !has_overlay && prompt[0] != '\0') {
                ui_shadow_valid = 0;
                set_status("Vorlage geladen - tippe deine Frage!");
            }
            draft_changed = 1;
        }
        if ((pressed & PSP_CTRL_SQUARE) && prompt_length + 1 < sizeof(prompt)) {
            prompt[prompt_length] = ' ';
            gboard_update_suggestions(prompt);
            prompt[prompt_length + 1] = '\0';
            draft_changed = 1;
        }
        if (pressed & PSP_CTRL_TRIANGLE) {
            if (gboard_is_side_open() || gboard_is_plus_open()) {
                if (gboard_is_side_open()) gboard_toggle_side_menu();
                if (gboard_is_plus_open()) gboard_toggle_plus_menu();
                ui_shadow_valid = 0;
                gboard_mark_dirty();
                pressed &= ~PSP_CTRL_TRIANGLE;
            }
        }
        if ((pressed & PSP_CTRL_TRIANGLE) && prompt_length) {
            prompt[prompt_length - 1] = '\0';
            gboard_update_suggestions(prompt);
            draft_changed = 1;
        }
        if (pressed & PSP_CTRL_SQUARE) {
            if (gboard_is_hidden()) { gboard_set_hidden(0); ui_shadow_valid = 0; }
            size_t pl = strlen(prompt);
            if (pl + 2 < sizeof(prompt)) {
                prompt[pl] = ' ';
                prompt[pl + 1] = 0;
                gboard_update_suggestions(prompt);
                draft_changed = 1;
            }
        }
        if (pressed & PSP_CTRL_SELECT) {
            prompt[0] = '\0';
            gboard_update_suggestions(prompt);
            conv_position = 0;
            conv_pending = -1;
            ui_state.context_used = 0;
            ui_state.scroll = 0;
            falcon_ui_reset();
            draft_changed = 1;
            set_status("Neuer Chat gestartet.");
        }
        if (draft_changed) {
            falcon_ui_set_draft(prompt);
            scroll_to_end();
            draft_changed = 0;
        }

        if (timer_active) {
            unsigned long long now_t = 0;
            sceRtcGetCurrentTick(&now_t);
            if (now_t >= timer_end_tick) {
                timer_active = 0;
                const char *alarm_msg = "Achtung! Dein Timer ist abgelaufen!";
                falcon_ui_append(alarm_msg, strlen(alarm_msg));
                falcon_ui_end_turn();
                set_status("TIMER ABGELAUFEN!");
                ui_refresh();
                psp_tts_beep(880, 250);
                if (tts_enabled) psp_tts_speak(alarm_msg);
            }
        }
        if ((pad.Buttons & PSP_CTRL_RTRIGGER) && (pressed & PSP_CTRL_TRIANGLE)) {
            if (reply_speech_len > 0) {
                set_status("Wiederhole letzte Antwort...");
                ui_refresh();
                psp_tts_speak(reply_speech_buf);
                set_status("Bereit");
                ui_refresh();
            }
            pressed &= ~PSP_CTRL_TRIANGLE;
        }
        if ((pad.Buttons & PSP_CTRL_RTRIGGER) && (pressed & PSP_CTRL_SQUARE)) {
            int fem = psp_tts_toggle_voice();
            set_status(fem ? "Stimme: Weiblich (de+f3)" : "Stimme: Maennlich (de+m3)");
            ui_refresh();
            pressed &= ~PSP_CTRL_SQUARE;
        }
        if (pressed & PSP_CTRL_START) {
            int turn_tokens, max_new, generated = 0, ok;
            int next_position = 0, pending = -1;
            unsigned int elapsed, reply_elapsed;
            if (!prompt[0]) {
                set_status("Erst Frage eintippen, dann START druecken.");
                ui_refresh();
                sceDisplayWaitVblankStart();
                continue;
            }
            char instant_reply[512];
            if (try_instant_hardware_tool(prompt, instant_reply, sizeof(instant_reply))) {
{
            int kb_restore_after_turn = !gboard_is_hidden();
            if (kb_restore_after_turn) {
                gboard_set_hidden(1);
                ui_shadow_valid = 0;
                ui_refresh();
            }

                snprintf(last_user_q, sizeof(last_user_q), "%s", prompt);
            falcon_ui_commit_draft(prompt);
                prompt[0] = '\0';
            gboard_update_suggestions(prompt);
                falcon_ui_append(instant_reply, strlen(instant_reply));
                snprintf(reply_speech_buf, sizeof(reply_speech_buf), "%s", instant_reply);
                reply_speech_len = strlen(reply_speech_buf);
                falcon_ui_end_turn();
                falcon_ui_set_draft(prompt);
                scroll_to_end();
                set_status("Bereit (Sofort-Werkzeug)");
                ui_refresh();
                if (tts_enabled) psp_tts_speak(reply_speech_buf);
                previous = pad.Buttons;
                continue;
            
            if (kb_restore_after_turn) {
                gboard_set_hidden(0);
                ui_shadow_valid = 0;
                ui_refresh();
            }
        }}
            if (conv_position == 0) {
                {
                static char grounded_prompt[1024];
                static char rag_hint[320];
                {
                    char low_p[128] = {0};
                    for (size_t k = 0; prompt[k] && k < 127; ++k)
                        low_p[k] = (prompt[k] >= 'A' && prompt[k] <= 'Z') ? (char)(prompt[k] + 32) : prompt[k];
                    if (strstr(low_p, "was kannst du") || strstr(low_p, "wer bist du") || strstr(low_p, "deine funktionen")) {
                        snprintf(grounded_prompt, sizeof(grounded_prompt),
                                 "Kontext: Ich bin ein deutscher Offline-KI-Assistent auf der Sony PSP-1000 mit Wissensbank, Funk- und Technikrechner, Morse-Generator, Code-Editor und Sprachausgabe.\nFrage: %.90s\nAntwort:",
                                 prompt);
                    } else if (psp_knowledge_get_context(prompt, rag_hint, sizeof(rag_hint))) {
                        snprintf(grounded_prompt, sizeof(grounded_prompt),
                                 "Kontext: %.110s\nFrage: %.95s\nAntwort:",
                                 rag_hint, prompt);
                    } else {
                        snprintf(grounded_prompt, sizeof(grounded_prompt),
                                 "Frage: %.120s\nAntwort:",
                                 prompt);
                    }
                }
                turn_tokens = falcon_build_chat_prompt(&model, grounded_prompt,
                                                       tokens, TOKEN_CAPACITY);
            }
            } else {
                /* Continue the conversation: close the previous assistant
                 * turn and append the new user turn. Only these delta
                 * tokens are processed; accumulated state is kept. */
                turn_tokens = 0;
                if (conv_pending >= 0) tokens[turn_tokens++] = conv_pending;
                tokens[turn_tokens++] = model.config.im_end_id;
                turn_tokens = append_tokens(&model, "\n", tokens, turn_tokens);
                if (turn_tokens > 0 && turn_tokens < TOKEN_CAPACITY)
                    tokens[turn_tokens++] = model.config.im_start_id;
                turn_tokens = append_tokens(&model, "user\n", tokens, turn_tokens);
                turn_tokens = append_tokens(&model, prompt, tokens, turn_tokens);
                if (turn_tokens > 0 && turn_tokens < TOKEN_CAPACITY)
                    tokens[turn_tokens++] = model.config.im_end_id;
                turn_tokens = append_tokens(&model, "\n", tokens, turn_tokens);
                if (turn_tokens > 0 && turn_tokens < TOKEN_CAPACITY)
                    tokens[turn_tokens++] = model.config.im_start_id;
                turn_tokens = append_tokens(&model, "assistant\n",
                                            tokens, turn_tokens);
            }
            /* model.config.context is the granted context (startup may
             * have backed off below the configured one). A turn needs
             * room for at least 8 reply tokens after its own tokens. */
            if (turn_tokens <= 0 || turn_tokens >= TOKEN_CAPACITY ||
                (conv_position == 0 &&
                 turn_tokens + 8 > model.config.context)) {
                set_status("Nachricht zu lang fuer %d Tokens.",
                           model.config.context);
                ui_refresh();
                continue;
            }
            max_new = model.config.context - conv_position - turn_tokens;
            if (max_new > config.max_reply_tokens)
                max_new = config.max_reply_tokens;
            if (max_new < 8) {
                set_status("Chat voll! SELECT startet einen neuen Chat.");
                ui_refresh();
                continue;
            }

            /* Freeze the typed line into history and clear the editor
             * right away, so the message can never be on screen twice. */
            falcon_ui_commit_draft(prompt);
            prompt[0] = '\0';
            gboard_update_suggestions(prompt);
            turn_start_position = conv_position;
            turn_prompt_tokens = turn_tokens;
            turn_started_us = sceKernelGetSystemTimeLow();
            reply_tokens = 0;
            reply_speech_len = 0;
            spoken_offset = 0;
            reply_speech_buf[0] = '\0';
            stop_requested = 0;
            ui_state.busy = 1;
            scroll_to_end();
            set_status("Verarbeite Frage... 0%%");
            ui_refresh();

            trace_line("[stage] turn begin at %d, %d turn tokens, max_new %d",
                       conv_position, turn_tokens, max_new);
            trace_power_state("turn begin");
            /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
            runtime.forward_us = 0;
            runtime.matvec_us = 0;
            runtime.streamed_bytes = 0;
            falcon_prefetch_stats_reset();
            float logic_temp = (config.temperature > 0.35f) ? 0.28f : config.temperature;
            float logic_rep  = (config.repetition_penalty < 1.28f) ? 1.28f : config.repetition_penalty;
            falcon_sampler_init(&sampler, logic_temp, 0.85f, 24, logic_rep, (uint64_t)time(NULL));
            if (cfg_cpu_powersave == 1) scePowerSetClockFrequency(333, 333, 166);
            ok = falcon_generate_turn(&model, &runtime, &sampler, tokens,
                                      turn_tokens, conv_position, max_new,
                                      output_token, NULL, &generated,
                                      &next_position, &pending);
            elapsed = sceKernelGetSystemTimeLow() - turn_started_us;
            if (ok) {
                conv_position = next_position;
                conv_pending = pending;
            } else {
                conv_position = 0;
                conv_pending = -1;
                falcon_ui_reset();
            }
            falcon_ui_end_turn();
            scroll_to_end();
            ui_refresh();
            if (ok && reply_speech_len > 8) llm_cache_store(last_user_q, reply_speech_buf);
            if (tts_enabled && reply_speech_len > spoken_offset) {
                set_status("Spreche Antwort...");
                ui_refresh();
                psp_tts_speak(reply_speech_buf + spoken_offset);
                spoken_offset = reply_speech_len;
            }
            falcon_ui_set_draft(prompt);
            ui_state.busy = 0;
            ui_state.context_used = conv_position;
            scroll_to_end();
            /* elapsed spans the whole turn (prompt + reply); the reply
             * clock starts at the first generated token, matching the
             * live t/s shown during generation. */
            reply_elapsed = reply_tokens > 0 ?
                sceKernelGetSystemTimeLow() - reply_started_us : 0;
            trace_line("[stage] turn %s, %d tokens, %u ms, io_error %d, ctx %d/%d",
                       ok ? "ok" : "FAILED", generated, elapsed / 1000u,
                       runtime.io_error, conv_position, model.config.context);
            /* Perf split for tuning: matvec time includes its file I/O;
             * (forward - matvec) is attention/mamba/norm/misc; the rest of
             * elapsed is sampling, UI, and trace overhead. */
            trace_line("[perf] forward %u ms, matvec %u ms, streamed %u KiB, "
                       "prompt %u ms, reply %u ms, realigned %u",
                       runtime.forward_us / 1000u, runtime.matvec_us / 1000u,
                       (unsigned)(runtime.streamed_bytes / 1024u),
                       (elapsed - reply_elapsed) / 1000u,
                       reply_elapsed / 1000u,
                       (unsigned)runtime.realigned_groups);
            {
                unsigned int pf_kib, pf_wait;
                int pf_alive;
                falcon_prefetch_stats(&pf_kib, &pf_wait, &pf_alive);
                trace_line("[perf] prefetch served %u KiB, waited %u ms, "
                           "alive %d", pf_kib, pf_wait, pf_alive);
            }
            trace_power_state("turn end");
            /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
            if (!ok)
                set_status("Fehler beim Lesen der Modell-Datei.");
            else if (generated > 1) {
                unsigned int tps_tenths = reply_elapsed ?
                    (unsigned)(generated - 1) * 10000000u / reply_elapsed : 0;
                set_status("Fertig: %d Woerter in %u Sek. (%u.%u t/s). START = Senden.",
                           generated, reply_elapsed / 1000000u,
                           tps_tenths / 10u, tps_tenths % 10u);
            }
            else if (generated == 1)
                set_status("Fertig: 1 Wort. START sendet die naechste Frage.");
            else
                set_status("Keine weitere Ausgabe. START sendet naechste Frage.");
            previous = pad.Buttons;
        }

        sceDisplayWaitVblankStart();
        ui_refresh();
    }

    trace_line("[stage] clean exit");
    /* trace_sync deaktiviert - volle MS-Bus-Bandbreite */
    if (trace_fd >= 0) sceIoClose(trace_fd);
    falcon_prefetch_close();
    falcon_runtime_free(&runtime);
    falcon_model_close(&model);
    if (volatile_locked) sceKernelVolatileMemUnlock(0);
    if (lock_rc >= 0) scePowerUnlock(0);
    sceKernelExitGame();
    return 0;
}
