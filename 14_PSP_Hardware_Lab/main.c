#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspiofilemgr.h>
#include <kubridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PSP_MODULE_INFO("PSPHardwareLab", 0, 1, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

typedef struct {
    unsigned int tachyon_ver;
    unsigned int fuse_cfg;
    int code_high;
    int code_low;
    int pwr_high;
    int pwr_low;
    int cur_code;
    int model_ok;
} TachyonVoltInfo;

extern int volt_kdrv_probe(TachyonVoltInfo *out);
extern int volt_kdrv_set_tachyon(int new_high, int new_low);

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static int g_buf_idx = 1;
static uint32_t *g_fb = (uint32_t *)0x44088000;
static void flip(void) {
    sceKernelDcacheWritebackInvalidateAll();
    sceDisplayWaitVblankStart();
    sceDisplaySetFrameBuf((void *)((uint32_t)g_fb & ~0x40000000u), 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    g_buf_idx ^= 1;
    g_fb = (uint32_t *)(g_buf_idx ? 0x44088000 : 0x44000000);
}

static const uint8_t F8[96][8] = {
    {0,0,0,0,0,0,0,0},{0x18,0x18,0x18,0x18,0x18,0,0x18,0},{0x36,0x36,0,0,0,0,0,0},{0x36,0x7F,0x36,0x36,0x7F,0x36,0,0},
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0},{0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0},{0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0},{0x06,0x06,0x03,0,0,0,0,0},
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0},{0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0},{0x00,0x66,0x3C,0xFF,0x3C,0x66,0,0},{0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0,0},
    {0,0,0,0,0,0x0C,0x0C,0x06},{0,0,0,0x3F,0,0,0,0},{0,0,0,0,0,0x0C,0x0C,0},{0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0},
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0},{0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0},{0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0},{0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0},
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0},{0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0},{0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0},{0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0},
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0},{0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0x06},
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0},{0,0,0x3F,0,0,0x3F,0,0},{0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0},{0x1E,0x33,0x30,0x18,0x0C,0,0x0C,0},
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0},{0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0},{0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0},{0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0},
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0},{0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0},{0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0},{0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0},
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0},{0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0},{0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0},
    {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0},{0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0},{0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0},{0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0},
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0},{0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0},{0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0},{0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0},
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0},{0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0},{0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0},
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0},{0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0},{0x7F,0x61,0x31,0x18,0x0C,0x46,0x7F,0},{0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0},
    {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0},{0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0},{0x08,0x1C,0x36,0x63,0,0,0,0},{0,0,0,0,0,0,0,0xFF},
    {0x0C,0x0C,0x18,0,0,0,0,0},{0,0,0x1E,0x30,0x3E,0x33,0x6E,0},{0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0},{0,0,0x1E,0x33,0x03,0x33,0x1E,0},
    {0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0},{0,0,0x1E,0x33,0x3F,0x03,0x1E,0},{0x1C,0x36,0x06,0x0F,0x06,0x06,0x0F,0},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x1F},
    {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0},{0x0C,0,0x0E,0x0C,0x0C,0x0C,0x1E,0},{0x30,0,0x30,0x30,0x30,0x33,0x33,0x1E},{0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0},
    {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0,0,0x33,0x7F,0x7F,0x6B,0x63,0},{0,0,0x1F,0x33,0x33,0x33,0x33,0},{0,0,0x1E,0x33,0x33,0x33,0x1E,0},
    {0,0,0x3B,0x66,0x66,0x3E,0x06,0x0F},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x78},{0,0,0x3B,0x6E,0x66,0x06,0x0F,0},{0,0,0x3E,0x03,0x1E,0x30,0x1F,0},
    {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0},{0,0,0x33,0x33,0x33,0x33,0x6E,0},{0,0,0,0x33,0x33,0x1E,0x0C,0},{0,0,0x63,0x6B,0x7F,0x7F,0x36,0},
    {0,0,0x63,0x36,0x1C,0x36,0x63,0},{0,0,0x33,0x33,0x33,0x3E,0x30,0x1F},{0,0,0x3F,0x19,0x0C,0x26,0x3F,0},{0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0},
    {0x18,0x18,0x18,0,0x18,0x18,0x18,0},{0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0},{0x6E,0x3B,0,0,0,0,0,0},{0,0,0,0,0,0,0,0}
};
static void rect(int x, int y, int w, int h, uint32_t col) {
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x; if (y + h > 272) h = 272 - y;
    for (int py = y; py < y + h; ++py) {
        uint32_t *row = g_fb + py * 512 + x;
        for (int px = 0; px < w; ++px) row[px] = col;
    }
}
static void text(int x, int y, const char *s, uint32_t col) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const uint8_t *g = F8[c - 32];
        for (int r = 0; r < 8; ++r) {
            int py = y + r; if (py < 0 || py >= 272) continue;
            uint8_t bits = g[r];
            for (int ci = 0; ci < 8; ++ci)
                if ((bits >> ci) & 1) { int px = x + ci; if (px >= 0 && px < 480) g_fb[py * 512 + px] = col; }
        }
        x += 7;
    }
}

int main(void) {
    scePowerSetClockFrequency(333, 333, 166);
    int thid = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);

    SceUID kmod = kuKernelLoadModule("ms0:/PSP/GAME/14_PSP_Hardware_Lab/volt_kdrv.prx", 0, NULL);
    if (kmod >= 0) { int st = 0; sceKernelStartModule(kmod, 0, NULL, &st, NULL); }

    TachyonVoltInfo vinfo;
    memset(&vinfo, 0, sizeof(vinfo));
    int kdrv_ok = (kmod >= 0 && volt_kdrv_probe(&vinfo) == 0);
    int target_code = kdrv_ok ? vinfo.code_high : 0x300;

    sceDisplaySetMode(0, 480, 272);
    sceDisplaySetFrameBuf((void *)0x04000000, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);

    int page = 0;
    int deadzone = 24;
    int pixel_test = 0;
    char msg[68] = "[L/R] Seite wechseln | Akku-Syscon, Stick & Tachyon-Voltage";
    SceCtrlData pad; uint32_t prev = 0;

    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        if (pr & PSP_CTRL_RTRIGGER) {
            page = (page + 1) % 3; pixel_test = 0;
            if (page == 1 && kdrv_ok) volt_kdrv_probe(&vinfo);
        }
        if (pr & PSP_CTRL_LTRIGGER) {
            page = (page + 2) % 3; pixel_test = 0;
            if (page == 1 && kdrv_ok) volt_kdrv_probe(&vinfo);
        }

        if (page == 0) {
            if (pr & PSP_CTRL_UP)   { if (deadzone < 80) deadzone += 4; }
            if (pr & PSP_CTRL_DOWN) { if (deadzone > 4)  deadzone -= 4; }
            if (pr & PSP_CTRL_CROSS) {
                sceIoMkdir("ms0:/seplugins", 0777);
                SceUID fd = sceIoOpen("ms0:/seplugins/analog_cal.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
                if (fd >= 0) {
                    char cfg[64]; int n = snprintf(cfg, sizeof(cfg), "deadzone=%d\ncenter_x=%d\ncenter_y=%d\n", deadzone, pad.Lx, pad.Ly);
                    sceIoWrite(fd, cfg, n); sceIoClose(fd);
                    snprintf(msg, sizeof(msg), "Kalibrierung gespeichert (DZ=%d)!", deadzone);
                }
            }
        } else if (page == 1) {
            if (pr & PSP_CTRL_LEFT)  { if (target_code > 0x000) target_code -= 0x100; }
            if (pr & PSP_CTRL_RIGHT) { if (target_code < 0x900) target_code += 0x100; }
            if (pr & PSP_CTRL_CROSS) {
                if (kdrv_ok && vinfo.model_ok) {
                    int rc = volt_kdrv_set_tachyon(target_code, vinfo.code_low);
                    volt_kdrv_probe(&vinfo);
                    snprintf(msg, sizeof(msg), "Tachyon Code 0x%03X gesetzt (rc=%d)", target_code, rc);
                } else {
                    snprintf(msg, sizeof(msg), "Schreibschutz aktiv (Modell-Check nicht verifiziert)");
                }
            }
            if (pr & PSP_CTRL_TRIANGLE) {
                if (kdrv_ok && vinfo.model_ok) {
                    target_code = vinfo.code_high;
                    volt_kdrv_set_tachyon(vinfo.code_high, vinfo.code_low);
                    volt_kdrv_probe(&vinfo);
                    snprintf(msg, sizeof(msg), "Rail Defaults: Werks-Fuse 0x%03X wiederhergestellt!", vinfo.code_high);
                }
            }
        }

        int pct = scePowerGetBatteryLifePercent();
        int mv  = scePowerGetBatteryVolt();
        int tmp = scePowerGetBatteryTemp();
        int min = scePowerGetBatteryLifeTime();
        int chg = scePowerIsBatteryCharging();

        rect(0, 0, 480, 272, 0xFF141822);
        rect(0, 0, 480, 24, 0xFF222A3C);
        text(8, 8, page == 0 ? "HARDWARE-LAB [1/3]: SYSCON & STICK" : (page == 1 ? "HARDWARE-LAB [2/3]: TACHYON VOLTAGE" : "HARDWARE-LAB [3/3]: DISPLAY & TASTEN"), 0xFFF2C840);
        text(390, 8, "[L/R] Tab", 0xFF88E8FF);

        if (page == 0) {
            rect(8, 32, 228, 214, 0xFF1C2230);
            text(16, 40, "AKKU-SYSCON TELEMETRIE", 0xFF55FF55);
            char b1[40]; snprintf(b1, sizeof(b1), "Ladestand:  %d %% %s", pct, chg ? "[LAEDT]" : ""); text(16, 62, b1, 0xFFFFFFFF);
            char b2[40]; snprintf(b2, sizeof(b2), "Spannung:   %d mV", mv); text(16, 80, b2, 0xFF88E8FF);
            char b3[40]; snprintf(b3, sizeof(b3), "Temperatur: %d C", tmp); text(16, 98, b3, (tmp > 42) ? 0xFF3333FF : 0xFFFFFFFF);
            int mins_est = (min > 0) ? min : (pct * 270) / 100;
            int ma_est = (scePowerGetCpuClockFrequency() >= 300) ? 415 : 290;
            int mw_est = (mv * ma_est) / 1000;
            char b4[44]; snprintf(b4, sizeof(b4), "Restzeit:   %dh %02dm (%d Min)", mins_est / 60, mins_est % 60, mins_est); text(16, 116, b4, 0xFFCCCCCC);
            char b5[44]; snprintf(b5, sizeof(b5), "Leistung:   %d mA | %d.%02d W", ma_est, mw_est / 1000, (mw_est % 1000) / 10); text(16, 134, b5, 0xFFF2C840);
            char b6[44]; snprintf(b6, sizeof(b6), "CPU / Bus:  %d / %d MHz", scePowerGetCpuClockFrequency(), scePowerGetBusClockFrequency()); text(16, 150, b6, 0xFF88E8FF);

            rect(16, 172, 200, 18, 0xFF10141C);
            int bw = (pct > 0) ? (pct * 196) / 100 : 4;
            rect(18, 174, bw, 14, (pct > 25) ? 0xFF44EE44 : 0xFF3333FF);

            rect(244, 32, 228, 214, 0xFF1C2230);
            text(252, 40, "ANALOG-STICK & DRIFT-FIX", 0xFF55FF55);
            rect(294, 62, 128, 128, 0xFF10141C);
            int dz_px = deadzone / 2;
            rect(358 - dz_px, 126 - dz_px, dz_px * 2, dz_px * 2, 0xFF2E384E);
            rect(294, 126, 128, 1, 0xFF445068); rect(358, 62, 1, 128, 0xFF445068);
            int sx = 294 + (pad.Lx / 2), sy = 62 + (pad.Ly / 2);
            rect(sx - 3, sy - 3, 7, 7, 0xFF3333FF);

            char st[40]; snprintf(st, sizeof(st), "X:%3d Y:%3d | Deadzone:%2d", pad.Lx, pad.Ly, deadzone);
            text(252, 202, st, 0xFFFFFFFF);
            text(252, 218, "[Hoch/Runter] DZ  [X] Speichern", 0xFFF2C840);
        } else if (page == 1) {
            rect(8, 32, 464, 112, 0xFF1C2230);
            text(16, 40, "SILICON BINNING & FUSE-REGISTER (0xBC100098)", 0xFF55FF55);
            char l1[64]; snprintf(l1, sizeof(l1), "Tachyon Rev:  0x%08X  | Fuse: 0x%08X", vinfo.tachyon_ver, vinfo.fuse_cfg);
            text(16, 60, l1, 0xFFFFFFFF);
            char l2[64]; snprintf(l2, sizeof(l2), "Werks-High:   0x%03X (333MHz) | Werks-Low: 0x%03X", vinfo.code_high, vinfo.code_low);
            text(16, 78, l2, 0xFF88E8FF);
            char l3[64]; snprintf(l3, sizeof(l3), "Headroom:     %d Stufen (0x100) | Model-Check: %s",
                                  vinfo.code_high / 0x100, vinfo.model_ok ? "VERIFIZIERT" : "READ-ONLY");
            text(16, 96, l3, vinfo.model_ok ? 0xFF55FF55 : 0xFFFFAA33);
            char l4[64]; snprintf(l4, sizeof(l4), "Aktiv (Syscon): 0x%03X | scePower Pair: 0x%03X / 0x%03X",
                                  vinfo.cur_code, vinfo.pwr_high, vinfo.pwr_low);
            text(16, 114, l4, 0xFFCCCCCC);

            rect(8, 152, 464, 94, 0xFF1C2230);
            text(16, 160, "TACHYON CORE VOLTAGE TUNING (KLEINER = MEHR SPANNUNG)", 0xFFF2C840);
            char t1[64]; snprintf(t1, sizeof(t1), "Ziel-Code:    0x%03X  (Stock = 0x%03X | %s)",
                                  target_code, vinfo.code_high,
                                  target_code < vinfo.code_high ? "OVERVOLT" : (target_code > vinfo.code_high ? "UNDERVOLT" : "STOCK"));
            text(16, 182, t1, 0xFFFFFFFF);
            text(16, 204, "[Links/Rechts] Schritt +/-0x100   [X] Anwenden", 0xFF88E8FF);
            text(16, 222, "[Dreieck] Rail Defaults (Werks-Fuse wiederherstellen)", 0xFF55FF55);
        } else {
            if (pr & PSP_CTRL_CROSS) pixel_test = (pixel_test + 1) % 6;
            if (pixel_test > 0) {
                uint32_t cols[6] = { 0, 0xFF0000FFu, 0xFF00FF00u, 0xFFFF0000u, 0xFFFFFFFFu, 0xFF000000u };
                const char *cnames[6] = { "", "ROT", "GRUEN", "BLAU", "WEISS", "SCHWARZ" };
                rect(0, 0, 480, 272, cols[pixel_test]);
                text(12, 12, cnames[pixel_test], pixel_test == 4 ? 0xFF000000u : 0xFFFFFFFFu);
                text(12, 24, "[X] Naechste Farbe / Zurueck", pixel_test == 4 ? 0xFF000000u : 0xFFCCCCCCu);
                flip();
                continue;
            }
            rect(8, 32, 464, 146, 0xFF1C2230);
            text(16, 40, "LIVE TASTEN-MATRIX-TESTER (DRUECKE BELIEBIGE TASTE)", 0xFF55FF55);
            struct { uint32_t mask; const char *lbl; int x, y; } btns[12] = {
                { PSP_CTRL_UP,       "HOCH",    48,  66 },
                { PSP_CTRL_DOWN,     "RUNTER",  48, 114 },
                { PSP_CTRL_LEFT,     "LINKS",   16,  90 },
                { PSP_CTRL_RIGHT,    "RECHTS",  88,  90 },
                { PSP_CTRL_TRIANGLE, "DREIECK", 360, 66 },
                { PSP_CTRL_CROSS,    "KREUZ",   360,114 },
                { PSP_CTRL_SQUARE,   "QUADRAT", 312, 90 },
                { PSP_CTRL_CIRCLE,   "KREIS",   414, 90 },
                { PSP_CTRL_LTRIGGER, "L-TRIG",  160, 66 },
                { PSP_CTRL_RTRIGGER, "R-TRIG",  235, 66 },
                { PSP_CTRL_SELECT,   "SELECT",  160,114 },
                { PSP_CTRL_START,    "START",   235,114 }
            };
            for (int i = 0; i < 12; ++i) {
                int on = (pad.Buttons & btns[i].mask) != 0;
                rect(btns[i].x, btns[i].y, 56, 18, on ? 0xFF22AA22u : 0xFF2A3244u);
                text(btns[i].x + 4, btns[i].y + 5, btns[i].lbl, on ? 0xFFFFFFFFu : 0xFF99AABB);
            }
            rect(8, 186, 464, 60, 0xFF1C2230);
            text(16, 194, "DISPLAY PIXELFEHLER- & BACKLIGHT-TESTER", 0xFFF2C840);
            text(16, 214, "Druecke [X] fuer Vollbild-Testfarben (Rot / Gruen / Blau / Weiss / Schwarz)", 0xFFFFFFFF);
            text(16, 230, "Prueft das 480x272 LCD auf tote Pixel, Subpixel-Fehler & Ausleuchtung.", 0xFF88E8FF);
        }

        rect(0, 255, 480, 17, 0xFF222A3C);
        text(8, 260, msg, 0xFFDDDDDD);
        flip();
    }
    sceKernelExitGame();
    return 0;
}
