#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("ARK5_Lite32_Updater", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define printf pspDebugScreenPrintf
#define ARK_CORE "ms0:/PSP/SAVEDATA/ARK_01234/FLASH0.ARK"
#define ARK_BAK  "ms0:/PSP/SAVEDATA/ARK_01234/FLASH0.BAK"
#define ARK_NEW  "ms0:/UPDATE/FLASH0.ARK"

static int exit_req = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; exit_req = 1; return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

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
    char status[96] = "Bereit. Lege neue FLASH0.ARK in ms0:/UPDATE/ ab.";
    SceCtrlData pad; u32 prev = 0;

    while (!exit_req) {
        SceIoStat st_cur, st_new, st_bak;
        int has_cur = (sceIoGetstat(ARK_CORE, &st_cur) >= 0);
        int has_new = (sceIoGetstat(ARK_NEW, &st_new) >= 0);
        int has_bak = (sceIoGetstat(ARK_BAK, &st_bak) >= 0);

        pspDebugScreenSetXY(0, 0);
        printf("====================================================\n");
        printf("      ARK-5 LITE32 CFW UPDATER (32 MB EDITION)      \n");
        printf("====================================================\n\n");
        printf("  Aktives FLASH0.ARK : %s (%d KB)\n", has_cur ? "OK" : "FEHLT", has_cur ? (int)(st_cur.st_size / 1024) : 0);
        printf("  Update-Datei       : %s (%d KB)\n", has_new ? "GEFUNDEN" : "Keine in ms0:/UPDATE/", has_new ? (int)(st_new.st_size / 1024) : 0);
        printf("  Sicherheits-Backup : %s (%d KB)\n\n", has_bak ? "VORHANDEN" : "Keins", has_bak ? (int)(st_bak.st_size / 1024) : 0);

        const char *opts[4] = {
            "1. Update installieren (mit automatischem Backup)",
            "2. Nur Backup von FLASH0.ARK erstellen",
            "3. Rollback: Backup (FLASH0.BAK) wiederherstellen",
            "4. Beenden (Zurueck ins XMB)"
        };
        for (int i = 0; i < 4; ++i) printf("  %s %s\n\n", (i == sel) ? ">>" : "  ", opts[i]);
        printf("----------------------------------------------------\n");
        printf("  Status: %s\n", status);

        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_UP)   sel = (sel + 3) % 4;
        if (pr & PSP_CTRL_DOWN) sel = (sel + 1) % 4;
        if (pr & PSP_CTRL_CROSS) {
            if (sel == 0) {
                if (!has_new || st_new.st_size < 32768) snprintf(status, sizeof(status), "Fehler: Keine gueltige ms0:/UPDATE/FLASH0.ARK!");
                else {
                    copy_file(ARK_CORE, ARK_BAK);
                    int w = copy_file(ARK_NEW, ARK_CORE);
                    if (w > 0) snprintf(status, sizeof(status), "Update OK (%d KB)! Bitte SELECT -> RESTART VSH.", w / 1024);
                    else snprintf(status, sizeof(status), "Schreibfehler beim Update!");
                }
            } else if (sel == 1) {
                int w = copy_file(ARK_CORE, ARK_BAK);
                snprintf(status, sizeof(status), w > 0 ? "Backup nach FLASH0.BAK gespeichert." : "Backup fehlgeschlagen!");
            } else if (sel == 2) {
                if (!has_bak) snprintf(status, sizeof(status), "Kein Backup (FLASH0.BAK) vorhanden!");
                else {
                    int w = copy_file(ARK_BAK, ARK_CORE);
                    snprintf(status, sizeof(status), w > 0 ? "Rollback OK! Bitte SELECT -> RESTART VSH." : "Rollback fehlgeschlagen!");
                }
            } else break;
            pspDebugScreenClear();
        }
        sceDisplayWaitVblankStart();
    }
    sceKernelExitGame();
    return 0;
}
