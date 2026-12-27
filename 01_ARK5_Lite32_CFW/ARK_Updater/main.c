#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("ARK5_Lite32_Updater", 0, 1, 3);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define printf pspDebugScreenPrintf
#define ARK_CORE "ms0:/PSP/SAVEDATA/ARK_01234/FLASH0.ARK"
#define ARK_BAK  "ms0:/PSP/SAVEDATA/ARK_01234/FLASH0.BAK"
#define ARK_CFG  "ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT"
#define ARK_CBAK "ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.BAK"
#define ARK_NEW  "ms0:/UPDATE/FLASH0.ARK"

int sceKernelExitVSHVSH(void *param);
static int exit_req = 0;

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; exit_req = 1; return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

static int has_ark_magic(const unsigned char *b, int len) {
    if (len < 16) return 0;
    if (b[0] == 0x05 || b[0] == 0x1F) return 1;
    for (int i = 0; i <= len - 3; ++i)
        if (b[i] == 'A' && b[i+1] == 'R' && b[i+2] == 'K') return 1;
    return 0;
}

static u32 file_crc32_and_valid(const char *path, int *valid_ark) {
    if (valid_ark) *valid_ark = 0;
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return 0;
    static unsigned char buf[16384];
    u32 crc = 0xFFFFFFFFu;
    int r, first = 1;
    while ((r = sceIoRead(fd, buf, sizeof(buf))) > 0) {
        if (first) {
            first = 0;
            if (valid_ark) *valid_ark = has_ark_magic(buf, r);
        }
        for (int i = 0; i < r; ++i) {
            crc ^= buf[i];
            for (int k = 0; k < 8; ++k) crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    sceIoClose(fd);
    return ~crc;
}

static int copy_file(const char *src, const char *dst) {
    SceUID in = sceIoOpen(src, PSP_O_RDONLY, 0777);
    if (in < 0) return -1;
    SceUID out = sceIoOpen(dst, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (out < 0) { sceIoClose(in); return -2; }
    static char buf[16384];
    int r, total = 0;
    while ((r = sceIoRead(in, buf, sizeof(buf))) > 0) {
        if (sceIoWrite(out, buf, r) != r) { sceIoClose(in); sceIoClose(out); return -3; }
        total += r;
    }
    sceIoClose(in);
    sceIoClose(out);
    sceIoSync("ms0:", 0);
    return total;
}

int main(void) {
    int th = sceKernelCreateThread("upd_cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);

    int sel = 0;
    char status[96] = "Bereit. [X] Ausfuehren | [/\\] Direkt VSH-Neustart";
    SceCtrlData pad; u32 prev = 0;

    while (!exit_req) {
        SceIoStat st_cur, st_new, st_bak;
        int has_cur = (sceIoGetstat(ARK_CORE, &st_cur) >= 0);
        int has_new = (sceIoGetstat(ARK_NEW, &st_new) >= 0);
        int has_bak = (sceIoGetstat(ARK_BAK, &st_bak) >= 0);

        pspDebugScreenSetXY(0, 0);
        printf("====================================================\n");
        printf("   ARK-5 LITE32 CFW UPDATER v1.3 (CRC32 & ROLLBACK) \n");
        printf("====================================================\n\n");
        printf("  Aktives FLASH0.ARK : %s (%d KB)\n", has_cur ? "OK" : "FEHLT", has_cur ? (int)(st_cur.st_size / 1024) : 0);
        printf("  Update-Datei       : %s (%d KB)\n", has_new ? "GEFUNDEN" : "Keine in ms0:/UPDATE/", has_new ? (int)(st_new.st_size / 1024) : 0);
        printf("  Sicherheits-Backup : %s (%d KB)\n\n", has_bak ? "VORHANDEN" : "Keins", has_bak ? (int)(st_bak.st_size / 1024) : 0);

        const char *opts[4] = {
            "1. Update installieren (mit Header-Check & Backup)",
            "2. Komplett-Backup erstellen (FLASH0 + SETTINGS)",
            "3. Rollback: Backup wiederherstellen",
            "4. Beenden (Zurueck ins XMB)"
        };
        for (int i = 0; i < 4; ++i) printf("  %s %s\n\n", (i == sel) ? ">>" : "  ", opts[i]);
        printf("----------------------------------------------------\n");
        printf("  Status: %s\n", status);

        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_UP)       sel = (sel + 3) % 4;
        if (pr & PSP_CTRL_DOWN)     sel = (sel + 1) % 4;
        if (pr & PSP_CTRL_TRIANGLE) { sceKernelExitVSHVSH(NULL); break; }
        if (pr & PSP_CTRL_CROSS) {
            if (sel == 0) {
                int bat = scePowerGetBatteryLifePercent();
                int valid = 0;
                u32 crc_src = has_new ? file_crc32_and_valid(ARK_NEW, &valid) : 0;
                if (!scePowerIsPowerOnline() && bat >= 0 && bat < 15) {
                    snprintf(status, sizeof(status), "Abbruch: Akku unter 15%%! Bitte Ladekabel anschliessen.");
                } else if (!has_new || st_new.st_size < 32768 || !valid) {
                    snprintf(status, sizeof(status), "Abbruch: Ungueltige oder beschaedigte FLASH0.ARK!");
                } else {
                    copy_file(ARK_CORE, ARK_BAK);
                    copy_file(ARK_CFG, ARK_CBAK);
                    int w = copy_file(ARK_NEW, ARK_CORE);
                    u32 crc_dst = file_crc32_and_valid(ARK_CORE, NULL);
                    if (w > 0 && crc_src == crc_dst) {
                        sceIoRemove(ARK_NEW);
                        sceIoSync("ms0:", 0);
                        snprintf(status, sizeof(status), "Update OK (CRC %08X)! Druecke [/\\] fuer Neustart.", (unsigned)crc_dst);
                    } else {
                        snprintf(status, sizeof(status), "CRC-Fehler! Bitte Option 3 (Rollback) waehlen.");
                    }
                }
            } else if (sel == 1) {
                int w = copy_file(ARK_CORE, ARK_BAK);
                copy_file(ARK_CFG, ARK_CBAK);
                snprintf(status, sizeof(status), w > 0 ? "Backup (FLASH0 + SETTINGS) erstellt." : "Backup fehlgeschlagen!");
            } else if (sel == 2) {
                if (!has_bak) snprintf(status, sizeof(status), "Kein Backup (FLASH0.BAK) vorhanden!");
                else {
                    int w = copy_file(ARK_BAK, ARK_CORE);
                    copy_file(ARK_CBAK, ARK_CFG);
                    snprintf(status, sizeof(status), w > 0 ? "Rollback OK! Druecke [/\\] fuer Neustart." : "Rollback fehlgeschlagen!");
                }
            } else break;
            pspDebugScreenClear();
        }
        sceDisplayWaitVblankStart();
    }
    sceKernelExitGame();
    return 0;
}
