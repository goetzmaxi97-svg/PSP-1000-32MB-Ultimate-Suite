#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include "render_3dmark.h"

PSP_MODULE_INFO("PSP_3DMark_2026", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

static unsigned int __attribute__((aligned(16))) dlist[65536];

static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

static void setup_gu(void) {
    sceGuInit(); sceGuStart(GU_DIRECT, dlist);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, 512);
    sceGuDispBuffer(480, 272, (void *)(512 * 272 * 4), 512);
    sceGuDepthBuffer((void *)(512 * 272 * 8), 512);
    sceGuOffset(2048 - 240, 2048 - 136); sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0); sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST); sceGuDepthFunc(GU_GEQUAL); sceGuEnable(GU_DEPTH_TEST);
    sceGuShadeModel(GU_SMOOTH); sceGuEnable(GU_DITHER);
    sceGuFinish(); sceGuSync(0, 0);
    sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);
}

static void draw_box_card(int x0, int y0, int x1, int y1, unsigned int border) {
    unsigned int *vram = (unsigned int *)0x44000000u;
    for (int y = 0; y < 272; ++y)
        for (int x = 0; x < 480; ++x) vram[y * 512 + x] = 0xFF0B1324u;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) vram[y * 512 + x] = (y == y0 || y == y1 - 1 || x == x0 || x == x1 - 1) ? border : 0xFF131C31u;
}

static void draw_hud(const char *name, int pct, float fps, int mhz, int ge_on) {
    unsigned int *vram = (unsigned int *)0x44000000u;
    for (int y = 4; y < 23; ++y)
        for (int x = 8; x < 472; ++x) vram[y * 512 + x] = (y == 4 || y == 22 || x == 8 || x == 471) ? 0xFF38BDF8u : 0xFF0B1324u;
    int bar = (pct * 110) / 100;
    for (int y = 9; y < 17; ++y)
        for (int x = 354; x < 354 + bar; ++x) vram[y * 512 + x] = 0xFF34D399u;
    pspDebugScreenSetBackColor(0xFF0B1324u); pspDebugScreenSetTextColor(0xFF38BDF8u); pspDebugScreenSetXY(2, 1);
    pspDebugScreenPrintf("%-26s | %.1f FPS | %dMHz | %s", name, fps, mhz, ge_on ? "GE-TURBO" : "SONY-GE");
}

static int load_prev_score(void) {
    SceUID fd = sceIoOpen("ms0:/PSP_3DMark_Last.bin", PSP_O_RDONLY, 0);
    if (fd < 0) return 0;
    int val = 0; sceIoRead(fd, &val, sizeof(val)); sceIoClose(fd); return val;
}

static void save_scores(int total, int gfx, int phys, const float *f, int mhz, int ge_on) {
    SceUID bfd = sceIoOpen("ms0:/PSP_3DMark_Last.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (bfd >= 0) { sceIoWrite(bfd, &total, sizeof(total)); sceIoClose(bfd); }
    SceUID fd = sceIoOpen("ms0:/PSP_3DMark_Score.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        char buf[640];
        int n = snprintf(buf, sizeof(buf),
            "=== PSP-MARK 2026 REPORT ===\r\nGesamt: %d Pkt | Graphics: %d | Physics: %d\r\n"
            "FS-GT1: %.1f | FS-GT2: %.1f | TS-GT1: %.1f | TS-GT2: %.1f | PHYS: %.1f FPS (%dMHz, %s)\r\n",
            total, gfx, phys, f[0], f[1], f[2], f[3], f[4], mhz, ge_on ? "GE-TURBO" : "SONY-GE");
        sceIoWrite(fd, buf, n); sceIoClose(fd);
    }
}

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);

    generate_3dmark_textures(); build_meshes(); setup_gu();
    pspDebugScreenInit(); pspDebugScreenSetOffset(0);

    SceCtrlData pad; unsigned int prev = 0;
    while (1) {
        int cpu_mhz = scePowerGetCpuClockFrequency();
        int ge_turbo = (*(volatile unsigned int *)0x00013FF0u == 0x36324547u) ? 1 : 0;
        int prev_total = load_prev_score();

        int go = 0;
        while (!go) {
            sceCtrlReadBufferPositive(&pad, 1);
            unsigned int pr = pad.Buttons & ~prev; prev = pad.Buttons;
            if (pr & PSP_CTRL_CROSS)  go = 1;
            if (pr & PSP_CTRL_CIRCLE) { sceGuTerm(); sceKernelExitGame(); return 0; }

            draw_box_card(20, 20, 460, 252, 0xFF38BDF8u);
            pspDebugScreenSetBackColor(0xFF131C31u); pspDebugScreenSetTextColor(0xFF38BDF8u);
            pspDebugScreenSetXY(4, 3);  pspDebugScreenPrintf("PSP-MARK 2026 // FIRE STRIKE & TIME SPY SUITE");
            pspDebugScreenSetTextColor(0xFFF8FAFCu);
            pspDebugScreenSetXY(4, 6);  pspDebugScreenPrintf("1. Fire Strike GT1 : Magma-Schmiede & Saeulenhalle");
            pspDebugScreenSetXY(4, 8);  pspDebugScreenPrintf("2. Fire Strike GT2 : Funken-Reaktor & Additiv-Glow");
            pspDebugScreenSetXY(4, 10); pspDebugScreenPrintf("3. Time Spy GT1    : Sci-Fi Museum & Reflexionsboden");
            pspDebugScreenSetXY(4, 12); pspDebugScreenPrintf("4. Time Spy GT2    : Doppel-Hologramm & Fillrate-Pass");
            pspDebugScreenSetXY(4, 14); pspDebugScreenPrintf("5. Physics VFPU    : 512 3D-Koerper & Matrix-Kollision");
            pspDebugScreenSetTextColor(0xFF34D399u);
            pspDebugScreenSetXY(4, 17); pspDebugScreenPrintf("Hardware: %d MHz CPU | GE: %s | Vorlauf: %d Pkt", cpu_mhz, ge_turbo ? "GE TURBO 2026" : "SONY GE", prev_total);
            pspDebugScreenSetTextColor(0xFFF8B48Au);
            pspDebugScreenSetXY(4, 20); pspDebugScreenPrintf("[X] 5-Stage Benchmark starten    [O] Beenden");
            sceKernelDcacheWritebackInvalidateAll(); sceDisplayWaitVblankStart();
        }

        float stage_fps[5] = { 0 };
        const char *names[5] = { "1/5 FIRE STRIKE GT1", "2/5 FIRE STRIKE GT2", "3/5 TIME SPY GT1", "4/5 TIME SPY GT2", "5/5 PHYSICS VFPU" };
        u32 tick_res = sceRtcGetTickResolution();

        for (int st = 0; st  0.05f) ? ((float)frames / el) : 60.0f, cpu_mhz, ge_turbo);
            }
            stage_fps[st] = (el > 0.1f) ? ((float)frames / el) : 0.0f;
        }

        int gfx = (int)((stage_fps[0] + stage_fps[1]) * 26.0f + (stage_fps[2] + stage_fps[3]) * 38.0f);
        int phys = (int)(stage_fps[4] * 68.0f);
        int total = (int)(gfx * 0.75f + phys * 0.25f);
        int delta = (prev_total > 0) ? (total - prev_total) : 0;
        save_scores(total, gfx, phys, stage_fps, cpu_mhz, ge_turbo);

        int show = 1;
        while (show) {
            sceCtrlReadBufferPositive(&pad, 1);
            unsigned int pr = pad.Buttons & ~prev; prev = pad.Buttons;
            if (pr & PSP_CTRL_CROSS)  show = 0;
            if (pr & PSP_CTRL_CIRCLE) { sceGuTerm(); sceKernelExitGame(); return 0; }

            draw_box_card(20, 18, 460, 254, 0xFF34D399u);
            pspDebugScreenSetBackColor(0xFF131C31u); pspDebugScreenSetTextColor(0xFF34D399u);
            pspDebugScreenSetXY(4, 3);  pspDebugScreenPrintf("PSP-MARK 2026 // ERGEBNIS & VORHER/NACHHER-VERGLEICH");
            pspDebugScreenSetTextColor(0xFFF8B48Au);
            pspDebugScreenSetXY(4, 6);  pspDebugScreenPrintf("GESAMT-SCORE  : %d PUNKTE  (Delta: %+d vs. Vorlauf)", total, delta);
            pspDebugScreenSetTextColor(0xFF38BDF8u);
            pspDebugScreenSetXY(4, 9);  pspDebugScreenPrintf("Graphics Score: %d", gfx);
            pspDebugScreenSetXY(4, 11); pspDebugScreenPrintf("  Fire Strike : GT1 %.1f FPS  |  GT2 %.1f FPS", stage_fps[0], stage_fps[1]);
            pspDebugScreenSetXY(4, 12); pspDebugScreenPrintf("  Time Spy    : GT1 %.1f FPS  |  GT2 %.1f FPS", stage_fps[2], stage_fps[3]);
            pspDebugScreenSetTextColor(0xFF34D399u);
            pspDebugScreenSetXY(4, 14); pspDebugScreenPrintf("Physics VFPU  : %d  (512 Bodies: %.1f FPS)", phys, stage_fps[4]);
            pspDebugScreenSetTextColor(0xFFCBD5E1u);
            pspDebugScreenSetXY(4, 17); pspDebugScreenPrintf("Setup: %d MHz CPU | GE: %s | Log: ms0:/PSP_3DMark_Score.txt", cpu_mhz, ge_turbo ? "GE TURBO 2026" : "SONY GE");
            pspDebugScreenSetTextColor(0xFFF8FAFCu);
            pspDebugScreenSetXY(4, 21); pspDebugScreenPrintf("[X] Erneut messen    [O] Beenden");
            sceKernelDcacheWritebackInvalidateAll(); sceDisplayWaitVblankStart();
        }
    }
}
