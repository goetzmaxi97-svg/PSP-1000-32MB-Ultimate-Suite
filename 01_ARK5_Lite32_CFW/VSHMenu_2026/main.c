#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <pspiofilemgr.h>
#include <psploadexec.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <vshctrl.h>
#include <kubridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PSP_MODULE_INFO("ARK_VshMenu_2026", 0, 2, 3);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);


#define SETTINGS_PATH "ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT"

static SEConfig g_se;
static int g_sel = 0;
static int g_running = 1;
static int g_usb_on = 0;
static int g_launch_idx = -1;
static int g_clk_vsh = 222;
static int g_clk_game = 333;
static u32 g_cur_btn = 0, g_btn_on = 0;

static const int k_clocks[] = { 133, 222, 333, 383, 403, 423, 443 };
#define NUM_CLOCKS 7

static int prev_clock(int cur) {
    for (int i = NUM_CLOCKS - 1; i >= 0; --i)
        if (k_clocks[i] < cur) return k_clocks[i];
    return k_clocks[NUM_CLOCKS - 1];
}

static int next_clock(int cur) {
    for (int i = 0; i < NUM_CLOCKS; ++i)
        if (k_clocks[i] > cur) return k_clocks[i];
    return k_clocks[0];
}

static void load_ark_clocks(void) {
    SceUID fd = sceIoOpen(SETTINGS_PATH, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    char buf[1024];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;
    char *line = strtok(buf, "\r\n");
    sceKernelDelayThread(250000);
    while (line) {
        char *oc = strstr(line, "overclock:");
        if (oc) {
            int val = atoi(oc + 10);
            if (val > 0) {
                if (strstr(line, "vsh"))  g_clk_vsh = val;
                if (strstr(line, "game")) g_clk_game = val;
                if (strstr(line, "always")) { g_clk_vsh = val; g_clk_game = val; }
            }
        }
        line = strtok(NULL, "\r\n");
    }
}

static void save_ark_clocks(void) {
    char kept[1024] = {0};
    SceUID fd = sceIoOpen(SETTINGS_PATH, PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        char buf[1024];
        int r = sceIoRead(fd, buf, sizeof(buf) - 1);
        sceIoClose(fd);
        if (r > 0) {
            buf[r] = 0;
            char *line = strtok(buf, "\r\n");
            while (line) {
                if (!strstr(line, "overclock:") && !strstr(line, "cpuclock:")) {
                    strncat(kept, line, sizeof(kept) - strlen(kept) - 2);
                    strcat(kept, "\n");
                }
                line = strtok(NULL, "\r\n");
            }
        }
    }
    char out[1280];
    snprintf(out, sizeof(out), "%sgame, overclock:%d, on\nvsh, overclock:%d, on\n", kept, g_clk_game, g_clk_vsh);
    fd = sceIoOpen(SETTINGS_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, out, strlen(out));
        sceIoClose(fd);
        sceIoSync("ms0:", 0);
    }
}

static int eat_key(SceCtrlData *pad, int count) {
    g_btn_on  = ~g_cur_btn & pad[0].Buttons;
    g_cur_btn = pad[0].Buttons;
    for (int i = 0; i < count; ++i) pad[i].Buttons = 0;
    return 0;
}

static const unsigned char font5x7[96][5] = {
    {0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},{36,42,127,42,18},
    {35,19,8,100,98},{54,73,85,34,80},{0,5,3,0,0},{0,28,34,65,0},{0,65,34,28,0},
    {20,8,62,8,20},{8,8,62,8,8},{0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},
    {32,16,8,4,2},{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
    {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},
    {6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},{8,20,34,65,0},{20,20,20,20,20},
    {0,65,34,20,8},{2,1,81,9,6},{50,73,121,65,62},{126,17,17,17,126},{127,73,73,73,54},
    {62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},
    {127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},
    {127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},
    {63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},{0,127,65,65,0},
    {2,4,8,16,32},{0,65,65,127,0},{4,2,1,2,4},{64,64,64,64,64},{0,1,2,4,0},
    {32,84,84,84,120},{127,72,68,68,56},{56,68,68,68,32},{56,68,68,72,127},{56,84,84,84,24},
    {8,126,9,1,2},{12,82,82,82,62},{127,8,4,4,120},{0,68,125,64,0},{32,64,68,61,0},
    {127,16,40,68,0},{0,65,127,64,0},{124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},
    {124,20,20,20,8},{8,20,20,24,124},{124,8,4,4,8},{72,84,84,84,32},{4,63,68,64,32},
    {60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},{68,40,16,40,68},{12,80,80,80,60},
    {68,100,84,76,68},{0,8,54,65,0},{0,0,127,0,0},{0,65,54,8,0},{8,4,8,16,8},{0,0,0,0,0}
};

static inline void put_px(void *vram, int bw, int pfmt, int x, int y, u32 col) {
    if (pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
        ((u32 *)vram)[y * bw + x] = col;
    } else {
        u8 r = col & 0xFF, g = (col >> 8) & 0xFF, b = (col >> 16) & 0xFF;
        u16 c16 = (pfmt == PSP_DISPLAY_PIXEL_FORMAT_565)
            ? (((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3))
            : (0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3));
        ((u16 *)vram)[y * bw + x] = c16;
    }
}

static void draw_rect(void *vram, int bw, int pfmt, int x, int y, int w, int h, u32 col) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            put_px(vram, bw, pfmt, xx, yy, col);
}

static void draw_str(void *vram, int bw, int pfmt, int x, int y, const char *s, u32 col) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const unsigned char *g = font5x7[c - 32];
        for (int col_i = 0; col_i < 5; ++col_i) {
            unsigned char bits = g[col_i];
            for (int row_i = 0; row_i < 7; ++row_i)
                if (bits & (1 << row_i)) put_px(vram, bw, pfmt, x + col_i, y + row_i, col);
        }
        x += 6;
    }
}

static int vshmenu_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sctrlSEGetConfig(&g_se);
    load_ark_clocks();
    vctrlVSHRegisterVshMenu(eat_key);

    sceKernelDelayThread(250000);
    g_btn_on = 0;
    while (g_running) {
        sceDisplayWaitVblankStart();
        void *topaddr = NULL; int bw = 512, pfmt = 3;
        sceDisplayGetFrameBuf(&topaddr, &bw, &pfmt, 0);
        if (topaddr) {
            /* 1. Sanftes Hintergrund-Dimming (50% Alpha-Blend auf XMB) */
            if (pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
                for (int yy = 0; yy < 272; ++yy) {
                    u32 *row = (u32 *)topaddr + yy * bw;
                    for (int xx = 0; xx < 480; ++xx) row[xx] = (row[xx] >> 1) & 0xFF7F7F7F;
                }
            }

            /* 2. Zentrierte Dark-Glass-Karte (px=92, py=42, pw=296, ph=196) */
            int px = 92, py = 42, pw = 296, ph = 196;
            draw_rect(topaddr, bw, pfmt, px - 2, py - 2, pw + 4, ph + 4, 0xFF0A0D14);
            draw_rect(topaddr, bw, pfmt, px, py, pw, ph, 0xFF131926);

            /* Feiner Cyan/Gold-Rahmen */
            draw_rect(topaddr, bw, pfmt, px, py, pw, 1, 0xFFE8B81E);
            draw_rect(topaddr, bw, pfmt, px, py + ph - 1, pw, 1, 0xFF334155);
            draw_rect(topaddr, bw, pfmt, px, py, 1, ph, 0xFF334155);
            draw_rect(topaddr, bw, pfmt, px + pw - 1, py, 1, ph, 0xFF334155);

            /* 3. Abgesetzte Header-Leiste + visueller Akku-Balken */
            draw_rect(topaddr, bw, pfmt, px + 1, py + 1, pw - 2, 34, 0xFF1B2436);
            draw_rect(topaddr, bw, pfmt, px + 1, py + 35, pw - 2, 1, 0xFF2B3952);

            char hdr[48], tele[56], l0[46], l1[46];
            int real_mhz = (int)sctrlHENGetSpeed();
            int bat = scePowerGetBatteryLifePercent();
            int tmp = scePowerGetBatteryTemp();
            if (bat < 0) bat = 100;
            unsigned int buf_ms[5] = {0}; void *p_ms = buf_ms;
            long free_mb = 0;
            if (sceIoDevctl("ms0:", 0x02425818, &p_ms, sizeof(p_ms), NULL, 0) >= 0)
                free_mb = (long)(((u64)buf_ms[1] * buf_ms[3] * buf_ms[4]) / (1024ULL * 1024ULL));

            snprintf(hdr, sizeof(hdr), "ARK-5 2026 VSH-MENU");
            snprintf(tele, sizeof(tele), "%d MHz | %d%% (%dC) | %ld MB frei", real_mhz, bat, tmp, free_mb);
            snprintf(l0, sizeof(l0), "XMB Takt        : < %d MHz >", g_clk_vsh);
            snprintf(l1, sizeof(l1), "Game PLL-Takt   : < %d MHz >", g_clk_game);

            draw_str(topaddr, bw, pfmt, px + 12, py + 8,  hdr,  0xFFE8B81E);
            draw_str(topaddr, bw, pfmt, px + 12, py + 21, tele, 0xFF94A3B8);

            /* Akku-Fortschrittsbalken oben rechts im Header */
            int bx = px + pw - 46, by = py + 8, bw_bar = 34, bh_bar = 8;
            u32 bcol = (bat > 40) ? 0xFF4ADE80 : (bat > 15) ? 0xFFFACC15 : 0xFFF87171;
            draw_rect(topaddr, bw, pfmt, bx, by, bw_bar, bh_bar, 0xFF0F172A);
            draw_rect(topaddr, bw, pfmt, bx + 1, by + 1, ((bw_bar - 2) * bat) / 100, bh_bar - 2, bcol);

            /* 4. Menue-Eintraege mit leuchtender Auswahl-Pille */
            const char *items[9] = {
                l0, l1,
                g_usb_on ? "USB-Verbindung  : < AN >" : "USB-Verbindung  : < AUS >",
                "Start: KI-Assistent (DE)",
                "Start: Tilefinch 2026 Browser",
                "Start: Suite-Manager 2026",
                "VSH Neustart (Restart VSH)",
                "Recovery-Menue starten",
                "Standby (Suspend)",
                "Ausschalten (Shutdown)"
            };
            for (int i = 0; i < 10; ++i) {
                int iy = py + 43 + i * 15;
                if (i == g_sel) {
                    draw_rect(topaddr, bw, pfmt, px + 8, iy - 3, pw - 16, 13, 0xFF23324D);
                    draw_rect(topaddr, bw, pfmt, px + 8, iy - 3, 3, 13, 0xFFE8B81E);
                }
                draw_str(topaddr, bw, pfmt, px + 16, iy, items[i], (i == g_sel) ? 0xFFFFFFFF : 0xFFCBD5E1);
            }

            /* 5. Dezente Fusszeile mit Tasten-Hilfe */
            draw_rect(topaddr, bw, pfmt, px + 1, py + ph - 16, pw - 2, 1, 0xFF263349);
            draw_str(topaddr, bw, pfmt, px + 14, py + ph - 11, "[X/< >] Waehlen    [O/SELECT] Schliessen", 0xFF64748B);
        }

        static u32 s_prev_vsh = 0xFFFFFFFF;
        static int s_hold_vsh = 0;
        SceCtrlData vpad;
        sceCtrlPeekBufferPositive(&vpad, 1);
        u32 pr = vpad.Buttons & ~s_prev_vsh;
        u32 nav = vpad.Buttons & (PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT);
        if (nav && vpad.Buttons == s_prev_vsh) {
            if (++s_hold_vsh > 16 && (s_hold_vsh % 5 == 0)) pr |= nav;
        } else if (!nav) {
            s_hold_vsh = 0;
        }
        s_prev_vsh = vpad.Buttons;
        if (pr & PSP_CTRL_UP)   g_sel = (g_sel + 9) % 10;
        if (pr & PSP_CTRL_DOWN) g_sel = (g_sel + 1) % 10;
        if (pr & (PSP_CTRL_SELECT | PSP_CTRL_CIRCLE)) g_running = 0;
        if (pr & PSP_CTRL_LEFT) {
            if (g_sel == 0) { g_clk_vsh = prev_clock(g_clk_vsh); sctrlHENSetSpeed(g_clk_vsh, g_clk_vsh / 2); }
            else if (g_sel == 1) { g_clk_game = prev_clock(g_clk_game); }
        }
        if (pr & (PSP_CTRL_CROSS | PSP_CTRL_RIGHT)) {
            if (g_sel == 0) { g_clk_vsh = next_clock(g_clk_vsh); sctrlHENSetSpeed(g_clk_vsh, g_clk_vsh / 2); }
            else if (g_sel == 1) { g_clk_game = next_clock(g_clk_game); }
            else if (g_sel == 2) {
                g_usb_on = !g_usb_on;
                if (g_usb_on) { sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0); sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbActivate(0x1c8); }
                else { sceUsbDeactivate(0x1c8); sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0); }
            } else if (g_sel >= 3 && g_sel <= 5) {
                g_launch_idx = g_sel; g_running = 0;
            } else if (g_sel == 6) {
                save_ark_clocks();
                sctrlKernelExitVSH(NULL);
            } else if (g_sel == 7) {
                save_ark_clocks();
                vctrlVSHSetRecovery();
                sctrlKernelExitVSH(NULL);
            } else if (g_sel == 8) {
                scePowerRequestSuspend(); g_running = 0;
            } else if (g_sel == 9) {
                scePowerRequestStandby(); g_running = 0;
            }
        }
    }

    if (g_usb_on) {
        sceUsbDeactivate(0x1c8);
        sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0);
        sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    }
    save_ark_clocks();
    vctrlVSHExitVSHMenu(&g_se, NULL, 0);

    if (g_launch_idx >= 3 && g_launch_idx <= 5) {
        const char *paths[3] = {
            "ms0:/PSP/GAME/CAT_01_KI-Assistent/EBOOT.PBP",
            "ms0:/PSP/GAME/CAT_02_TILEFINCH/EBOOT.PBP",
            "ms0:/PSP/GAME/CAT_06_SuiteManager/EBOOT.PBP"
        };
        struct SceKernelLoadExecVSHParam param;
        memset(&param, 0, sizeof(param));
        param.size = sizeof(param);
        param.args = strlen(paths[g_launch_idx - 3]) + 1;
        param.argp = (void *)paths[g_launch_idx - 3];
        param.key = "game";
        sctrlKernelLoadExecVSHMs2(paths[g_launch_idx - 3], &param);
    }

    sceKernelExitDeleteThread(0);
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int thid = sceKernelCreateThread("ARK_VshMenu2026", vshmenu_thread, 0x10, 0x2000, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}

void _exit(int s) { (void)s; sceKernelExitDeleteThread(0); }
