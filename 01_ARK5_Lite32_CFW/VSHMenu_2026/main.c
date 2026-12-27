#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <psploadexec.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("ARK_VshMenu_2026", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

int vctrlVSHRegisterVshMenu(int (*ctrl)(SceCtrlData *, int));
int vctrlVSHExitVSHMenu(SEConfig *conf, char *videoiso, int disctype);
int sceKernelExitVSHVSH(void *param);

static SEConfigARK g_se;
static int g_sel = 0;
static int g_running = 1;
static int g_usb_on = 0;
static int g_launch_idx = -1;
static u32 g_cur_btn = 0, g_btn_on = 0;

static const int k_clocks[] = { 133, 222, 333, 383, 403 };
#define NUM_CLOCKS 5

static int next_clock(int cur) {
    for (int i = 0; i < NUM_CLOCKS; ++i)
        if (k_clocks[i] > cur) return k_clocks[i];
    return k_clocks[0];
}

static int eat_key(SceCtrlData *pad, int count) {
    g_btn_on  = ~g_cur_btn & pad[0].Buttons;
    g_cur_btn = pad[0].Buttons;
    for (int i = 0; i < count; ++i) pad[i].Buttons = 0;
    return 0;
}

/* Minimaler 5x7 Pixel-Renderer direkt in den VSH-Framebuffer (0 KB Extra-Heap) */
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

static void draw_rect(u32 *vram, int bw, int x, int y, int w, int h, u32 col) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            vram[yy * bw + xx] = col;
}

static void draw_str(u32 *vram, int bw, int x, int y, const char *s, u32 col) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const unsigned char *g = font5x7[c - 32];
        for (int col_i = 0; col_i < 5; ++col_i) {
            unsigned char bits = g[col_i];
            for (int row_i = 0; row_i < 7; ++row_i)
                if (bits & (1 << row_i)) vram[(y + row_i) * bw + (x + col_i)] = col;
        }
        x += 6;
    }
}

static int vshmenu_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sctrlSEGetConfigEx(&g_se, sizeof(g_se));
    if (g_se.cpuclockxmb <= 0) g_se.cpuclockxmb = 222;
    if (g_se.cpuclockgame <= 0) g_se.cpuclockgame = 333;

    vctrlVSHRegisterVshMenu(eat_key);

    while (g_running) {
        sceDisplayWaitVblankStart();
        void *topaddr = NULL; int bw = 512, pfmt = 3;
        sceDisplayGetFrameBuf(&topaddr, &bw, &pfmt, 0);
        if (topaddr && pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
            u32 *vram = (u32 *)topaddr;
            int px = 110, py = 36, pw = 260, ph = 200;
            draw_rect(vram, bw, px, py, pw, ph, 0xE6141822);
            draw_rect(vram, bw, px, py, pw, 2, 0xFFF8BD38);
            draw_rect(vram, bw, px, py + ph - 2, pw, 2, 0xFFF8BD38);

            char hdr[48], tele[48], l0[44], l1[44];
            int real_mhz = (int)sctrlHENGetSpeed();
            int bat = scePowerGetBatteryLifePercent();
            int tmp = scePowerGetBatteryTemp();
            int vlt = scePowerGetBatteryVolt();
            snprintf(hdr, sizeof(hdr), "ARK-5 2026 VSH-MENU (%d MHz)", real_mhz);
            snprintf(tele, sizeof(tele), "Akku:%d%% %dmV %dC", bat, vlt, tmp);
            snprintf(l0, sizeof(l0), "XMB Takt        : %d MHz", g_se.cpuclockxmb);
            snprintf(l1, sizeof(l1), "Game PLL-Takt   : %d MHz", g_se.cpuclockgame);

            draw_str(vram, bw, px + 12, py + 10, hdr, 0xFFF8BD38);
            draw_str(vram, bw, px + 12, py + 22, tele, 0xFF94A3B8);

            const char *items[9] = {
                l0, l1,
                g_usb_on ? "USB-Verbindung  : AN" : "USB-Verbindung  : AUS",
                "Start: KI-Assistent (DE)",
                "Start: Tilefinch 2026 Browser",
                "Start: Suite-Manager 2026",
                "VSH Neustart (Restart VSH)",
                "Standby (Suspend)",
                "Schliessen"
            };
            for (int i = 0; i < 9; ++i) {
                int iy = py + 42 + i * 16;
                if (i == g_sel) draw_rect(vram, bw, px + 8, iy - 2, pw - 16, 12, 0xFF283548);
                draw_str(vram, bw, px + 14, iy, items[i], (i == g_sel) ? 0xFFFFFFFF : 0xFFCBD5E1);
            }
        }

        u32 pr = g_btn_on; g_btn_on = 0;
        if (pr & PSP_CTRL_UP)   g_sel = (g_sel + 8) % 9;
        if (pr & PSP_CTRL_DOWN) g_sel = (g_sel + 1) % 9;
        if (pr & (PSP_CTRL_SELECT | PSP_CTRL_CIRCLE)) g_running = 0;
        if (pr & (PSP_CTRL_CROSS | PSP_CTRL_RIGHT)) {
            if (g_sel == 0) {
                g_se.cpuclockxmb = next_clock(g_se.cpuclockxmb);
                sctrlHENSetSpeed(g_se.cpuclockxmb, g_se.cpuclockxmb / 2);
            } else if (g_sel == 1) {
                g_se.cpuclockgame = next_clock(g_se.cpuclockgame);
            } else if (g_sel == 2) {
                g_usb_on = !g_usb_on;
                if (g_usb_on) { sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0); sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbActivate(0x1c8); }
                else { sceUsbDeactivate(0x1c8); sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0); }
            } else if (g_sel >= 3 && g_sel <= 5) {
                g_launch_idx = g_sel; g_running = 0;
            } else if (g_sel == 6) {
                sctrlSESetConfigEx(&g_se, sizeof(g_se));
                sceKernelExitVSHVSH(NULL);
            } else if (g_sel == 7) {
                scePowerRequestSuspend(); g_running = 0;
            } else if (g_sel == 8) {
                g_running = 0;
            }
        }
    }

    sctrlSESetConfigEx(&g_se, sizeof(g_se));
    vctrlVSHExitVSHMenu((SEConfig *)&g_se, NULL, 0);

    if (g_launch_idx >= 3 && g_launch_idx <= 5) {
        const char *paths[3] = {
            "ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/EBOOT.PBP",
            "ms0:/PSP/GAME/CAT_02_Internet & Browser/TILEFINCH/EBOOT.PBP",
            "ms0:/PSP/GAME/CAT_06_Tools & CFW/SuiteManager/EBOOT.PBP"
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
