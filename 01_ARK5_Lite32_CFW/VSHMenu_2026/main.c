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

static const int k_clocks[] = { 133, 222, 333, 383, 403, 423 };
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

static int g_fake_reg = 0;

static int g_iso_mode = 0;
static int g_hide_mac = 1;
static int g_fs_drv = 0;
static int g_ge_turbo = 1; /* 0=SONY FAT32, 1=DRATINIFS exFAT, 2=FAT32 TURBO */

static void toggle_ge_turbo_driver(int enable) {
    SceUID fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_RDONLY, 0);
    static char buf[2048], out[2048];
    int n = 0;
    if (fd >= 0) { n = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd); }
    buf[(n > 0) ? n : 0] = 0; out[0] = 0;
    int found = 0;
    char *line = strtok(buf, "\r\n");
    while (line) {
        if (strstr(line, "psp_ge_turbo.prx")) {
            found = 1;
            strcat(out, enable ? "always, ms0:/seplugins/psp_ge_turbo.prx, on\r\n"
                               : "always, ms0:/seplugins/psp_ge_turbo.prx, off\r\n");
        } else {
            strncat(out, line, sizeof(out) - strlen(out) - 4);
            strcat(out, "\r\n");
        }
        line = strtok(NULL, "\r\n");
    }
    if (!found && enable) strcat(out, "always, ms0:/seplugins/psp_ge_turbo.prx, on\r\n");
    fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, out, strlen(out)); sceIoClose(fd); sceIoSync("ms0:", 0); }
}

static void apply_fs_driver_setting(int drv_idx) {
    SceUID fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_RDONLY, 0);
    static char buf[2048], out[2048];
    int n = 0;
    if (fd >= 0) { n = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd); }
    buf[(n > 0) ? n : 0] = 0; out[0] = 0;
    int found_drat = 0, found_turbo = 0;
    char *line = strtok(buf, "\r\n");
    while (line) {
        if (strstr(line, "dratinifs.prx")) {
            found_drat = 1;
            strcat(out, (drv_idx == 1) ? "always, ms0:/seplugins/dratinifs.prx, on\r\n"
                                       : "always, ms0:/seplugins/dratinifs.prx, off\r\n");
        } else if (strstr(line, "psp_ms_turbo.prx")) {
            found_turbo = 1;
            strcat(out, (drv_idx >= 1) ? "always, ms0:/seplugins/psp_ms_turbo.prx, on\r\n"
                                       : "always, ms0:/seplugins/psp_ms_turbo.prx, off\r\n");
        } else {
            strncat(out, line, sizeof(out) - strlen(out) - 4);
            strcat(out, "\r\n");
        }
        line = strtok(NULL, "\r\n");
    }
    if (!found_drat && drv_idx == 1)  strcat(out, "always, ms0:/seplugins/dratinifs.prx, on\r\n");
    if (!found_turbo && drv_idx >= 1) strcat(out, "always, ms0:/seplugins/psp_ms_turbo.prx, on\r\n");
    fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, out, strlen(out)); sceIoClose(fd); sceIoSync("ms0:", 0); }
}

static const char *k_vsh_help[9][2] = {
    { "CPU/Bus-Takt im XMB-Hauptmenue.", "443 MHz = maximal fluessiges XMB." },
    { "CPU/Bus-Takt in Spielen & Apps.", "333 MHz = volle Leistung (Standard)." },
    { "Inferno: Schnellster ISO-Treiber.", "M33 / NP9660: Fuer aeltere Spiele." },
    { "Schaltet XMB-Plugins (VSH) an/aus.", "Wirkt nach kurzem Restart VSH." },
    { "GE TURBO 2026: Bus-Takt & D-Cache-Hook", "fuer schnellere 3D- & UI-Grafik." },
    { "Verbirgt die echte WLAN-MAC-Adresse", "im System-Info-Menue (Datenschutz)." },
    { "Wechselt Dateisystem-Treiber (ms0:):", "SONY FAT32, DratiniFS exFAT oder Turbo." },
    { "Startet die USB-Verbindung zum PC", "direkt ohne Umweg ueber Einstellungen." },
    { "Waehlt VSH-Neustart, Recovery-Menue,", "Standby oder komplettes Ausschalten." }
};

static void load_ark_extra_settings(void) {
    SceUID fd = sceIoOpen(SETTINGS_PATH, PSP_O_RDONLY, 0);
    if (fd < 0) return;
    char buf[1024];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;
    if (strstr(buf, "umdmode:m33")) g_iso_mode = 1;
    else if (strstr(buf, "umdmode:np9660")) g_iso_mode = 2;
    else if (strstr(buf, "umdmode:normal")) g_iso_mode = 3;
    else g_iso_mode = 0;
    if (strstr(buf, "hidemac, off")) g_hide_mac = 0;
    else g_hide_mac = 1;
    if (strstr(buf, "fsdrv:exfat")) g_fs_drv = 1;
    else if (strstr(buf, "fsdrv:turbo")) g_fs_drv = 2;
    else g_fs_drv = 0;
    if (strstr(buf, "geturbo:off")) g_ge_turbo = 0;
    else g_ge_turbo = 1;
}

static void toggle_plugins_scope(const char *scope, int enable) {
    SceUID fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_RDONLY, 0);
    if (fd < 0) return;
    static char buf[2048], out[2048];
    int n = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd);
    if (n <= 0) return;
    buf[n] = 0; out[0] = 0;
    char *line = strtok(buf, "\r\n");
    while (line) {
        if (strncmp(line, scope, strlen(scope)) == 0 && strchr(line, ',')) {
            char *lc = strrchr(line, ',');
            if (lc) { *lc = 0; strncat(out, line, sizeof(out) - strlen(out) - 12); strcat(out, enable ? ", on\r\n" : ", off\r\n"); }
        } else { strncat(out, line, sizeof(out) - strlen(out) - 4); strcat(out, "\r\n"); }
        line = strtok(NULL, "\r\n");
    }
    fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, out, strlen(out)); sceIoClose(fd); sceIoSync("ms0:", 0); }
}

static void save_ark_all_settings(void) {
    save_ark_clocks();
    SceUID fd = sceIoOpen(SETTINGS_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd >= 0) {
        const char *iso_s[4] = { "inferno", "m33", "np9660", "normal" };
        const char *fs_s[3] = { "fat32", "exfat", "turbo" };
        char extra[160];
        int n = snprintf(extra, sizeof(extra), "always, umdmode:%s, on\nalways, hidemac, %s\nalways, fsdrv:%s, on\nalways, geturbo:%s, on\n",
                         iso_s[g_iso_mode & 3], g_hide_mac ? "on" : "off", fs_s[g_fs_drv % 3], g_ge_turbo ? "on" : "off");
        if (n > 0) sceIoWrite(fd, extra, (size_t)n);
        sceIoClose(fd);
        sceIoSync("ms0:", 0);
    }
}

static void draw_round_box(void *vram, int bw, int pfmt, int x, int y, int w, int h, u32 col) {
    if (w < 4 || h < 4) { draw_rect(vram, bw, pfmt, x, y, w, h, col); return; }
    draw_rect(vram, bw, pfmt, x + 2, y, w - 4, 1, col);
    draw_rect(vram, bw, pfmt, x + 1, y + 1, w - 2, 1, col);
    draw_rect(vram, bw, pfmt, x, y + 2, w, h - 4, col);
    draw_rect(vram, bw, pfmt, x + 1, y + h - 2, w - 2, 1, col);
    draw_rect(vram, bw, pfmt, x + 2, y + h - 1, w - 4, 1, col);
}

static void draw_round_card(void *vram, int bw, int pfmt, int x, int y, int w, int h, u32 fill, u32 border) {
    draw_round_box(vram, bw, pfmt, x, y, w, h, border);
    draw_round_box(vram, bw, pfmt, x + 1, y + 1, w - 2, h - 2, fill);
}

static void draw_pill(void *vram, int bw, int pfmt, int x, int y, int w, int h, u32 fill, u32 border, const char *txt, u32 tcol) {
    draw_round_card(vram, bw, pfmt, x, y, w, h, fill, border);
    int tx = x + (w - (int)strlen(txt) * 6) / 2;
    if (tx < x + 4) tx = x + 4;
    draw_str(vram, bw, pfmt, tx, y + (h - 7) / 2, txt, tcol);
}

static u32 __attribute__((aligned(64))) g_vsh_shadow[512 * 272];
static SceUID g_vsh_paused[64];
static int g_vsh_paused_cnt = 0;

static void vsh_menu_pause_xmb(int pause) {
    if (pause && g_vsh_paused_cnt == 0) {
        SceUID my_id = sceKernelGetThreadId();
        SceUID ids[64]; int cnt = 0;
        if (sceKernelGetThreadmanIdList(SCE_KERNEL_TMID_Thread, ids, 64, &cnt) >= 0) {
            for (int i = 0; i < cnt && g_vsh_paused_cnt < 64; ++i) {
                if (ids[i] == my_id) continue;
                SceKernelThreadInfo info; memset(&info, 0, sizeof(info)); info.size = sizeof(info);
                if (sceKernelReferThreadStatus(ids[i], &info) >= 0) {
                    if (strstr(info.name, "vsh") || strstr(info.name, "Vsh") || strstr(info.name, "Paf") || strstr(info.name, "paf")) {
                        if (sceKernelSuspendThread(ids[i]) >= 0) g_vsh_paused[g_vsh_paused_cnt++] = ids[i];
                    }
                }
            }
        }
    } else if (!pause && g_vsh_paused_cnt > 0) {
        for (int i = 0; i < g_vsh_paused_cnt; ++i) sceKernelResumeThread(g_vsh_paused[i]);
        g_vsh_paused_cnt = 0;
    }
}

static int vshmenu_thread(SceSize args, void *argp) {
    (void)args; (void)argp; (void)g_launch_idx;
    sctrlSEGetConfig(&g_se); load_ark_clocks(); load_ark_extra_settings();
    vctrlVSHRegisterVshMenu(eat_key);

    int vsh_plugs_on = 1, game_plugs_on = 1, pwr_act = 0;
    long free_mb = 0; int bat = 100, tmp = 28, real_mhz = 222, stat_tick = 0;
    int idle_frames = 0;

    sceKernelDelayThread(220000);
    g_btn_on = 0;
    int open_guard = 10; /* Erste 10 Frames kein Schliessen durch SELECT-Prellen */
    vsh_menu_pause_xmb(1);

    while (g_running) {
        if (stat_tick == 0) {
            real_mhz = (int)sctrlHENGetSpeed();
            bat = scePowerGetBatteryLifePercent(); if (bat < 0) bat = 100;
            tmp = scePowerGetBatteryTemp();
            unsigned int buf_ms[5] = {0}; void *p_ms = buf_ms;
            if (sceIoDevctl("ms0:", 0x02425818, &p_ms, sizeof(p_ms), NULL, 0) >= 0)
                free_mb = (long)(((u64)buf_ms[1] * buf_ms[3] * buf_ms[4]) / (1024ULL * 1024ULL));
        }
        stat_tick = (stat_tick + 1) % 60;

        void *topaddr = NULL; int bw = 512, pfmt = 3;
        sceDisplayGetFrameBuf(&topaddr, &bw, &pfmt, 0);
        if (!topaddr) topaddr = (void *)0x04000000u;
        u32 *real_vram = (u32 *)(((u32)topaddr) | 0x40000000u);
        int orig_pfmt = pfmt;
        for (int pass = 0; pass < 1; ++pass) {
            void *vram = (void *)g_vsh_shadow;
            pfmt = 3;
            int px = 68, py = 28, pw = 344, ph = 220;

            draw_round_box(vram, bw, pfmt, px + 4, py + 4, pw, ph, 0xFF06080Du);
            draw_round_card(vram, bw, pfmt, px, py, pw, ph, 0xFF131824u, 0xFF3A4966u);
            draw_round_card(vram, bw, pfmt, px + 6, py + 6, pw - 12, 32, 0xFF1B2334u, 0xFF2F3D57u);
            draw_rect(vram, bw, pfmt, px + 14, py + 6, 96, 2, 0xFFF8B48Au);

            char tele[56], v0[24], v1[24], v2[24], v3[24], v4[24], v5[24], v6[24], v7[24], v8[24], bat_s[12];
            const char *iso_n[4] = { "INFERNO", "M33 DRV", "NP9660", "UMD NORM" };
            const char *reg_n[4] = { "SONY FAT32", "DRATINI exFAT", "FAT32 TURBO", "SONY FAT32" };
            const char *pwr_n[4] = { "RESTART VSH", "RECOVERY", "STANDBY", "AUSSCHALTEN" };

            snprintf(tele, sizeof(tele), "%d MHz  |  %d C  |  %ld MB frei", real_mhz, tmp, free_mb);
            snprintf(v0, sizeof(v0), "%d MHz", g_clk_vsh);
            snprintf(v1, sizeof(v1), "%d MHz", g_clk_game);
            snprintf(v2, sizeof(v2), "%s", iso_n[g_iso_mode & 3]);
            snprintf(v3, sizeof(v3), "%s", vsh_plugs_on ? "AKTIV" : "AUS");
            snprintf(v4, sizeof(v4), "%s", g_ge_turbo ? "GE TURBO 2026" : "SONY GE");
            snprintf(v5, sizeof(v5), "%s", g_hide_mac ? "VERBORGEN" : "SICHTBAR");
            snprintf(v6, sizeof(v6), "%s", reg_n[g_fs_drv % 3]);
            snprintf(v7, sizeof(v7), "%s", g_usb_on ? "VERBUNDEN" : "GETRENNT");
            snprintf(v8, sizeof(v8), "%s", pwr_n[pwr_act]);
            snprintf(bat_s, sizeof(bat_s), "%d%%", bat);

            draw_str(vram, bw, pfmt, px + 14, py + 12, "ARK-5 PRO // 2026", 0xFFF8B48Au);
            draw_str(vram, bw, pfmt, px + 14, py + 24, tele, 0xFF94A3B8u);

            u32 bcol = (bat > 40) ? 0xFF4ADE80u : (bat > 15) ? 0xFFFACC15u : 0xFFF87171u;
            draw_round_card(vram, bw, pfmt, px + pw - 68, py + 11, 56, 22, 0xFF101622u, 0xFF334155u);
            draw_rect(vram, bw, pfmt, px + pw - 64, py + 25, (48 * bat) / 100, 4, bcol);
            draw_str(vram, bw, pfmt, px + pw - 52, py + 15, bat_s, 0xFFFFFFFFu);

            const char *labels[9] = {
                "XMB CPU-Takt", "Game PLL-Takt", "UMD ISO-Treiber",
                "VSH-Plugins (XMB)", "GE-Treiber", "MAC-Adresse",
                "MS0-Treiber", "USB-Verbindung", "System-Aktion"
            };
            const char *vals[9] = { v0, v1, v2, v3, v4, v5, v6, v7, v8 };

            for (int i = 0; i < 9; ++i) {
                int iy = py + 43 + i * 17;
                int is_sel = (i == g_sel);
                if (is_sel) {
                    draw_round_card(vram, bw, pfmt, px + 8, iy - 2, pw - 16, 15, 0xFF222E46u, 0xFFF8B48Au);
                    draw_rect(vram, bw, pfmt, px + 10, iy + 1, 3, 9, 0xFFF8B48Au);
                }
                draw_str(vram, bw, pfmt, px + 18, iy + 2, labels[i], is_sel ? 0xFFFFFFFFu : 0xFFCBD5E1u);

                int is_on = (i == 3 && vsh_plugs_on) || (i == 4 && g_ge_turbo) || (i == 5 && g_hide_mac) || (i == 7 && g_usb_on);
                int is_off = (i == 3 && !vsh_plugs_on) || (i == 4 && !g_ge_turbo) || (i == 7 && !g_usb_on);
                u32 p_fill = is_on ? 0xFF133829u : (is_off ? 0xFF3A1C24u : (is_sel ? 0xFF332620u : 0xFF1A2233u));
                u32 p_bord = is_on ? 0xFF4ADE80u : (is_off ? 0xFFF87171u : (is_sel ? 0xFFF8B48Au : 0xFF334155u));
                u32 p_txt  = is_on ? 0xFF86EFACu : (is_off ? 0xFFFCA5A5u : (is_sel ? 0xFFF8B48Au : 0xFF93C5FDu));
                draw_pill(vram, bw, pfmt, px + pw - 96, iy - 1, 82, 13, p_fill, p_bord, vals[i], p_txt);
            }

            draw_round_card(vram, bw, pfmt, px + 6, py + ph - 20, pw - 12, 14, 0xFF182030u, 0xFF29354Cu);
            draw_str(vram, bw, pfmt, px + 16, py + ph - 16, "[< / > / X] Aendern    [O / SELECT] Fertig", 0xFF94A3B8u);

            if (idle_frames >= 72) {
                int sel_y = py + 43 + g_sel * 17;
                int tw = 264, th = 29;
                int tx = px + (pw - tw) / 2;
                int ty = (g_sel >= 6) ? (sel_y - th - 5) : (sel_y + 15);
                draw_round_box(vram, bw, pfmt, tx + 2, ty + 2, tw, th, 0xFF05070Cu);
                draw_round_card(vram, bw, pfmt, tx, ty, tw, th, 0xFF0F172Au, 0xFFF8B48Au);
                draw_pill(vram, bw, pfmt, tx + 6, ty + 7, 14, 14, 0xFF3B2820u, 0xFFF8B48Au, "i", 0xFFF8B48Au);
                draw_str(vram, bw, pfmt, tx + 25, ty + 5,  k_vsh_help[g_sel][0], 0xFFF8B48Au);
                draw_str(vram, bw, pfmt, tx + 25, ty + 16, k_vsh_help[g_sel][1], 0xFFE2E8F0u);
            }
        }

        sceDisplayWaitVblankStart();
        if (bw == 512 && orig_pfmt == 3) {
            for (int y = 26; y < 270; ++y)
                memcpy(&real_vram[y * 512 + 64], &g_vsh_shadow[y * 512 + 64], 356 * sizeof(u32));
        } else {
            for (int y = 26; y < 270; ++y)
                for (int x = 64; x < 420; ++x)
                    put_px(real_vram, bw, orig_pfmt, x, y, g_vsh_shadow[y * 512 + x]);
        }
        u32 pr = g_btn_on; g_btn_on = 0;
        if (open_guard > 0) { open_guard--; pr &= ~(PSP_CTRL_SELECT | PSP_CTRL_CIRCLE); }
        if (pr != 0) idle_frames = 0;
        else if (idle_frames < 1000) idle_frames++;

        if (pr & PSP_CTRL_UP)   g_sel = (g_sel + 8) % 9;
        if (pr & PSP_CTRL_DOWN) g_sel = (g_sel + 1) % 9;
        if (pr & (PSP_CTRL_SELECT | PSP_CTRL_CIRCLE)) g_running = 0;
        if (pr & PSP_CTRL_LEFT) {
            if (g_sel == 0) { g_clk_vsh = prev_clock(g_clk_vsh); if (g_clk_vsh > 333) g_clk_vsh = 333;
                sctrlHENSetSpeed(g_clk_vsh, g_clk_vsh / 2); }
            else if (g_sel == 1) { g_clk_game = prev_clock(g_clk_game); }
            else if (g_sel == 2) { g_iso_mode = (g_iso_mode + 3) % 4; }
            else if (g_sel == 3) { vsh_plugs_on = !vsh_plugs_on; toggle_plugins_scope("vsh", vsh_plugs_on); }
            else if (g_sel == 4) { g_ge_turbo = !g_ge_turbo; toggle_ge_turbo_driver(g_ge_turbo); }
            else if (g_sel == 5) { g_hide_mac = !g_hide_mac; }
            else if (g_sel == 6) { g_fs_drv = (g_fs_drv + 2) % 3; apply_fs_driver_setting(g_fs_drv); }
            else if (g_sel == 8) { pwr_act = (pwr_act + 3) % 4; }
        }
        if (pr & (PSP_CTRL_CROSS | PSP_CTRL_RIGHT)) {
            if (g_sel == 0) { g_clk_vsh = next_clock(g_clk_vsh); if (g_clk_vsh > 333) g_clk_vsh = 333;
                sctrlHENSetSpeed(g_clk_vsh, g_clk_vsh / 2); }
            else if (g_sel == 1) { g_clk_game = next_clock(g_clk_game); }
            else if (g_sel == 2) { g_iso_mode = (g_iso_mode + 1) % 4; }
            else if (g_sel == 3) { vsh_plugs_on = !vsh_plugs_on; toggle_plugins_scope("vsh", vsh_plugs_on); }
            else if (g_sel == 4) { g_ge_turbo = !g_ge_turbo; toggle_ge_turbo_driver(g_ge_turbo); }
            else if (g_sel == 5) { g_hide_mac = !g_hide_mac; }
            else if (g_sel == 6) { g_fs_drv = (g_fs_drv + 1) % 3; apply_fs_driver_setting(g_fs_drv); }
            else if (g_sel == 7) {
                g_usb_on = !g_usb_on;
                if (g_usb_on) { sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0); sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbActivate(0x1c8); g_running = 0; }
                else { sceUsbDeactivate(0x1c8); sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0); }
            } else if (g_sel == 8 && (pr & PSP_CTRL_RIGHT)) { pwr_act = (pwr_act + 1) % 4; }
            else if (g_sel == 8 && (pr & PSP_CTRL_CROSS)) {
                save_ark_all_settings();
                if (pwr_act == 0) { vsh_menu_pause_xmb(0); sctrlKernelExitVSH(NULL); }
                else if (pwr_act == 1) { vsh_menu_pause_xmb(0); vctrlVSHSetRecovery(); sctrlKernelExitVSH(NULL); }
                else if (pwr_act == 2) { scePowerRequestSuspend(); g_running = 0; }
                else if (pwr_act == 3) { scePowerRequestStandby(); g_running = 0; }
            }
        }
    }

    if (g_usb_on) { sceUsbDeactivate(0x1c8); sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0); }
    save_ark_all_settings();
    vsh_menu_pause_xmb(0);
    vctrlVSHExitVSHMenu(&g_se, NULL, 0);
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
