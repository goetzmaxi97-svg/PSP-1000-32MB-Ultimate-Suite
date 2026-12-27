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

PSP_MODULE_INFO("PSP_Suite_Manager_2026", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define printf pspDebugScreenPrintf
#define KI_DIR "ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE"
#define BROWSER_DIR "ms0:/PSP/GAME/CAT_02_Internet & Browser/TILEFINCH"

static int exit_request = 0;

static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    exit_request = 1;
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static int setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
    return thid;
}

static int file_exists(const char *path) {
    SceIoStat st;
    return (sceIoGetstat(path, &st) >= 0);
}

static void run_suite_check(void) {
    pspDebugScreenClear();
    printf("=== PSP-1001 2026 SUITE-DIAGNOSE ===\n\n");
    printf("Freier User-RAM : %u KB\n", (unsigned)(sceKernelTotalFreeMemSize() / 1024));
    printf("CPU / Bus Takt  : %d / %d MHz\n", scePowerGetCpuClockFrequency(), scePowerGetBusClockFrequency());
    printf("Akku-Status     : %d%% (~%d Min | %d C)\n\n",
           scePowerGetBatteryLifePercent(), scePowerGetBatteryLifeTime(), scePowerGetBatteryTemp());

    const char *checks[8][2] = {
        {"ARK-5 Lite32 Core", "ms0:/PSP/SAVEDATA/ARK_01234/FLASH0.ARK"},
        {"ARK-5 Settings",    "ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT"},
        {"Copilot Overlay",   "ms0:/seplugins/psp_ki_vsh.prx"},
        {"Category Lite DE",  "ms0:/seplugins/category_lite.prx"},
        {"KI-Assistent DE",   KI_DIR "/EBOOT.PBP"},
        {"Wissensdatenbank",  KI_DIR "/wissen.bin"},
        {"Edge-TTS Stimme",   KI_DIR "/voice_edge.bin"},
        {"Tilefinch 2026",    BROWSER_DIR "/EBOOT.PBP"}
    };

    for (int i = 0; i < 8; ++i) {
        printf("  [%-18s] : %s\n", checks[i][0], file_exists(checks[i][1]) ? "OK" : "FEHLT!");
    }
    printf("\nDruecke [O] fuer Zurueck...");
}

static void clean_temp_caches(void) {
    pspDebugScreenClear();
    printf("=== SPEICHER- & CACHE-CLEANER ===\n\n");
    int removed = 0;
    const char *temps[4] = {
        KI_DIR "/copilot_ctx.txt",
        KI_DIR "/last_reply.txt",
        KI_DIR "/shared_reply.txt",
        BROWSER_DIR "/cache.dat"
    };
    for (int i = 0; i < 4; ++i) {
        if (sceIoRemove(temps[i]) >= 0) {
            printf("Geloescht: %s\n", temps[i]);
            removed++;
        }
    }
    sceIoSync("ms0:", 0);
    printf("\nFertig! %d temporaere Dateien bereinigt.\n", removed);
    printf("Freier User-RAM: %u KB\n", (unsigned)(sceKernelTotalFreeMemSize() / 1024));
    printf("\nDruecke [O] fuer Zurueck...");
}

static void sync_ntp_time(void) {
    pspDebugScreenClear();
    printf("=== 2026 NTP ZEIT-SYNCHRONISATION ===\n\n");
    if (!sceWlanGetSwitchState()) {
        printf("WLAN-Schalter ist AUS! Bitte links einschalten.\n");
        printf("\nDruecke [O] fuer Zurueck...");
        return;
    }

    sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
    sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
    sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
    sceNetInetInit();
    sceNetResolverInit();
    sceNetApctlInit(0x8000, 48);

    printf("Verbinde mit WLAN-Profil 1...\n");
    if (sceNetApctlConnect(1) >= 0) {
        int state = 0, tries = 0;
        while (tries < 60 && !exit_request) {
            sceNetApctlGetState(&state);
            if (state == PSP_NET_APCTL_STATE_GOT_IP) break;
            sceKernelDelayThread(250000);
            tries++;
        }

        if (state == PSP_NET_APCTL_STATE_GOT_IP) {
            printf("Verbunden! Frage Zeitserver (pool.ntp.org / 129.6.15.28)...\n");
            int sock = sceNetInetSocket(AF_INET, SOCK_DGRAM, 0);
            if (sock >= 0) {
                struct timeval tv = { .tv_sec = 4, .tv_usec = 0 };
                sceNetInetSetsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

                struct sockaddr_in sa;
                memset(&sa, 0, sizeof(sa));
                sa.sin_family = AF_INET;
                sa.sin_port = htons(123);
                sa.sin_addr.s_addr = inet_addr("129.6.15.28");

                unsigned char pkt[48];
                memset(pkt, 0, sizeof(pkt));
                pkt[0] = 0x1B;

                sceNetInetSendto(sock, pkt, sizeof(pkt), 0, (struct sockaddr *)&sa, sizeof(sa));
                socklen_t slen = sizeof(sa);
                if (sceNetInetRecvfrom(sock, pkt, sizeof(pkt), 0, (struct sockaddr *)&sa, &slen) == 48) {
                    unsigned int secs = ((unsigned int)pkt[40] << 24) | ((unsigned int)pkt[41] << 16) |
                                        ((unsigned int)pkt[42] << 8)  | (unsigned int)pkt[43];
                    if (secs > 2208988800u) {
                        u64 unix_t = (u64)(secs - 2208988800u) + 3600u;
                        pspTime pt;
                        sceRtcSetTime64_t(&pt, unix_t);
                        sceRtcSetCurrentClockLocalTime(&pt);
                        printf("Uhrzeit erfolgreich auf 2026 synchronisiert!\n");
                        printf("Neues Datum: %02d.%02d.%04d %02d:%02d:%02d\n",
                               pt.day, pt.month, pt.year, pt.hour, pt.minutes, pt.seconds);
                    }
                } else {
                    printf("Zeitserver-Timeout (UDP 123 blockiert).\n");
                }
                sceNetInetClose(sock);
            }
            sceNetApctlDisconnect();
        } else {
            printf("WLAN-Verbindung fehlgeschlagen (Status %d).\n", state);
        }
    }

    sceNetApctlTerm();
    sceNetResolverTerm();
    sceNetInetTerm();
    sceNetTerm();
    sceUtilityUnloadNetModule(PSP_NET_MODULE_INET);
    sceUtilityUnloadNetModule(PSP_NET_MODULE_COMMON);
    printf("\nDruecke [O] fuer Zurueck...");
}

static void switch_llm_model(void) {
    pspDebugScreenClear();
    printf("=== KI-MODELL UMSCHALTER (.fhq4) ===\n\n");
    SceUID dfd = sceIoDopen(KI_DIR);
    if (dfd < 0) {
        printf("KI-Ordner nicht gefunden.\n\nDruecke [O] fuer Zurueck...");
        return;
    }

    char models[8][64];
    int count = 0;
    SceIoDirent ent;
    memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0 && count < 8) {
        size_t l = strlen(ent.d_name);
        if (l > 5 && strcmp(ent.d_name + l - 5, ".fhq4") == 0) {
            snprintf(models[count++], 64, "%s", ent.d_name);
        }
    }
    sceIoDclose(dfd);

    if (count == 0) {
        printf("Keine .fhq4 Modelle gefunden.\n\nDruecke [O] fuer Zurueck...");
        return;
    }

    int idx = 0;
    SceCtrlData pad;
    u32 prev = 0;
    while (!exit_request) {
        pspDebugScreenSetXY(0, 2);
        printf("Waehle aktives Sprachmodell ([Oben/Unten], [X]=Speichern, [O]=Abbruch):\n\n");
        for (int i = 0; i < count; ++i) {
            printf("  %s %s\n", (i == idx) ? "->" : "  ", models[i]);
        }
        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev;
        prev = pad.Buttons;
        if (pr & PSP_CTRL_UP)     idx = (idx + count - 1) % count;
        if (pr & PSP_CTRL_DOWN)   idx = (idx + 1) % count;
        if (pr & PSP_CTRL_CIRCLE) return;
        if (pr & PSP_CTRL_CROSS) {
            SceUID fd = sceIoOpen(KI_DIR "/llmpsp_config.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
            if (fd >= 0) {
                char line[96];
                int n = snprintf(line, sizeof(line), "model = %s\r\n", models[idx]);
                sceIoWrite(fd, line, n);
                sceIoClose(fd);
                sceIoSync("ms0:", 0);
                printf("\nGespeichert: %s\nDruecke [O] fuer Zurueck...", models[idx]);
                return;
            }
        }
        sceDisplayWaitVblankStart();
    }
}

int main(void) {
    setup_callbacks();
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    int sel = 0, in_sub = 0;
    const char *items[5] = {
        "1. Komplett-Diagnose (RAM, Akku, ARK-5, KI, Browser)",
        "2. 2026 NTP Zeit-Synchronisation (fuer TLS 1.3)",
        "3. KI-Sprachmodell wechseln (.fhq4)",
        "4. Temporaere Caches & Logs bereinigen",
        "5. Beenden (Zurueck ins XMB)"
    };

    SceCtrlData pad;
    u32 prev = 0;

    while (!exit_request) {
        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        if (!in_sub) {
            pspDebugScreenSetXY(0, 0);
            printf("====================================================\n");
            printf("     PSP-1001 2026 SUITE-MANAGER (32 MB EDITION)    \n");
            printf("====================================================\n\n");
            for (int i = 0; i < 5; ++i) {
                printf("  %s %s\n\n", (i == sel) ? ">>" : "  ", items[i]);
            }
            printf("----------------------------------------------------\n");
            printf("  [Oben/Unten] Waehlen   |   [X] Ausfuehren\n");

            if (pr & PSP_CTRL_UP)   sel = (sel + 4) % 5;
            if (pr & PSP_CTRL_DOWN) sel = (sel + 1) % 5;
            if (pr & PSP_CTRL_CROSS) {
                if (sel == 0) { in_sub = 1; run_suite_check(); }
                else if (sel == 1) { in_sub = 1; sync_ntp_time(); }
                else if (sel == 2) { in_sub = 1; switch_llm_model(); }
                else if (sel == 3) { in_sub = 1; clean_temp_caches(); }
                else if (sel == 4) { break; }
            }
        } else {
            if (pr & PSP_CTRL_CIRCLE) {
                in_sub = 0;
                pspDebugScreenClear();
            }
        }
        sceDisplayWaitVblankStart();
    }

    sceKernelExitGame();
    return 0;
}
