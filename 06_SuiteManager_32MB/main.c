#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspiofilemgr.h>
#include <psputility.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <pspnet_resolver.h>
#include <pspwlan.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_2026.h"
#include "hw_lab.h"
#include "plugin_mgr.h"

PSP_MODULE_INFO("PSP_Suite_Manager_2026", 0, 3, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define KI_DIR "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE"
#define BROWSER_DIR "ms0:/PSP/GAME/04_Tilefinch_2026_Browser_32MB"

static int exit_request = 0;
static int exit_callback(int a, int b, void *c) { (void)a;(void)b;(void)c; exit_request = 1; return 0; }
static int callback_thread(SceSize a, void *p) { (void)a;(void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_callback, NULL)); sceKernelSleepThreadCB(); return 0; }
static void setup_callbacks(void) { int t = sceKernelCreateThread("upd_th", callback_thread, 0x11, 0xFA0, 0, 0); if (t >= 0) sceKernelStartThread(t, 0, 0); }
static int file_exists(const char *path) { SceIoStat st; return (sceIoGetstat(path, &st) >= 0); }

static char g_toast[64] = "Bereit - 2026 Material 3 Suite-Dashboard (60 FPS)";
static char g_models[8][64];
static int g_model_cnt = 0, g_model_idx = 0;

static void scan_llm_models(void) {
    g_model_cnt = 0;
    SceUID dfd = sceIoDopen(KI_DIR);
    if (dfd < 0) return;
    SceIoDirent ent; memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0 && g_model_cnt < 8) {
        size_t l = strlen(ent.d_name);
        if (l > 5 && strcmp(ent.d_name + l - 5, ".fhq4") == 0)
            snprintf(g_models[g_model_cnt++], 64, "%.63s", ent.d_name);
    }
    sceIoDclose(dfd);
}

static void save_llm_model(const char *nm) {
    char cfg_buf[1024] = {0};
    SceUID fd = sceIoOpen(KI_DIR "/ki_config.cfg", PSP_O_RDONLY, 0);
    if (fd >= 0) { int r = sceIoRead(fd, cfg_buf, sizeof(cfg_buf) - 1); sceIoClose(fd); if (r > 0) cfg_buf[r] = 0; }
    SceUID out = sceIoOpen(KI_DIR "/ki_config.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (out >= 0) {
        int rep = 0; char *ln = strtok(cfg_buf, "\r\n");
        while (ln) {
            char ol[128];
            if (strncmp(ln, "model", 5) == 0 && (ln[5] == ' ' || ln[5] == '=')) {
                int n = snprintf(ol, sizeof(ol), "model = %s\r\n", nm); sceIoWrite(out, ol, n); rep = 1;
            } else { int n = snprintf(ol, sizeof(ol), "%s\r\n", ln); sceIoWrite(out, ol, n); }
            ln = strtok(NULL, "\r\n");
        }
        if (!rep) { char ol[128]; int n = snprintf(ol, sizeof(ol), "model = %s\r\n", nm); sceIoWrite(out, ol, n); }
        sceIoClose(out); sceIoSync("ms0:", 0);
    }
}

static int g_sm_fs_drv = 0; /* 0=SONY FAT32, 1=DRATINI exFAT, 2=FAT32 TURBO */

static void load_sm_fs_driver(void) {
    SceUID fd = sceIoOpen("ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT", PSP_O_RDONLY, 0);
    if (fd < 0) return;
    char buf[1024];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;
    if (strstr(buf, "fsdrv:exfat")) g_sm_fs_drv = 1;
    else if (strstr(buf, "fsdrv:turbo")) g_sm_fs_drv = 2;
    else g_sm_fs_drv = 0;
}

static void cycle_sm_fs_driver(void) {
    g_sm_fs_drv = (g_sm_fs_drv + 1) % 3;
    const char *fs_s[3] = { "fat32", "exfat", "turbo" };
    const char *fs_n[3] = { "SONY FAT32", "DRATINI exFAT", "FAT32 TURBO" };

    /* 1. PLUGINS.TXT aktualisieren (dratinifs.prx on/off) */
    SceUID fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_RDONLY, 0);
    static char buf[2048], out[2048];
    int n = 0;
    if (fd >= 0) { n = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd); }
    buf[(n > 0) ? n : 0] = 0; out[0] = 0;
    int found = 0;
    char *line = strtok(buf, "\r\n");
    while (line) {
        if (strstr(line, "dratinifs.prx")) {
            found = 1;
            strcat(out, (g_sm_fs_drv == 1) ? "always, ms0:/seplugins/dratinifs.prx, on\r\n"
                                           : "always, ms0:/seplugins/dratinifs.prx, off\r\n");
        } else {
            strncat(out, line, sizeof(out) - strlen(out) - 4);
            strcat(out, "\r\n");
        }
        line = strtok(NULL, "\r\n");
    }
    if (!found && g_sm_fs_drv == 1) {
        strcat(out, "always, ms0:/seplugins/dratinifs.prx, on\r\n");
    }
    fd = sceIoOpen("ms0:/seplugins/PLUGINS.TXT", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, out, strlen(out)); sceIoClose(fd); }

    /* 2. SETTINGS.TXT fuer VSH-Menue synchronisieren */
    fd = sceIoOpen("ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd >= 0) {
        char extra[64];
        int en = snprintf(extra, sizeof(extra), "always, fsdrv:%s, on\n", fs_s[g_sm_fs_drv]);
        if (en > 0) sceIoWrite(fd, extra, (size_t)en);
        sceIoClose(fd);
    }
    sceIoSync("ms0:", 0);
    snprintf(g_toast, sizeof(g_toast), "MS0-Treiber gewechselt: %s (wirkt nach Restart VSH)", fs_n[g_sm_fs_drv]);
}

static void run_cache_cleaner(void) {
    int rem = 0;
    const char *t[5] = { "ms0:/PSP_DEBUG_LOG.txt", "ms0:/PSP_CRASH_DUMP.txt", "ms0:/MUSIC/waveos_now.txt",
                         "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/last_reply.txt", "ms0:/seplugins/vsh.txt" };
    for (int i = 0; i < 5; ++i) if (sceIoRemove(t[i]) >= 0) rem++;
    sceIoSync("ms0:", 0);
    snprintf(g_toast, sizeof(g_toast), "Cache-Cleaner: %d temporaere Dateien bereinigt!", rem);
}

int main(void) {
    setup_callbacks();
    ui_init_2026();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    load_all_ark_plugins();
    load_sm_fs_driver();
    scan_llm_models();

    int tab = 0; /* 0=Diagnose, 1=Plugins, 2=KI-Modell, 3=Cleaner, 4=HW-Labor, 5=Beenden */
    int p_cur = 0;
    const char *tabs[6] = { "System-Diagnose", "ARK-5 Plugins", "KI-Modell (.fhq4)", "Cache-Cleaner", "LCD & HW-Labor", "Beenden -> XMB" };

    int free_kb = 0, cpu = 222, bus = 111, bat = 100, mv = 4000, tmp = 28;
    long ms_free = 0, ms_tot = 1;
    int st_tick = 0;
    SceCtrlData pad; u32 prev = 0;

    while (!exit_request) {
        if (st_tick == 0) {
            free_kb = (int)(sceKernelTotalFreeMemSize() / 1024);
            cpu = scePowerGetCpuClockFrequency(); bus = scePowerGetBusClockFrequency();
            bat = scePowerGetBatteryLifePercent(); if (bat < 0) bat = 100;
            mv  = scePowerGetBatteryVolt(); tmp = scePowerGetBatteryTemp();
            unsigned int bms[5] = {0}; void *pms = bms;
            if (sceIoDevctl("ms0:", 0x02425818, &pms, sizeof(pms), NULL, 0) >= 0 && bms[3] > 0) {
                ms_free = (long)(((uint64_t)bms[1] * bms[3] * bms[4]) / (1024ULL * 1024ULL));
                ms_tot  = (long)(((uint64_t)bms[0] * bms[3] * bms[4]) / (1024ULL * 1024ULL));
                if (ms_tot <= 0) ms_tot = 1;
            }
        }
        st_tick = (st_tick + 1) % 30;

        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_LTRIGGER) tab = (tab + 5) % 6;
        if (pr & PSP_CTRL_RTRIGGER) tab = (tab + 1) % 6;

        if (tab != 1 && tab != 2) {
            if (pr & PSP_CTRL_UP)   tab = (tab + 5) % 6;
            if (pr & PSP_CTRL_DOWN) tab = (tab + 1) % 6;
        }
        if (tab == 0 && (pr & PSP_CTRL_SQUARE)) {
            cycle_sm_fs_driver();
        }

        if (tab == 1 && g_plug_cnt > 0) {
            if (pr & PSP_CTRL_UP)   p_cur = (p_cur + g_plug_cnt - 1) % g_plug_cnt;
            if (pr & PSP_CTRL_DOWN) p_cur = (p_cur + 1) % g_plug_cnt;
            if (pr & PSP_CTRL_CROSS) { g_plugs[p_cur].enabled ^= 1; save_clean_ark_plugins(); snprintf(g_toast, 64, "Plugin umgeschaltet & gespeichert!"); }
            if (pr & PSP_CTRL_SQUARE) {
                for (int k = p_cur; k + 1 < g_plug_cnt; ++k) g_plugs[k] = g_plugs[k + 1];
                g_plug_cnt--; if (p_cur >= g_plug_cnt && p_cur > 0) p_cur--;
                save_clean_ark_plugins(); snprintf(g_toast, 64, "Plugin-Eintrag geloescht & synchronisiert!");
            }
            if (pr & PSP_CTRL_TRIANGLE) {
                int r = deduplicate_plugins(); if (p_cur >= g_plug_cnt && p_cur > 0) p_cur--;
                save_clean_ark_plugins(); snprintf(g_toast, 64, "Dubletten-Cleaner: %d Duplikate entfernt!", r);
            }
        } else if (tab == 2 && g_model_cnt > 0) {
            if (pr & PSP_CTRL_UP)   g_model_idx = (g_model_idx + g_model_cnt - 1) % g_model_cnt;
            if (pr & PSP_CTRL_DOWN) g_model_idx = (g_model_idx + 1) % g_model_cnt;
            if (pr & PSP_CTRL_CROSS) { save_llm_model(g_models[g_model_idx]); snprintf(g_toast, 64, "KI-Modell aktiv: %.38s", g_models[g_model_idx]); }
        } else if (pr & PSP_CTRL_CROSS) {
            if (tab == 3) run_cache_cleaner();
            else if (tab == 4) { pspDebugScreenInit(); open_hardware_lab(); ui_init_2026(); }
            else if (tab == 5) break;
        }

        /* === 2026 MATERIAL-3 GLASS RENDERING (DOUBLE-BUFFERED, 0% FLACKERN) === */
        ui_fill(0, 0, 480, 272, 0xFF140F0Cu); /* Deep Obsidian-Warm Background */

        /* Top-Header */
        ui_card(8, 6, 464, 26, 0xFF221A16u, 0xFF4A382Eu);
        ui_txt(16, 15, "PSP-1001 SUITE-MANAGER 2026 (v3.0)", 0xFFF8B48Au);
        char top_r[48];
        snprintf(top_r, sizeof(top_r), "%d/%d MHz | %d%% (%dmV)", cpu, bus, bat, mv);
        ui_txt(306, 15, top_r, 0xFF98E6B0u);

        /* Linke Sidebar (Navigation) */
        ui_card(8, 38, 144, 206, 0xFF1D1613u, 0xFF3E2F27u);
        ui_txt(16, 46, "NAVIGATION [L/R]", 0xFFA89890u);
        for (int i = 0; i < 6; ++i) {
            int iy = 62 + i * 28;
            if (i == tab) {
                ui_card(13, iy - 4, 134, 22, 0xFF3D2A20u, 0xFFF8B48Au);
                ui_fill(13, iy - 4, 3, 22, 0xFFF8B48Au);
            }
            ui_txt(22, iy + 3, tabs[i], (i == tab) ? 0xFFFFFFFFu : 0xFFC8B8B0u);
        }

        /* Rechtes Haupt-Panel */
        ui_card(158, 38, 314, 206, 0xFF1D1613u, 0xFF3E2F27u);

        if (tab == 0) {
            ui_txt(168, 47, "SYSTEM-TELEMETRIE", 0xFFF8B48Au);
            const char *fs_labels[3] = { "SONY FAT32", "DRATINI exFAT", "FAT32 TURBO" };
            ui_card(292, 43, 168, 15, 0xFF332620u, 0xFFF8B48Au);
            char fs_pill[32];
            snprintf(fs_pill, sizeof(fs_pill), "[Vi-Eck] %s", fs_labels[g_sm_fs_drv % 3]);
            ui_txt(298, 47, fs_pill, 0xFFF8B48Au);
            char b1[56], b2[56], b3[56];
            snprintf(b1, sizeof(b1), "Freier User-RAM : %d KB / 24576 KB", free_kb);
            ui_txt(168, 64, b1, 0xFFE8E0DCu);
            ui_bar(168, 75, 292, 9, (free_kb * 100) / 24576, 0xFF66E094u);

            snprintf(b2, sizeof(b2), "Akku-Energie    : %d%% (%d mV | %d C)", bat, mv, tmp);
            ui_txt(168, 91, b2, 0xFFE8E0DCu);
            ui_bar(168, 102, 292, 9, bat, (bat > 30) ? 0xFF66B2FFu : 0xFFFF6B6Bu);

            snprintf(b3, sizeof(b3), "Memory Stick    : %ld MB frei / %ld MB", ms_free, ms_tot);
            ui_txt(168, 118, b3, 0xFFE8E0DCu);
            ui_bar(168, 129, 292, 9, (int)((ms_free * 100) / ms_tot), 0xFFF8B48Au);

            const char *mods[5][2] = {
                {"KI-Wissen v29", "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"},
                {"Pro-90M Modell", "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/model_pro_90m.fhq4"},
                {"HD-Stimmen 44k", "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/voice_edge.bin"},
                {"SDR Funk-Wiki", "ms0:/SDR/freq_lists.csv"},
                {"Earth 3D Pro", "ms0:/PSP/GAME/12_PSP_Earth_Pro_3D/EBOOT.PBP"}
            };
            for (int m = 0; m < 5; ++m) {
                int my = 148 + m * 17;
                int ok = file_exists(mods[m][1]);
                ui_card(168, my - 2, 292, 14, 0xFF261E1Au, 0xFF382C26u);
                ui_txt(174, my + 1, mods[m][0], 0xFFE2D8D4u);
                ui_txt(412, my + 1, ok ? "[ OK ]" : "[FEHLT]", ok ? 0xFF66E094u : 0xFFFF6B6Bu);
            }
        } else if (tab == 1) {
            ui_txt(168, 47, "ARK-5 PLUGIN-MANAGER (MS0:/SEPLUGINS)", 0xFFF8B48Au);
            ui_txt(168, 60, "[X] An/Aus  [Vi-Eck] Loeschen  [Tri] 3x-Fix", 0xFFA89890u);
            for (int i = 0; i < g_plug_cnt && i < 8; ++i) {
                int py = 76 + i * 20;
                if (i == p_cur) ui_card(166, py - 2, 296, 17, 0xFF382820u, 0xFFF8B48Au);
                else            ui_card(166, py - 2, 296, 17, 0xFF251D19u, 0xFF362A24u);
                const char *fn = strrchr(g_plugs[i].path, '/'); fn = fn ? (fn + 1) : g_plugs[i].path;
                ui_txt(172, py + 3, g_plugs[i].enabled ? "[AN ]" : "[AUS]", g_plugs[i].enabled ? 0xFF66E094u : 0xFFFF7A7Au);
                ui_txt(210, py + 3, fn, 0xFFFFFFFFu);
                char kb_s[16]; snprintf(kb_s, sizeof(kb_s), "%dKB", g_plugs[i].size_kb);
                ui_txt(424, py + 3, kb_s, 0xFFB8A8A0u);
            }
        } else if (tab == 2) {
            ui_txt(168, 47, "OFFLINE-KI SPRACHMODELL (.FHQ4)", 0xFFF8B48Au);
            ui_txt(168, 62, "Waehle Modell ([Oben/Unten], [X]=Aktivieren):", 0xFFA89890u);
            ui_card(168, 184, 292, 48, 0xFF251D19u, 0xFF4A382Eu);
            ui_txt(176, 192, "Wissensbank: 1.699 Fakten (v29 + Funk-Wiki)", 0xFF66E094u);
            ui_txt(176, 206, "Audio-Studio: 6.899 Clips @ 44.1 kHz (Katja/Conrad)", 0xFF88E8FFu);
            ui_txt(176, 220, "SDR & Agent: 2.500 Frequenzen + ms0:/INBOX Daemon", 0xFFF8B48Au);
            if (g_model_cnt == 0) ui_txt(168, 90, "Keine .fhq4 Dateien in KI-Ordner gefunden.", 0xFFFF8888u);
            for (int i = 0; i < g_model_cnt; ++i) {
                int my = 82 + i * 22;
                ui_card(168, my - 2, 292, 18, (i == g_model_idx) ? 0xFF382820u : 0xFF251D19u, (i == g_model_idx) ? 0xFFF8B48Au : 0xFF362A24u);
                ui_txt(176, my + 3, g_models[i], 0xFFFFFFFFu);
            }
        } else if (tab == 3) {
            ui_txt(168, 47, "SPEICHER- & CACHE-BEREINIGUNG", 0xFFF8B48Au);
            ui_txt(168, 72, "Entfernt temporaere Debug-Logs, Crash-Dumps", 0xFFE0D6D2u);
            ui_txt(168, 86, "und doppelte Legacy-Plugin-Dateien.", 0xFFE0D6D2u);
            ui_card(168, 112, 220, 24, 0xFF3D2A20u, 0xFFF8B48Au);
            ui_txt(180, 120, "[X] Jetzt Caches & Logs bereinigen", 0xFFFFFFFFu);
        } else if (tab == 4) {
            ui_txt(168, 47, "DISPLAY-KALIBRATOR & HARDWARE-LABOR", 0xFFF8B48Au);
            ui_txt(168, 72, "Oeffnet den RGB-Gamma- & Anti-Ghosting-", 0xFFE0D6D2u);
            ui_txt(168, 86, "Kalibrator sowie den Syscon-Akku-Test.", 0xFFE0D6D2u);
            ui_card(168, 112, 230, 24, 0xFF3D2A20u, 0xFFF8B48Au);
            ui_txt(180, 120, "[X] Hardware- & Display-Labor starten", 0xFFFFFFFFu);
        } else {
            ui_txt(168, 47, "SUITE-MANAGER BEENDEN", 0xFFF8B48Au);
            ui_txt(168, 76, "Druecke [X] um zum XMB zurueckzukehren.", 0xFFE0D6D2u);
        }

        /* Footer-Statusleiste */
        ui_card(8, 248, 464, 18, 0xFF221A16u, 0xFF4A382Eu);
        ui_txt(16, 253, g_toast, 0xFFF8B48Au);

        ui_present_2026();
    }

    sceKernelExitGame();
    return 0;
}
