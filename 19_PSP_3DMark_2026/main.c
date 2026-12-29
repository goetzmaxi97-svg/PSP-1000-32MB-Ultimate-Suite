#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspiofilemgr.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include "scenes_firestrike.h"
#include "scenes_timespy.h"
#include "scenes_portroyal.h"
#include "audio_synth.h"

PSP_MODULE_INFO("3DMark_PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(12288);

#define MAX_LOG_FRAMES 4096
#define SCORES_DB_PATH "ms0:/3DMARK_SCORES.BIN"
#define RESULT_CSV_PATH "ms0:/3DMARK_RESULT.CSV"

typedef struct __attribute__((packed)) {
    int suite, total_score, gfx_score, cpu_score, comb_score, cpu_mhz, valid;
    char console[20];
    char timestamp[24];
} ScoreEntry;

static float g_frametimes[MAX_LOG_FRAMES];
static int g_ft_count = 0, g_live_graph = 0, g_aborted = 0;

static int exit_callback(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; sceKernelExitGame(); return 0; }
static int callback_thread(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit Callback", exit_callback, NULL)); sceKernelSleepThreadCB(); return 0; }
static void setup_callbacks(void) { int th = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0); if (th >= 0) sceKernelStartThread(th, 0, 0); }

static size_t __attribute__((unused)) get_free_ram_bytes(void) {
    void *blocks[64]; int n = 0; size_t total = 0;
    while (n < 64) { void *p = malloc(256 * 1024); if (!p) break; blocks[n++] = p; total += 256 * 1024; }
    for (int i = 0; i < n; ++i) free(blocks[i]);
    return total;
}

static int __attribute__((unused)) detect_is_64mb(void) {
    void *p = malloc(26 * 1024 * 1024);
    if (p) { free(p); return 1; }
    return (sceKernelTotalFreeMemSize() > 34 * 1024 * 1024) ? 1 : 0;
}

static void draw_live_overlay(float cur_fps, int pct, unsigned short accent) {
    gu_core_draw_rect(0, 269, (pct * 480) / 100, 3, accent);
    if (!g_live_graph || g_ft_count < 2) return;
    gu_core_draw_panel(8, 8, 176, 54, COL565_PANEL, COL565_BORDER);
    char buf[48];
    snprintf(buf, sizeof(buf), "LIVE %.1f FPS (%.1fms)", cur_fps, (cur_fps > 0.1f) ? (1000.0f / cur_fps) : 0.0f);
    gu_core_draw_text(14, 12, accent, 1, buf);
    int start = (g_ft_count > 160) ? (g_ft_count - 160) : 0;
    for (int i = start; i < g_ft_count; ++i) {
        int h = (int)(g_frametimes[i] * 0.75f);
        if (h < 1) h = 1;
        if (h > 32) h = 32;
        gu_core_draw_rect(14 + (i - start), 56 - h, 1, h, (g_frametimes[i] > 33.3f) ? COL565_YELLOW : accent);
    }
}

static int g_freecam = 0;
static int g_osd_mode = 0;
static float g_fc_x = 0.0f, g_fc_y = 0.0f;
static void show_stage_title_card(const char *suite_name, const char *stage_title, const char *subtitle, unsigned short acc) {
    for (int f = 0; f != 55 && !g_aborted; ++f) {
        scePowerTick(PSP_POWER_TICK_ALL);
        SceCtrlData pad; sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_CIRCLE) { g_aborted = 1; break; }
        sceGuStart(GU_DIRECT, (void *)(0x40000000u | (unsigned int)g_gu_list));
        sceGuClearColor(0xFF141110u);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
        gu_core_draw_panel(30, 58, 420, 156, COL565_PANEL, acc);
        gu_core_draw_rect(30, 58, 420, 24, acc);
        gu_core_draw_text(42, 65, 0x0000u, 1, suite_name);
        gu_core_draw_text(42, 102, COL565_WHITE, 2, stage_title);
        gu_core_draw_text(42, 134, acc, 1, subtitle);
        gu_core_draw_text(42, 154, COL565_GRAY, 1, "Hardware: MIPS R4000 333MHz | VFPU | GE | 480x272");
        int bw = (f * 396) / 54;
        gu_core_draw_rect(42, 182, 396, 12, 0x2104u);
        gu_core_draw_rect(42, 182, bw, 12, acc);
        gu_core_draw_rect(42 + ((bw > 24) ? (bw - 24) : 0), 178, 24, 20, COL565_WHITE);
        gu_core_draw_text(42, 200, COL565_WHITE, 1, "[SELECT] Freie Analog-Kamera  |  [O] Abbruch");
        static unsigned int prev_sel_btn = 0;
        if ((pad.Buttons & PSP_CTRL_TRIANGLE) && !(prev_sel_btn & PSP_CTRL_TRIANGLE)) g_osd_mode = (g_osd_mode + 1) % 3;
        if ((pad.Buttons & PSP_CTRL_SELECT) && !(prev_sel_btn & PSP_CTRL_SELECT)) { g_freecam ^= 1; if (!g_freecam) { g_fc_x = 0.0f; g_fc_y = 0.0f; } }
        prev_sel_btn = pad.Buttons;
        if (g_freecam) {
            float ax = ((float)pad.Lx - 128.0f) / 128.0f, ay = ((float)pad.Ly - 128.0f) / 128.0f;
            if (fabsf(ax) > 0.15f) g_fc_x += ax * 0.06f;
            if (fabsf(ay) > 0.15f) g_fc_y -= ay * 0.05f;
            gu_core_draw_text(335, 256, COL565_GREEN, 1, "FREE-CAM [STICK]");
        }
        fs_set_cam_offset(g_fc_x, g_fc_y); ts_set_cam_offset(g_fc_x, g_fc_y); pr_set_cam_offset(g_fc_x, g_fc_y);
        sceGuFinish(); sceGuSync(0, 0); gu_core_swap_buffers(); sceKernelDelayThread(200);
    }
}

static float run_benchmark_pass(void (*update_fn)(float dt), void (*render_fn)(void), float duration_sec, unsigned short accent, int log_frames) {
    u64 start_tick = 0, prev_tick = 0, curr_tick = 0;
    u32 tick_res = sceRtcGetTickResolution();
    scePowerTick(PSP_POWER_TICK_ALL); sceGuStart(GU_DIRECT, (void *)(0x40000000u | (unsigned int)g_gu_list));
    update_fn(1.0f / 60.0f); render_fn(); sceGuFinish(); sceGuSync(0, 0); gu_core_swap_buffers(); sceKernelDelayThread(200);

    sceRtcGetCurrentTick(&start_tick); prev_tick = start_tick;
    u32 frames = 0; float elapsed = 0.0f; const float fixed_dt = 1.0f / 60.0f;
    SceCtrlData pad; unsigned int prev_btn = 0;

    while (elapsed < duration_sec) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned int pr = pad.Buttons & ~prev_btn; prev_btn = pad.Buttons;
        if (pr & PSP_CTRL_START)    { g_aborted = 1; break; }
        if (pr & PSP_CTRL_SELECT)   { g_live_graph ^= 1; }
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_RTRIGGER)) {
            if (gu_core_save_bmp_screenshot("ms0:/PICTURE/3DMARK.BMP") == 0) {
                sceGuClearColor(0xFFFFFFFFu); sceGuClear(GU_COLOR_BUFFER_BIT);
                sceGuFinish(); sceGuSync(0, 0); gu_core_swap_buffers(); sceKernelDelayThread(200);
                sceKernelDelayThread(60000);
                continue;
            }
        } else if (pr & PSP_CTRL_RTRIGGER) {
            audio_synth_toggle_mute();
        }

        scePowerTick(PSP_POWER_TICK_ALL); sceGuStart(GU_DIRECT, (void *)(0x40000000u | (unsigned int)g_gu_list));
        update_fn(fixed_dt); render_fn();
        int pct = (int)((elapsed / duration_sec) * 100.0f); if (pct > 100) pct = 100;
        draw_live_overlay((elapsed > 0.02f) ? ((float)frames / elapsed) : 60.0f, pct, accent);

        sceGuFinish(); sceGuSync(0, 0); gu_core_swap_buffers(); sceKernelDelayThread(200);
        sceRtcGetCurrentTick(&curr_tick);
        float ft_ms = (float)(curr_tick - prev_tick) * 1000.0f / (float)tick_res;
        prev_tick = curr_tick;
        if (log_frames && g_ft_count < MAX_LOG_FRAMES) g_frametimes[g_ft_count++] = ft_ms;
        frames++;
        elapsed = (float)(curr_tick - start_tick) / (float)tick_res;
    }
    return (elapsed > 0.05f) ? ((float)frames / elapsed) : 0.0f;
}

static int cmp_float_desc(const void *a, const void *b) {
    float fa = *(const float *)a, fb = *(const float *)b;
    return (fa < fb) ? 1 : ((fa > fb) ? -1 : 0);
}

static void analyze_frametimes(float *avg_fps, float *low1_fps, float *low01_fps, float *stutter_pct) {
    if (g_ft_count <= 0) { *avg_fps = *low1_fps = *low01_fps = *stutter_pct = 0.0f; return; }
    float sum = 0.0f; int stutters = 0;
    for (int i = 0; i < g_ft_count; ++i) {
        sum += g_frametimes[i];
        if (i >= 10) {
            float m10 = 0.0f;
            for (int k = i - 10; k < i; ++k) m10 += g_frametimes[k];
            if (g_frametimes[i] > m10 * 0.2f) stutters++;
        }
    }
    float avg_ms = sum / (float)g_ft_count;
    *avg_fps = (avg_ms > 0.001f) ? (1000.0f / avg_ms) : 0.0f;
    *stutter_pct = ((float)stutters * 100.0f) / (float)g_ft_count;

    float *sorted = (float *)malloc((size_t)g_ft_count * sizeof(float));
    if (sorted) {
        memcpy(sorted, g_frametimes, (size_t)g_ft_count * sizeof(float));
        qsort(sorted, (size_t)g_ft_count, sizeof(float), cmp_float_desc);
        int n1 = g_ft_count / 100; if (n1 < 1) n1 = 1;
        int n01 = g_ft_count / 1000; if (n01 < 1) n01 = 1;
        float s1 = 0.0f, s01 = 0.0f;
        for (int i = 0; i < n1; ++i) s1 += sorted[i];
        for (int i = 0; i < n01; ++i) s01 += sorted[i];
        *low1_fps  = (s1 > 0.001f)  ? (1000.0f / (s1 / (float)n1))   : *avg_fps;
        *low01_fps = (s01 > 0.001f) ? (1000.0f / (s01 / (float)n01)) : *low1_fps;
        free(sorted);
    } else { *low1_fps = *low01_fps = *avg_fps; }
}

static int update_highscore_db(const ScoreEntry *cur) {
    ScoreEntry db[3][10]; memset(db, 0, sizeof(db));
    SceUID fd = sceIoOpen(SCORES_DB_PATH, PSP_O_RDONLY, 0);
    if (fd >= 0) { sceIoRead(fd, db, sizeof(db)); sceIoClose(fd); }
    int s = cur->suite % 3, pb = db[s][0].total_score;
    if (cur->total_score > pb) pb = cur->total_score;
    for (int i = 0; i < 10; ++i) {
        if (cur->total_score > db[s][i].total_score) {
            for (int j = 9; j > i; --j) db[s][j] = db[s][j - 1];
            db[s][i] = *cur; break;
        }
    }
    SceUID wfd = sceIoOpen(SCORES_DB_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (wfd >= 0) { sceIoWrite(wfd, db, sizeof(db)); sceIoClose(wfd); }
    return pb;
}

static int export_result_csv(const ScoreEntry *sc, float avg_fps, float l1, float l01, float stut) {
    SceUID fd = sceIoOpen(RESULT_CSV_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return -1;
    char hdr[320];
    int hn = snprintf(hdr, sizeof(hdr),
        "Suite,TotalScore,GfxScore,CpuScore,CombScore,CpuMHz,Valid,AvgFPS,Low1FPS,Low01FPS,StutterPct\r\n"
        "%s,%d,%d,%d,%d,%d,%s,%.2f,%.2f,%.2f,%.2f\r\n\r\nFrameIndex,FrametimeMs\r\n",
        sc->suite == 0 ? "FireStrike" : "TimeSpy", sc->total_score, sc->gfx_score, sc->cpu_score, sc->comb_score,
        sc->cpu_mhz, sc->valid ? "VALID" : "CUSTOM", avg_fps, l1, l01, stut);
    sceIoWrite(fd, hdr, hn);
    for (int i = 0; i < g_ft_count; ++i) {
        char line[48]; int ln = snprintf(line, sizeof(line), "%d,%.3f\r\n", i, g_frametimes[i]);
        sceIoWrite(fd, line, ln);
    }
    sceIoClose(fd); return 0;
}

static void draw_bar_row(int y, const char *label, int score, int max_ref, unsigned short col) {
    gu_core_draw_text(22, y + 2, COL565_WHITE, 1, label);
    int w = (max_ref > 0) ? ((score * 210) / max_ref) : 10;
    if (w < 4) w = 4;
    if (w > 210) w = 210;
    gu_core_draw_rect(192, y + 1, w, 9, col);
    char sbuf[16]; snprintf(sbuf, sizeof(sbuf), "%d", score);
    gu_core_draw_text(408, y + 2, col, 1, sbuf);
}


extern void fs_inspect_fire(float t);
extern void fs_inspect_ice(float t);
extern void ts_inspect_cruiser(float t);
extern void ts_inspect_mech(float t);
extern void pr_inspect_relic(float t);

static void run_3d_model_inspector(void) {
    const char *names[5] = {
        "1/5 FIRE STRIKE: VULKAN-KOLOSS (256x256 HD MAGMA + HIGH-POLY)",
        "2/5 FIRE STRIKE: EIS-ASSASSINE (256x256 HD FROST + ENV-MAP)",
        "3/5 TIME SPY: HOLOGRAMM-RAUMKREUZER & DROHNEN (ENV-MAP)",
        "4/5 TIME SPY: ARTIKULIERTER 3D-KAMPF-MECH & DOPPELHELIX",
        "5/5 PORT ROYAL: CHROM-GYROSKOP-RELIKT & RAYTRACE-SPHAEREN"
    };
    int idx = 0;
    float yaw = 0.4f, pitch = 0.15f, dist = 3.2f, t = 0.0f;
    SceCtrlData pad, prev;
    sceCtrlPeekBufferPositive(&prev, 1);

    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned int pr = pad.Buttons & ~prev.Buttons;
        prev = pad;

        if (pr & PSP_CTRL_CIRCLE) break;
        if (pr & PSP_CTRL_LEFT)  idx = (idx + 4) % 5;
        if (pr & PSP_CTRL_RIGHT) idx = (idx + 1) % 5;
        if (pad.Buttons & PSP_CTRL_LTRIGGER) dist += 0.06f;
        if (pad.Buttons & PSP_CTRL_RTRIGGER) dist -= 0.06f;
        if (dist < 1.35f) dist = 1.35f;
        if (dist > 6.80f) dist = 6.80f;

        float ax = ((float)pad.Lx - 128.0f) / 128.0f;
        float ay = ((float)pad.Ly - 128.0f) / 128.0f;
        if (fabsf(ax) > 0.15f) yaw += ax * 0.055f;
        else yaw += 0.008f;
        if (fabsf(ay) > 0.15f) pitch += ay * 0.040f;
        if (pitch < -0.65f) pitch = -0.65f;
        if (pitch >  0.85f) pitch =  0.85f;
        t += 0.0166f;

        scePowerTick(PSP_POWER_TICK_ALL);
        sceGuStart(GU_DIRECT, (void *)(0x40000000u | (unsigned int)g_gu_list));
        sceGuClearColor(0xFF161A24u);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
        sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);

        sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
        sceGumPerspective(55.0f, 16.0f / 9.0f, 0.30f, 60.00f);
        sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
        float cy = (idx >= 2) ? 0.25f : 1.05f;
        float cz_off = (idx >= 2) ? -5.0f : 0.0f;
        ScePspFVector3 eye = { sinf(yaw) * cosf(pitch) * dist, cy + sinf(pitch) * dist, cz_off + cosf(yaw) * cosf(pitch) * dist };
        ScePspFVector3 ctr = { (idx == 3) ? -1.35f : 0.0f, cy, cz_off };
        ScePspFVector3 up  = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &ctr, &up);

        sceGuEnable(GU_LIGHTING); sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
        sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu); sceGuSpecular(24.0f);
        sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuAmbient(0xFFA8A8B8u);
        ScePspFVector3 l0 = { 2.5f, 3.0f, cz_off + 3.0f }, l1 = { -2.5f, 1.5f, cz_off - 2.5f };
        sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &l0);
        sceGuLightColor(0, GU_DIFFUSE, 0xFFFFEECCu); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(0, 0.2f, 0.03f, 0.003f);
        sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &l1);
        sceGuLightColor(1, GU_DIFFUSE, 0xFF66CCFFu); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(1, 0.2f, 0.03f, 0.003f);

        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        if (idx == 0) fs_inspect_fire(t);
        else if (idx == 1) fs_inspect_ice(t);
        else if (idx == 2) ts_inspect_cruiser(t);
        else if (idx == 3) ts_inspect_mech(t);
        else pr_inspect_relic(t);

        sceGuDisable(GU_LIGHTING); sceGuDisable(GU_LIGHT0); sceGuDisable(GU_LIGHT1); sceGuDisable(GU_TEXTURE_2D);
        gu_core_draw_rect(8, 8, 464, 20, 0x18E3u);
        gu_core_draw_text(14, 14, COL565_WHITE, 1, names[idx]);
        gu_core_draw_rect(8, 246, 464, 20, 0x18E3u);
        gu_core_draw_text(14, 252, COL565_GREEN, 1, "[</>] Modell  [STICK] 360-Drehung  [L/R] Zoom  [O] Zurueck");

        sceGuFinish(); sceGuSync(0, 0); gu_core_swap_buffers();
        sceDisplayWaitVblankStart();
    }
}

int main(void) {
    setup_callbacks();
    scePowerSetClockFrequency(333, 333, 166);
    gu_core_init();
    assets_proc_init();

    int is_64mb = 0;
    size_t free_ram_mb = 18;
    int suite = 0, run_mode = 0, stress_mode = 0, demo_on = 1, clock_333 = 1;
    SceCtrlData pad; unsigned int prev = 0;

    while (1) {
        audio_synth_set_suite(suite);
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) suite ^= 1;
        if (pr & PSP_CTRL_UP)   run_mode = (run_mode + 2) % 3;
        if (pr & PSP_CTRL_DOWN) run_mode = (run_mode + 1) % 3;
        if (pr & PSP_CTRL_SQUARE)   demo_on ^= 1;
        if (pr & PSP_CTRL_LTRIGGER) stress_mode ^= 1;
        if (pr & PSP_CTRL_RTRIGGER) audio_synth_toggle_mute();
        if (pr & PSP_CTRL_TRIANGLE) {
            clock_333 ^= 1;
            if (clock_333) scePowerSetClockFrequency(333, 333, 166);
            else           scePowerSetClockFrequency(222, 222, 111);
        }

        unsigned short acc = (suite == 0) ? COL565_FIRESTRK : COL565_TIMESPY;
        scePowerTick(PSP_POWER_TICK_ALL); sceGuStart(GU_DIRECT, (void *)(0x40000000u | (unsigned int)g_gu_list));
        gu_core_draw_carbon_bg();

        gu_core_draw_panel(10, 8, 460, 26, COL565_PANEL, acc);
        gu_core_draw_text(18, 14, COL565_WHITE, 2, "3DMARK PSP-1001");
        gu_core_draw_text(308, 17, acc, 1, "UL EDITION v1.0");

        gu_core_draw_panel(10, 40, 224, 108, COL565_PANEL, suite == 0 ? COL565_FIRESTRK : COL565_BORDER);
        if (suite == 0) gu_core_draw_rect(10, 40, 224, 5, COL565_FIRESTRK);
        gu_core_draw_text(20, 52, COL565_FIRESTRK, 2, "FIRE STRIKE");
        gu_core_draw_text(20, 74, COL565_GRAY, 1, "DX11 Class / 1080p->PSP");
        gu_core_draw_text(20, 88, COL565_WHITE, 1, "GT1 + GT2 + Phys + Comb");
        gu_core_draw_text(20, 104, COL565_GRAY, 1, "Bezier Splines & 4 Lights");

        gu_core_draw_panel(246, 40, 224, 108, COL565_PANEL, suite == 1 ? COL565_TIMESPY : COL565_BORDER);
        if (suite == 1) gu_core_draw_rect(246, 40, 224, 5, COL565_TIMESPY);
        gu_core_draw_text(256, 52, COL565_TIMESPY, 2, "TIME SPY");
        gu_core_draw_text(256, 74, COL565_GRAY, 1, "DX12 Class / 1440p->PSP");
        gu_core_draw_text(256, 88, COL565_WHITE, 1, "GT1 + GT2 + CPU Fracture");
        gu_core_draw_text(256, 104, COL565_GRAY, 1, "EnvMap Glass & Lightmap");

        gu_core_draw_panel(10, 154, 460, 58, COL565_PANEL, COL565_BORDER);
        char l1[64], l2[64], l3[64];
        const char *rm_names[3] = { "FULL BENCHMARK RUN", "CUSTOM: GRAPHICS GT1", "CUSTOM: CPU / PHYSICS" };
        snprintf(l1, sizeof(l1), "Mode: %s | %s", stress_mode ? "STRESS TEST (20 LOOPS)" : rm_names[run_mode], demo_on ? "DEMO:ON" : "DEMO:OFF");
        snprintf(l2, sizeof(l2), "Hardware: %s | Free RAM: %u MB", is_64mb ? "PSP-2000/3000 (64MB)" : "PSP-1001 Fat (32MB)", (unsigned int)free_ram_mb);
        snprintf(l3, sizeof(l3), "Clock: %s | Bat: %d%% (%dC) | Audio: %s",
                 clock_333 ? "333/166 MHz" : "222/111 MHz", scePowerGetBatteryLifePercent(), scePowerGetBatteryTemp(), audio_synth_is_muted() ? "MUTE" : "ON");
        gu_core_draw_text(18, 162, acc, 1, l1);
        gu_core_draw_text(18, 177, COL565_WHITE, 1, l2);
        gu_core_draw_text(18, 192, COL565_GREEN, 1, l3);

        gu_core_draw_panel(10, 218, 460, 46, COL565_PANEL, acc);
        gu_core_draw_text(18, 226, COL565_WHITE, 1, "[</>]Suite  [^/v]Custom  [L]Stress20  [[]]3D-Viewer  [^]Takt");
        gu_core_draw_text(18, 242, acc, 1, "[X] START BENCHMARK   [R] Audio Mute   [SELECT] LiveGraph");

        sceGuFinish(); sceGuSync(0, 0); gu_core_swap_buffers(); sceKernelDelayThread(200);

        if (pr & PSP_CTRL_SQUARE) { run_3d_model_inspector(); }
        if (pr & PSP_CTRL_CROSS) {
            g_aborted = 0; g_ft_count = 0;
            int total_score = 0, gfx_score = 0, cpu_score = 0, comb_score = 0;
            float fps_gt1 = 0.0f, fps_gt2 = 0.0f, fps_cpu = 0.0f, fps_comb = 0.0f, stability_pct = 100.0f;

            if (suite == 0) {
                fs_scenes_init();
                if (stress_mode) {
                    float fmin = 999.0f, fmax = 0.0f, fsum = 0.0f;
                    for (int lp = 0; lp < 20 && !g_aborted; ++lp) {
                        float lf = (show_stage_title_card("3DMARK FIRE STRIKE", "GRAPHICS TEST 1", "Spiked Arch Bridge | Flowing Magma | Geometry", acc), run_benchmark_pass(fs_gt1_update, fs_gt1_render, 15.0f, acc, 1));
                        if (lf < fmin) fmin = lf;
                        if (lf > fmax) fmax = lf;
                        fsum += lf;
                    }
                    float favg = fsum / 20.0f;
                    stability_pct = (favg > 0.1f) ? ((1.0f - ((fmax - fmin) / favg)) * 100.0f) : 0.0f;
                    total_score = gfx_score = (int)(favg * 45.0f);
                } else {
                    if (demo_on && run_mode == 0 && !g_aborted) (show_stage_title_card("3DMARK FIRE STRIKE", "DEMO: THE SHOWDOWN", "Volcanic Canyon | Dual-Sky | 4 HW Lights", acc), run_benchmark_pass(fs_demo_update, fs_demo_render, 95.0f, acc, 0));
                    if ((run_mode == 0 || run_mode == 1) && !g_aborted) fps_gt1 = (show_stage_title_card("3DMARK FIRE STRIKE", "GRAPHICS TEST 1", "Spiked Arch Bridge | Flowing Magma | Geometry", acc), run_benchmark_pass(fs_gt1_update, fs_gt1_render, 35.0f, acc, 1));
                    if (run_mode == 0 && !g_aborted) fps_gt2 = (show_stage_title_card("3DMARK FIRE STRIKE", "GRAPHICS TEST 2", "Illuminated Smoke Clouds | Sword Trails | Bloom", acc), run_benchmark_pass(fs_gt2_update, fs_gt2_render, 35.0f, acc, 1));
                    if ((run_mode == 0 || run_mode == 2) && !g_aborted) fps_cpu = (show_stage_title_card("3DMARK FIRE STRIKE", "PHYSICS TEST", "6 Shattering Temple Statues | 64 Rigid Bodies", acc), run_benchmark_pass(fs_phys_update, fs_phys_render, 25.0f, acc, 1));
                    if (run_mode == 0 && !g_aborted) fps_comb = (show_stage_title_card("3DMARK FIRE STRIKE", "COMBINED TEST", "Full Arena Battle + Physics + Post-FX Bloom", acc), run_benchmark_pass(fs_comb_update, fs_comb_render, 35.0f, acc, 1));
                    if (run_mode == 0) {
                        gfx_score  = (int)(45.0f * sqrtf(fps_gt1 * fps_gt2 + 0.01f));
                        cpu_score  = (int)(35.0f * fps_cpu);
                        comb_score = (int)(50.0f * fps_comb);
                        if (gfx_score > 0 && cpu_score > 0 && comb_score > 0)
                            total_score = (int)(1.0f / ((0.75f / (float)gfx_score) + (0.15f / (float)cpu_score) + (0.10f / (float)comb_score)));
                    } else {
                        gfx_score = (int)(fps_gt1 * 45.0f); cpu_score = (int)(fps_cpu * 35.0f);
                        total_score = (run_mode == 1) ? gfx_score : cpu_score;
                    }
                }
                fs_scenes_free();
            } else if (suite == 1) {
                ts_scenes_init();
                if (stress_mode) {
                    float fmin = 999.0f, fmax = 0.0f, fsum = 0.0f;
                    for (int lp = 0; lp < 20 && !g_aborted; ++lp) {
                        float lf = (show_stage_title_card("3DMARK TIME SPY", "GRAPHICS TEST 1", "Starship Holoprojector | Mirror Floor | Mech", acc), run_benchmark_pass(ts_gt1_update, ts_gt1_render, 15.0f, acc, 1));
                        if (lf < fmin) fmin = lf;
                        if (lf > fmax) fmax = lf;
                        fsum += lf;
                    }
                    float favg = fsum / 20.0f;
                    stability_pct = (favg > 0.1f) ? ((1.0f - ((fmax - fmin) / favg)) * 100.0f) : 0.0f;
                    total_score = gfx_score = (int)(favg * 40.0f);
                } else {
                    if (demo_on && run_mode == 0 && !g_aborted) (show_stage_title_card("3DMARK TIME SPY", "DEMO: SCI-FI MUSEUM", "Hologram Gallery | Volumetric Light Beams", acc), run_benchmark_pass(ts_demo_update, ts_demo_render, 10.0f, acc, 0));
                    if ((run_mode == 0 || run_mode == 1) && !g_aborted) fps_gt1 = (show_stage_title_card("3DMARK TIME SPY", "GRAPHICS TEST 1", "Starship Holoprojector | Mirror Floor | Mech", acc), run_benchmark_pass(ts_gt1_update, ts_gt1_render, 15.0f, acc, 1));
                    if (run_mode == 0 && !g_aborted) fps_gt2 = (show_stage_title_card("3DMARK TIME SPY", "GRAPHICS TEST 2", "Double-Helix Energy Core | Heavy Bloom", acc), run_benchmark_pass(ts_gt2_update, ts_gt2_render, 15.0f, acc, 1));
                    if ((run_mode == 0 || run_mode == 2) && !g_aborted) fps_cpu = (show_stage_title_card("3DMARK TIME SPY", "CPU TEST", "4D Time-Vortex Rings | 8 Crystal Monoliths", acc), run_benchmark_pass(ts_cpu_update, ts_cpu_render, 15.0f, acc, 1));
                    if (run_mode == 0) {
                        gfx_score = (int)(40.0f * sqrtf(fps_gt1 * fps_gt2 + 0.01f));
                        cpu_score = (int)(35.0f * fps_cpu);
                        if (gfx_score > 0 && cpu_score > 0)
                            total_score = (int)(1.0f / ((0.85f / (float)gfx_score) + (0.15f / (float)cpu_score)));
                    } else {
                        gfx_score = (int)(fps_gt1 * 40.0f); cpu_score = (int)(fps_cpu * 35.0f);
                        total_score = (run_mode == 1) ? gfx_score : cpu_score;
                    }
                }
                ts_scenes_free();
            } else {
                pr_scenes_init();
                if (stress_mode) {
                    float fmin = 999.0f, fmax = 0.0f, fsum = 0.0f;
                    for (int lp = 0; lp != 20 && !g_aborted; ++lp) {
                        float lf = run_benchmark_pass(pr_gt1_update, pr_gt1_render, 15.0f, acc, 1);
                        if (lf != 0.0f && (int)(lf * 10.0f) != (int)(fmin * 10.0f)) { if (fmin == 999.0f || lf < fmin) fmin = lf; }
                        if (lf > fmax) fmax = lf;
                        fsum += lf;
                    }
                    float favg = fsum / 20.0f;
                    stability_pct = (favg > 0.1f) ? ((1.0f - ((fmax - fmin) / favg)) * 100.0f) : 0.0f;
                    total_score = gfx_score = (int)(favg * 42.0f);
                } else {
                    if (demo_on && run_mode == 0 && !g_aborted) (show_stage_title_card("3DMARK PORT ROYAL", "DEMO: REFLECTION HALL", "Planar Mirror Floor | Chrome Spheres | God-Rays", acc), run_benchmark_pass(pr_demo_update, pr_demo_render, 12.0f, acc, 0));
                    if ((run_mode == 0 || run_mode == 1) && !g_aborted) fps_gt1 = (show_stage_title_card("3DMARK PORT ROYAL", "GRAPHICS TEST 1", "Real-Time Planar Reflections | 6 Chrome Orbs", acc), run_benchmark_pass(pr_gt1_update, pr_gt1_render, 18.0f, acc, 1));
                    if (run_mode == 0 && !g_aborted) fps_gt2 = (show_stage_title_card("3DMARK PORT ROYAL", "GRAPHICS TEST 2", "Volumetric Cathedral Rays | Heavy Specular Bloom", acc), run_benchmark_pass(pr_gt2_update, pr_gt2_render, 18.0f, acc, 1));
                    gfx_score = (int)(42.0f * ((fps_gt2 > 0.1f) ? sqrtf(fps_gt1 * fps_gt2 + 0.01f) : fps_gt1));
                    total_score = gfx_score;
                }
                pr_scenes_free();
            }

            if (!g_aborted) {
                float avg_fps = 0.0f, low1 = 0.0f, low01 = 0.0f, stut = 0.0f;
                analyze_frametimes(&avg_fps, &low1, &low01, &stut);
                ScoreEntry cur; memset(&cur, 0, sizeof(cur));
                cur.suite = suite; cur.total_score = total_score; cur.gfx_score = gfx_score;
                cur.cpu_score = cpu_score; cur.comb_score = comb_score; cur.cpu_mhz = clock_333 ? 333 : 222;
                cur.valid = (run_mode == 0 && clock_333 && !stress_mode) ? 1 : 0;
                snprintf(cur.console, sizeof(cur.console), "%s@%d", is_64mb ? "PSP-2000" : "PSP-1001", cur.cpu_mhz);
                ScePspDateTime tm; sceRtcGetCurrentClockLocalTime(&tm);
                snprintf(cur.timestamp, sizeof(cur.timestamp), "%04d-%02d-%02d", tm.year, tm.month, tm.day);

                int pb_score = update_highscore_db(&cur);
                char msg[64] = "[X] CSV Export  [NOTE/SEL+R] BMP Screenshot  [O] Menu";
                int flash = 0;

                while (1) {
                    sceCtrlReadBufferPositive(&pad, 1);
                    unsigned int rpr = pad.Buttons & ~prev; prev = pad.Buttons;
                    if (rpr & PSP_CTRL_CIRCLE) break;
                    if (rpr & PSP_CTRL_CROSS) { if (export_result_csv(&cur, avg_fps, low1, low01, stut) == 0) snprintf(msg, sizeof(msg), "Exported ms0:/3DMARK_RESULT.CSV!"); }
                    if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (rpr & PSP_CTRL_RTRIGGER)) {
                        if (gu_core_save_bmp_screenshot("ms0:/PICTURE/3DMARK_001.BMP") == 0) { snprintf(msg, sizeof(msg), "Saved to ms0:/PICTURE/3DMARK_001.BMP!"); flash = 3; }
                    }

                    scePowerTick(PSP_POWER_TICK_ALL); sceGuStart(GU_DIRECT, (void *)(0x40000000u | (unsigned int)g_gu_list));
                    if (flash > 0) { sceGuClearColor(0xFFFFFFFFu); sceGuClear(GU_COLOR_BUFFER_BIT); flash--; }
                    else {
                        gu_core_draw_carbon_bg();
                        gu_core_draw_panel(10, 8, 156, 72, acc, COL565_WHITE);
                        gu_core_draw_text(18, 14, COL565_WHITE, 1, suite == 0 ? "FIRE STRIKE" : "TIME SPY");
                        char s_tot[16]; snprintf(s_tot, sizeof(s_tot), "%d", total_score);
                        gu_core_draw_text(18, 30, COL565_WHITE, 3, s_tot);
                        if (stress_mode) {
                            char st_b[32]; snprintf(st_b, sizeof(st_b), "STAB: %.1f%% %s", stability_pct, stability_pct >= 97.0f ? "PASS" : "FAIL");
                            gu_core_draw_text(18, 64, stability_pct >= 97.0f ? COL565_GREEN : COL565_RED, 1, st_b);
                        } else { gu_core_draw_text(18, 64, cur.valid ? COL565_GREEN : COL565_YELLOW, 1, cur.valid ? "VALID RESULT" : "CUSTOM / MOD"); }

                        gu_core_draw_panel(174, 8, 296, 72, COL565_PANEL, COL565_BORDER);
                        char r1[48], r2[48], r3[48], r4[48];
                        snprintf(r1, sizeof(r1), "GFX: %d (GT1:%.1f GT2:%.1f)", gfx_score, fps_gt1, fps_gt2);
                        snprintf(r2, sizeof(r2), "CPU: %d (%.1f FPS) CMB:%d", cpu_score, fps_cpu, comb_score);
                        snprintf(r3, sizeof(r3), "Avg:%.1f | 1%%Low:%.1f | 0.1%%:%.1f", avg_fps, low1, low01);
                        snprintf(r4, sizeof(r4), "Stutter: %.1f%% | %s", stut, cur.console);
                        gu_core_draw_text(182, 14, acc, 1, r1); gu_core_draw_text(182, 28, COL565_WHITE, 1, r2);
                        gu_core_draw_text(182, 44, COL565_YELLOW, 1, r3); gu_core_draw_text(182, 58, COL565_GRAY, 1, r4);

                        gu_core_draw_panel(10, 86, 460, 84, COL565_PANEL, COL565_BORDER);
                        int max_ref = 1100; if (total_score > max_ref) max_ref = total_score; if (pb_score > max_ref) max_ref = pb_score;
                        draw_bar_row(92,  "YOUR SCORE",            total_score, max_ref, acc);
                        draw_bar_row(106, "PERSONAL BEST",         pb_score,    max_ref, COL565_GREEN);
                        draw_bar_row(120, "PSP-1001 Stock 222MHz", 3400,         max_ref, COL565_GRAY);
                        draw_bar_row(134, "PSP-1001 MaxOC 333MHz", 5100,        max_ref, COL565_WHITE);
                        draw_bar_row(148, "PSP-2000/3000 Slim",    5450,        max_ref, COL565_YELLOW);

                        gu_core_draw_panel(10, 176, 460, 66, COL565_PANEL, COL565_BORDER);
                        gu_core_draw_text(18, 180, COL565_GRAY, 1, "FRAMETIME TELEMETRY (MS)");
                        if (g_ft_count > 2) {
                            typedef struct { short u, v; unsigned short col; short x, y, z; } PlotVtx;
                            int pts = 220; PlotVtx *pv = (PlotVtx *)sceGuGetMemory(pts * sizeof(PlotVtx));
                            if (pv) {
                                sceGuDisable(GU_TEXTURE_2D);
                                for (int k = 0; k < pts; ++k) {
                                    int idx = (k * g_ft_count) / pts;
                                    int py = 236 - (int)(g_frametimes[idx] * 4.2f);
                                    if (py < 190) py = 190;
                                    if (py > 238) py = 238;
                                    pv[k] = (PlotVtx){ 0, 0, acc, (short)(18 + k * 2), (short)py, 0 };
                                }
                                sceGuDrawArray(GU_LINE_STRIP, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, pts, 0, pv);
                                sceGuEnable(GU_TEXTURE_2D);
                            }
                        }
                        gu_core_draw_panel(10, 246, 460, 20, COL565_PANEL, acc);
                        gu_core_draw_text(18, 252, COL565_WHITE, 1, msg);
                    }
                    sceGuFinish(); sceGuSync(0, 0); gu_core_swap_buffers(); sceKernelDelayThread(200);
                }
            }
        }
    }
    /* Audio beendet */ gu_core_term(); sceKernelExitGame(); return 0;
}
