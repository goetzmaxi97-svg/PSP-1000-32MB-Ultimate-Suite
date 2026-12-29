#ifndef LCD_CAL_H
#define LCD_CAL_H

#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <systemctrl.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char magic[4]; /* "CL26" */
    u8 mode;       /* 0=Aus, 1=Custom/Lebendig, 2=Kino, 3=Nacht */
    u8 led_pulse;
    s8 r_gain;     /* -20 .. +20 */
    s8 g_gain;     /* -20 .. +20 */
    s8 b_gain;     /* -20 .. +20 */
    u8 contrast;   /* 0 .. 20 */
    u8 ghost_lift; /* 0 .. 8 */
    u8 reserved;
} LcdCalCfg;

static u32 cal_clamp(int v) {
    return (v < 0) ? 0 : (v > 255 ? 255 : (u32)v);
}

static void apply_cal_gamma(const LcdCalCfg *c) {
    int (*fn)(int, u32 *, u32 *, u32 *) = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay_driver", 0x40F1469C);
    if (!fn) fn = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay", 0x40F1469C);
    if (!fn) return;
    static u32 rt[32], gt[32], bt[32];
    for (int i = 0; i < 32; ++i) {
        int base = i * 8 + (i >> 2);
        if (i < 3 && c->ghost_lift > 0) base += ((3 - i) * c->ghost_lift) / 3;
        int x = i - 16;
        int sc = (x * (16 - (x < 0 ? -x : x))) >> 4;
        int m = base + ((sc * c->contrast) >> 3);
        rt[i] = cal_clamp(m + (c->r_gain * i) / 31);
        gt[i] = cal_clamp(m + (c->g_gain * i) / 31);
        bt[i] = cal_clamp(m + (c->b_gain * i) / 31);
    }
    fn(1, rt, gt, bt);
}

static void draw_test_pattern(void) {
    u32 *vram = (u32 *)0x44000000;
    /* 1. 32-stufiger Graustufen-Keil (y = 148..178) */
    for (int s = 0; s < 32; ++s) {
        u32 g = (u32)(s * 8 + (s >> 2));
        u32 col = 0xFF000000 | (g << 16) | (g << 8) | g;
        int x0 = 16 + s * 14;
        for (int y = 148; y < 178; ++y)
            for (int x = x0; x < x0 + 14; ++x) vram[y * 512 + x] = col;
    }
    /* 2. RGB + Reines Weiss Farbbalken (y = 184..214) */
    u32 bars[4] = { 0xFF0000FF, 0xFF00FF00, 0xFFFF0000, 0xFFFFFFFF };
    for (int b = 0; b < 4; ++b) {
        int x0 = 16 + b * 112;
        for (int y = 184; y < 214; ++y)
            for (int x = x0; x < x0 + 110; ++x) vram[y * 512 + x] = bars[b];
    }
    /* 3. 1-Pixel Subpixel-Schaerfegitter (y = 220..242) */
    for (int y = 220; y < 242; ++y) {
        for (int x = 16; x < 464; ++x) {
            vram[y * 512 + x] = ((x ^ y) & 1) ? 0xFFFFFFFF : 0xFF101010;
        }
    }
}

static void open_lcd_calibrator(void) {
    LcdCalCfg cfg = { {'C','L','2','6'}, 1, 1, 0, 3, 8, 13, 4, 1 };
    SceUID fd = sceIoOpen("ms0:/seplugins/color_led.cfg", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        LcdCalCfg tmp;
        if (sceIoRead(fd, &tmp, sizeof(LcdCalCfg)) == sizeof(LcdCalCfg) && memcmp(tmp.magic, "CL26", 4) == 0) cfg = tmp;
        sceIoClose(fd);
    }
    cfg.mode = 1;
    apply_cal_gamma(&cfg);
    pspDebugScreenClear();

    int row_sel = 0;
    char status[68] = "Kalibriere Weißpunkt & Kontrast live am Testbild unten";
    SceCtrlData pad; u32 prev = 0;

    while (1) {
        pspDebugScreenSetXY(0, 0);
        pspDebugScreenPrintf("====================================================================\n");
        pspDebugScreenPrintf("  SHARP-TFT LCD-KALIBRATOR (Weissabgleich, Kontrast & Anti-Ghost)\n");
        pspDebugScreenPrintf("====================================================================\n");
        pspDebugScreenPrintf("  %s Rot-Gain (R)        : %+3d   (links/rechts)\n", (row_sel==0)?">>":"  ", cfg.r_gain);
        pspDebugScreenPrintf("  %s Gruen-Gain (G)      : %+3d   (links/rechts)\n", (row_sel==1)?">>":"  ", cfg.g_gain);
        pspDebugScreenPrintf("  %s Blau-Gain (B)       : %+3d   (links/rechts)\n", (row_sel==2)?">>":"  ", cfg.b_gain);
        pspDebugScreenPrintf("  %s Kontrast-Boost      :  %2d   (0..20)\n",       (row_sel==3)?">>":"  ", cfg.contrast);
        pspDebugScreenPrintf("  %s Anti-Ghosting-Lift  :  %2d   (0..8, gegen Schlieren)\n", (row_sel==4)?">>":"  ", cfg.ghost_lift);
        pspDebugScreenPrintf("--------------------------------------------------------------------\n");
        pspDebugScreenPrintf("  [X] Dauerhaft speichern | [/\\] Pure-White Preset | [O] Zurueck\n");
        pspDebugScreenPrintf("  > %-64.64s\n", status);

        draw_test_pattern();

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_CIRCLE) break;
        if (pr & PSP_CTRL_UP)   row_sel = (row_sel + 4) % 5;
        if (pr & PSP_CTRL_DOWN) row_sel = (row_sel + 1) % 5;

        int delta = (pr & PSP_CTRL_RIGHT) ? 1 : (pr & PSP_CTRL_LEFT) ? -1 : 0;
        if (delta != 0) {
            if (row_sel == 0 && cfg.r_gain + delta >= -20 && cfg.r_gain + delta <= 20) cfg.r_gain += delta;
            if (row_sel == 1 && cfg.g_gain + delta >= -20 && cfg.g_gain + delta <= 20) cfg.g_gain += delta;
            if (row_sel == 2 && cfg.b_gain + delta >= -20 && cfg.b_gain + delta <= 20) cfg.b_gain += delta;
            if (row_sel == 3 && (int)cfg.contrast + delta >= 0 && (int)cfg.contrast + delta <= 20) cfg.contrast += delta;
            if (row_sel == 4 && (int)cfg.ghost_lift + delta >= 0 && (int)cfg.ghost_lift + delta <= 8) cfg.ghost_lift += delta;
            apply_cal_gamma(&cfg);
        }
        if (pr & PSP_CTRL_TRIANGLE) {
            cfg.r_gain = 0; cfg.g_gain = 2; cfg.b_gain = 7; cfg.contrast = 9; cfg.ghost_lift = 3;
            apply_cal_gamma(&cfg);
            snprintf(status, sizeof(status), "Pure-White & Anti-Ghosting Preset geladen!");
        }
        if (pr & PSP_CTRL_CROSS) {
            sceIoMkdir("ms0:/seplugins", 0777);
            SceUID sfd = sceIoOpen("ms0:/seplugins/color_led.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
            if (sfd >= 0) {
                sceIoWrite(sfd, &cfg, sizeof(LcdCalCfg));
                sceIoClose(sfd);
                sceIoSync("ms0:", 0);
                snprintf(status, sizeof(status), "Gespeichert! Plugin uebernimmt Werte sofort.");
            }
        }
        sceDisplayWaitVblankStart();
    }
    pspDebugScreenClear();
}

#endif
