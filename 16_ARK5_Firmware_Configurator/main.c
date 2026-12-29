#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <systemctrl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

PSP_MODULE_INFO("ARK5_FW_Config_2026", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SETTINGS_PATH "ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT"
#define PLUGINS_PATH  "ms0:/seplugins/PLUGINS.TXT"
#define VISIBLE_ROWS  9

typedef struct {
    const char *title;
    const char *scope;
    const char *key;
    const char *desc1;
    const char *desc2;
    int enabled;
} ArkOpt;

static ArkOpt g_opts[] = {
    { "Boot-Logo ueberspringen",     "vsh",    "skiplogo",           "Ueberspringt die Sony-Startanimation beim Einschalten.",   "Spart ca. 3 Sekunden bei jedem Kaltstart.", 1 },
    { "Gameboot ueberspringen",      "vsh",    "skipgameboot",       "Startet Apps & Spiele sofort ohne PSP-Intro.",           "Kuerzere Ladezeiten beim Start aus dem XMB.", 1 },
    { "Memory-Stick Speedup",        "always", "mscache",            "Aktiviert den ARK-internen Lese-Cache fuer ms0:.",       "Ergaenzt psp_ms_turbo.prx fuer schnelle Ordner.", 1 },
    { "Inferno ISO-Cache (LRU)",     "always", "infernocache:lru",   "Haelt haeufig gelesene ISO-Sektoren im 32MB-RAM.",       "Reduziert Nachladeruckler bei ISO/CSO-Spielen.", 1 },
    { "XMB-Cleaner & App-Redirects", "vsh",    "hide_extras",        "Blendet tote Sony-Dienste aus & startet Tilefinch/",     "WaveOS direkt ueber Browser- & Musik-Icon im XMB.", 1 },
    { "High-Memory Layout (32MB)",   "game",   "highmem",            "Gibt Apps auf der 32-MB PSP-1001 maximalen RAM frei.",   "Empfohlen fuer KI-Assistent, Browser & Globus.", 1 },
    { "USB-Laden im Betrieb",        "always", "usbcharge",          "Laedt den PSP-Akku ueber Mini-USB waehrend des",       "Betriebs (z.B. im XMB oder bei Datenuebertragung).", 1 },
    { "333-MHz Takt-Freigabe",       "always", "overclock",          "Erlaubt den vollen sicheren 333/166 MHz CPU-Takt.",      "Maximale Leistung ohne Instabilitaet.", 1 },
    { "Energiespar-Drossel aus",     "always", "powersave",          "Deaktiviert automatische CPU-Heruntertaktung.",         "Verhindert Ruckler bei schnellen Lastwechseln.", 0 },
    { "Region-Free UMD & Video",     "vsh",    "region_free",        "Hebt Laendercodes fuer Import-UMDs und Videos auf.",     "Spielt Medien aus allen Regionen (JP/US/EU) ab.", 1 },
    { "UMD-Auto-Start blockieren",   "vsh",    "noumd_autostart",    "Verhindert automatisches Starten eingelegter UMDs.",     "Bootet immer direkt ins XMB statt ins Laufwerk.", 1 },
    { "DLC-Eintraege ausblenden",    "vsh",    "hidedlc",            "Versteckt leere DLC-Ordner im Spiel-Menue.",             "Sorgt fuer eine aufgeraeumte Spieleliste.", 1 },
    { "Update-Symbol ausblenden",    "vsh",    "custom_update",      "Entfernt das Sony-Netzwerk-Update-Icon aus dem XMB.",   "Verhindert versehentliche Firmware-Updates.", 1 },
    { "XMB-Hintergrundbilder aus",   "vsh",    "hidepics",           "Blendet PIC0/PIC1-Vollbild-Grafiken im XMB aus.",        "Deutlich schnelleres Scrollen in grossen Ordnern.", 0 },
    { "Game Legacy-Plugin-Support",  "game",   "oldplugin",          "Aktiviert Kompatibilitaet fuer aeltere PSP-Plugins.",    "Wichtig fuer klassische 1000er-Kernel-Plugins.", 1 },
    { "PS1-POPS Plugin-Support",     "pops",   "oldplugin",          "Erlaubt Plugins auch im PS1-Emulator (POPS).",           "Aktiviert u.a. 16-Bit Dithering in PS1-Spielen.", 1 },
    { "WLAN-Stromsparmodus aus",     "always", "wlan_powersave_off", "Haelt den WLAN-Chip durchgehend auf voller Leistung.",   "Stabilere Verbindung fuer Tilefinch & FTP-Server.", 1 },
    { "Status-LEDs Nachtmodus",      "always", "noled",              "Deaktiviert Power- und MS-LEDs im laufenden Betrieb.",   "Blendet im Dunkeln nicht und spart etwas Strom.", 0 }
};
#define NUM_OPTS ((int)(sizeof(g_opts) / sizeof(g_opts[0])))

static int exit_cb(int arg1, int arg2, void *common) { (void)arg1; (void)arg2; (void)common; sceKernelExitGame(); return 0; }
static int cb_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCallback", exit_cb, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static void load_settings(void) {
    SceUID fd = sceIoOpen(SETTINGS_PATH, PSP_O_RDONLY, 0);
    if (fd < 0) return;
    char buf[4096];
    int n = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (n <= 0) return;
    buf[n] = '\0';
    for (int i = 0; i < NUM_OPTS; ++i) {
        char search[96];
        snprintf(search, sizeof(search), "%s, %s", g_opts[i].scope, g_opts[i].key);
        char *p = strstr(buf, search);
        if (!p) p = strstr(buf, g_opts[i].key);
        if (p) {
            char *nl = strchr(p, '\n');
            size_t len = nl ? (size_t)(nl - p) : strlen(p);
            char line[128];
            if (len >= sizeof(line)) len = sizeof(line) - 1;
            memcpy(line, p, len); line[len] = '\0';
            if (strstr(line, "off")) g_opts[i].enabled = 0;
            else if (strstr(line, "on")) g_opts[i].enabled = 1;
        }
    }
}

static void toggle_xmb_hook_plugin(int enable) {
    SceUID fd = sceIoOpen(PLUGINS_PATH, PSP_O_RDONLY, 0);
    if (fd < 0) return;
    char buf[4096];
    int n = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (n <= 0) return;
    buf[n] = '\0';
    char *pos = strstr(buf, "tilefinch_xmb_hook.prx");
    if (pos) {
        char *eol = strchr(pos, '\n');
        if (!eol) eol = buf + strlen(buf);
        char *st = strstr(pos, ", o");
        if (st && st < eol) {
            SceUID wfd = sceIoOpen(PLUGINS_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
            if (wfd >= 0) {
                sceIoWrite(wfd, buf, (int)(st - buf));
                const char *rep = enable ? ", on" : ", off";
                sceIoWrite(wfd, rep, (int)strlen(rep));
                char *after = strstr(st + 2, "\r");
                if (!after) after = strstr(st + 2, "\n");
                if (after) sceIoWrite(wfd, after, (int)strlen(after));
                sceIoClose(wfd);
            }
        }
    }
}

static void save_settings(void) {
    sceIoMkdir("ms0:/PSP/SAVEDATA/ARK_01234", 0777);
    SceUID fd = sceIoOpen(SETTINGS_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    char out[4096];
    int off = snprintf(out, sizeof(out), "# ARK-5 Lite32 Advanced Firmware Settings (PSP-1001 32MB Ultimate)\r\n");
    for (int i = 0; i < NUM_OPTS; ++i)
        off += snprintf(out + off, sizeof(out) - off, "%s, %s, %s\r\n", g_opts[i].scope, g_opts[i].key, g_opts[i].enabled ? "on" : "off");
    sceIoWrite(fd, out, off);
    sceIoClose(fd);
    toggle_xmb_hook_plugin(g_opts[4].enabled);
}

static void draw_rect(unsigned int *vram, int x, int y, int w, int h, unsigned int col) {
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x; if (y + h > 272) h = 272 - y;
    for (int yy = y; yy < y + h; ++yy) {
        unsigned int *row = &vram[yy * 512 + x];
        for (int xx = 0; xx < w; ++xx) row[xx] = col;
    }
}

static void draw_card(unsigned int *vram, int x, int y, int w, int h, unsigned int fill, unsigned int border) {
    draw_rect(vram, x, y, w, h, border);
    draw_rect(vram, x + 1, y + 1, w - 2, h - 2, fill);
}

int main(void) {
    int thid = sceKernelCreateThread("update_thread", cb_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);

    sceDisplaySetMode(0, 480, 272);
    sceDisplaySetFrameBuf((void *)0x04000000u, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    pspDebugScreenInit();
    pspDebugScreenSetOffset(0);
    load_settings();

    int sel = 0, top = 0, dirty = 1;
    char status[64] = "Bereit - [X] Umschalten | [START] Speichern & VSH Neustart";
    SceCtrlData pad;
    unsigned int prev = 0;

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        if (pr & PSP_CTRL_UP)       { sel = (sel + NUM_OPTS - 1) % NUM_OPTS; dirty = 1; }
        if (pr & PSP_CTRL_DOWN)     { sel = (sel + 1) % NUM_OPTS; dirty = 1; }
        if (pr & PSP_CTRL_LTRIGGER) { sel -= VISIBLE_ROWS; if (sel < 0) sel = 0; dirty = 1; }
        if (pr & PSP_CTRL_RTRIGGER) { sel += VISIBLE_ROWS; if (sel >= NUM_OPTS) sel = NUM_OPTS - 1; dirty = 1; }
        if (sel < top) top = sel;
        if (sel >= top + VISIBLE_ROWS) top = sel - VISIBLE_ROWS + 1;

        if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
            g_opts[sel].enabled ^= 1;
            snprintf(status, sizeof(status), "%s -> %s (ungespeichert)", g_opts[sel].title, g_opts[sel].enabled ? "AKTIV" : "AUS");
            dirty = 1;
        }
        if (pr & PSP_CTRL_TRIANGLE) { save_settings(); snprintf(status, sizeof(status), "Alle 18 Einstellungen gespeichert!"); dirty = 1; }
        if (pr & PSP_CTRL_START)    { save_settings(); sctrlKernelExitVSH(NULL); }
        if (pr & PSP_CTRL_CIRCLE)   break;

        if (dirty) {
            dirty = 0;
            unsigned int *vram = (unsigned int *)0x44000000u;
            draw_rect(vram, 0, 0, 480, 272, 0xFF0B1324u);

            draw_card(vram, 10, 6, 460, 24, 0xFF131C31u, 0xFF38BDF8u);
            pspDebugScreenSetBackColor(0xFF131C31u);
            pspDebugScreenSetTextColor(0xFF38BDF8u);
            pspDebugScreenSetXY(2, 1);
            pspDebugScreenPrintf("ARK-5 ADVANCED FIRMWARE SETTINGS [%02d/%02d]", sel + 1, NUM_OPTS);

            for (int r = 0; r < VISIBLE_ROWS; ++r) {
                int i = top + r;
                if (i >= NUM_OPTS) break;
                int y = 35 + r * 18;
                int is_sel = (i == sel);
                draw_card(vram, 10, y, 452, 16, is_sel ? 0xFF1E2D4Au : 0xFF11192Cu, is_sel ? 0xFF38BDF8u : 0xFF23324Fu);
                if (is_sel) draw_rect(vram, 12, y + 2, 3, 12, 0xFF38BDF8u);
                draw_card(vram, 404, y + 2, 52, 12, g_opts[i].enabled ? 0xFF10382Au : 0xFF381A24u, g_opts[i].enabled ? 0xFF34D399u : 0xFFF87171u);

                pspDebugScreenSetBackColor(is_sel ? 0xFF1E2D4Au : 0xFF11192Cu);
                pspDebugScreenSetTextColor(is_sel ? 0xFFFFFFFFu : 0xFFCBD5E1u);
                pspDebugScreenSetXY(3, y / 8);
                pspDebugScreenPrintf("%-33s [%s]", g_opts[i].title, g_opts[i].scope);

                pspDebugScreenSetBackColor(g_opts[i].enabled ? 0xFF10382Au : 0xFF381A24u);
                pspDebugScreenSetTextColor(g_opts[i].enabled ? 0xFF34D399u : 0xFFF87171u);
                pspDebugScreenSetXY(51, y / 8);
                pspDebugScreenPrintf("%s", g_opts[i].enabled ? "AKTIV" : " AUS ");
            }

            draw_rect(vram, 466, 35, 4, 160, 0xFF1E293Bu);
            int sb_h = (VISIBLE_ROWS * 160) / NUM_OPTS;
            int sb_y = 35 + (top * 160) / NUM_OPTS;
            draw_rect(vram, 466, sb_y, 4, sb_h, 0xFF38BDF8u);

            draw_card(vram, 10, 200, 460, 34, 0xFF131C31u, 0xFF334155u);
            pspDebugScreenSetBackColor(0xFF131C31u);
            pspDebugScreenSetTextColor(0xFFF8FAFCu);
            pspDebugScreenSetXY(2, 25);
            pspDebugScreenPrintf("%s", g_opts[sel].desc1);
            pspDebugScreenSetTextColor(0xFF94A3B8u);
            pspDebugScreenSetXY(2, 26);
            pspDebugScreenPrintf("%s", g_opts[sel].desc2);

            draw_card(vram, 10, 238, 460, 28, 0xFF131C31u, 0xFF38BDF8u);
            pspDebugScreenSetTextColor(0xFF38BDF8u);
            pspDebugScreenSetXY(2, 30);
            pspDebugScreenPrintf("%s", status);
            pspDebugScreenSetTextColor(0xFF94A3B8u);
            pspDebugScreenSetXY(2, 31);
            pspDebugScreenPrintf("[L/R]Seite [Dr]Speichern [START]Restart VSH [O]Ende");

            sceKernelDcacheWritebackInvalidateAll();
        }
        sceDisplayWaitVblankStart();
    }
    sceKernelExitGame();
    return 0;
}
