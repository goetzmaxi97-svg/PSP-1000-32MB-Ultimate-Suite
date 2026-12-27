#ifndef HW_LAB_H
#define HW_LAB_H

#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <pspumd.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>

#include <systemctrl.h>
#include "lcd_cal.h"

static int hw_set_brightness(int level) {
    int (*fn)(int, int) = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay_driver", 0x9E3C6DC6);
    if (!fn) fn = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay", 0x9E3C6DC6);
    return fn ? fn(level, 0) : -1;
}

static int hw_get_brightness(int *level) {
    int unk = 0;
    int (*fn)(int *, int *) = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay_driver", 0x31C4BAA8);
    if (!fn) fn = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay", 0x31C4BAA8);
    return fn ? fn(level, &unk) : -1;
}

static int hw_read_idstorage(u16 key, void *buf) {
    int (*fn)(u16, void *) = (void *)sctrlHENFindFunction("sceIdStorage_Service", "sceIdStorage_driver", 0x6FE062D1);
    return fn ? fn(key, buf) : -1;
}

static void run_sd_benchmark(char *out, int out_sz) {
    static u8 buf[256 * 1024] __attribute__((aligned(64)));
    memset(buf, 0x5A, sizeof(buf));
    const char *tmp = "ms0:/PSP/SYSTEM/bench.tmp";
    sceIoMkdir("ms0:/PSP/SYSTEM", 0777);

    u64 t0 = sceKernelGetSystemTimeWide();
    SceUID fd = sceIoOpen(tmp, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) { snprintf(out, out_sz, "SD-Fehler beim Oeffnen!"); return; }
    for (int i = 0; i < 8; ++i) sceIoWrite(fd, buf, sizeof(buf));
    sceIoClose(fd);
    sceIoSync("ms0:", 0);
    u64 t1 = sceKernelGetSystemTimeWide();

    fd = sceIoOpen(tmp, PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        for (int i = 0; i < 8; ++i) sceIoRead(fd, buf, sizeof(buf));
        sceIoClose(fd);
    }
    u64 t2 = sceKernelGetSystemTimeWide();
    sceIoRemove(tmp);

    double w_sec = (double)(t1 - t0) / 1000000.0;
    double r_sec = (double)(t2 - t1) / 1000000.0;
    double w_mbs = (w_sec > 0.001) ? (2.0 / w_sec) : 0.0;
    double r_mbs = (r_sec > 0.001) ? (2.0 / r_sec) : 0.0;
    snprintf(out, out_sz, "SD 4-Bit Speed: Lesen %.2f MB/s | Schreiben %.2f MB/s", r_mbs, w_mbs);
}

static void backup_idstorage(char *out, int out_sz) {
    sceIoMkdir("ms0:/PSP/SYSTEM", 0777);
    SceUID fd = sceIoOpen("ms0:/PSP/SYSTEM/IDStorage_Backup.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) { snprintf(out, out_sz, "Backup-Datei konnte nicht erstellt werden!"); return; }
    u8 leaf[512];
    int ok_cnt = 0;
    for (u16 k = 0; k < 0x0140; ++k) {
        memset(leaf, 0, sizeof(leaf));
        if (hw_read_idstorage(k, leaf) >= 0) ok_cnt++;
        sceIoWrite(fd, leaf, sizeof(leaf));
    }
    sceIoClose(fd);
    sceIoSync("ms0:", 0);
    snprintf(out, out_sz, "IDStorage Backup OK (%d/320 Keys -> ms0:/PSP/SYSTEM/)", ok_cnt);
}

static void open_hardware_lab(void) {
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    int lcd_boost = 0, umd_off = 0, deadzone = 12;
    char msg[72] = "Hardware-Labor bereit | [X]LCD [O]UMD [[]SD [/\\]Keys [START]Zurueck";
    SceCtrlData pad; u32 prev = 0;

    while (1) {
        pspDebugScreenSetXY(0, 0);
        int volt = scePowerGetBatteryVolt();
        int temp = scePowerGetBatteryTemp();
        int pct  = scePowerGetBatteryLifePercent();
        int rem  = scePowerGetBatteryRemainCapacity();
        int ful  = scePowerGetBatteryFullCapacity();
        int cur_br = 68;
        hw_get_brightness(&cur_br);

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        pspDebugScreenPrintf("====================================================================\n");
        pspDebugScreenPrintf("  PSP-1001 HARDWARE-LABOR & SILIZIUM-DIAGNOSE (SuiteManager v2.0)\n");
        pspDebugScreenPrintf("====================================================================\n");
        pspDebugScreenPrintf("  Syscon Akku : %d%% | %d mV | %d C | %d / %d mAh\n", pct, volt, temp, rem, ful);
        pspDebugScreenPrintf("  LCD-Licht   : Stufe %d / 100 (%s)\n", cur_br, lcd_boost ? "100% SONNENLICHT-BOOST" : "Standard");
        pspDebugScreenPrintf("  UMD-Drive   : %s\n", umd_off ? "ABGESCHALTET (Stromspar-Modus)" : "Bereit / Aktiv");
        pspDebugScreenPrintf("--------------------------------------------------------------------\n");
        pspDebugScreenPrintf("  ANALOG-STICK DRIFT-TESTER & KALIBRATOR:\n");
        pspDebugScreenPrintf("    Live X/Y  : X = %3d (Mitte 128) | Y = %3d (Mitte 128)\n", pad.Lx, pad.Ly);
        pspDebugScreenPrintf("    Drift     : dX = %+4d | dY = %+4d | Totzone = %d\n", (int)pad.Lx - 128, (int)pad.Ly - 128, deadzone);
        pspDebugScreenPrintf("--------------------------------------------------------------------\n");
        pspDebugScreenPrintf("  [X]   100%% Sonnenlicht-LCD-Boost umschalten (68 <-> 100)\n");
        pspDebugScreenPrintf("  [O]   UMD-Laufwerk stromlos schalten (Akku sparen)\n");
        pspDebugScreenPrintf("  [[]   4-Bit SD-Karten Speed-Benchmark (Lesen/Schreiben)\n");
        pspDebugScreenPrintf("  [/\\]  1-Klick IDStorage & NAND-Keys Backup sichern\n");
        pspDebugScreenPrintf("  [L/R] Analog-Stick Totzone anpassen (-/+)\n");
        pspDebugScreenPrintf("  [SELECT] Sharp-TFT LCD-Kalibrator & Testbild oeffnen\n");
        pspDebugScreenPrintf("  [START]  Zurueck zum SuiteManager Hauptmenue\n");
        pspDebugScreenPrintf("--------------------------------------------------------------------\n");
        pspDebugScreenPrintf("  > %-64.64s\n", msg);

        if (pr & PSP_CTRL_SELECT) { open_lcd_calibrator(); }
        if (pr & PSP_CTRL_START) break;
        if (pr & PSP_CTRL_CROSS) {
            lcd_boost = !lcd_boost;
            hw_set_brightness(lcd_boost ? 100 : 68);
            snprintf(msg, sizeof(msg), "LCD-Helligkeit auf %d%% gesetzt!", lcd_boost ? 100 : 68);
        }
        if (pr & PSP_CTRL_CIRCLE) {
            umd_off = 1;
            sceUmdDeactivate(1, "disc0:");
            snprintf(msg, sizeof(msg), "UMD-Laser & Motor stromlos geschaltet!");
        }
        if (pr & PSP_CTRL_SQUARE) {
            pspDebugScreenSetXY(0, 17);
            pspDebugScreenPrintf("  > Teste SD-Karte (2 MB Read/Write)... Bitte warten...            \n");
            run_sd_benchmark(msg, sizeof(msg));
        }
        if (pr & PSP_CTRL_TRIANGLE) {
            backup_idstorage(msg, sizeof(msg));
        }
        if (pr & PSP_CTRL_LTRIGGER && deadzone > 4) {
            deadzone -= 2;
            sceCtrlSetIdleCancelThreshold(deadzone, deadzone);
            snprintf(msg, sizeof(msg), "Analog-Stick Totzone auf %d gesetzt", deadzone);
        }
        if (pr & PSP_CTRL_RTRIGGER && deadzone < 40) {
            deadzone += 2;
            sceCtrlSetIdleCancelThreshold(deadzone, deadzone);
            snprintf(msg, sizeof(msg), "Analog-Stick Totzone auf %d gesetzt", deadzone);
        }
        sceDisplayWaitVblankStart();
    }
    pspDebugScreenClear();
}

#endif
