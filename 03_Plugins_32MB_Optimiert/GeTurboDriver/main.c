#include <pspkernel.h>
#include <pspge.h>
#include <psppower.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <systemctrl.h>
#include <string.h>
#include <stdio.h>

PSP_MODULE_INFO("PSP_GE_Turbo_2026", 0x1000, 1, 0);
PSP_MAIN_THREAD_ATTR(0);

static volatile int g_running = 1;
static volatile unsigned int g_ge_syncs = 0;

/* Direkte Hardware-Register der PSP Graphics Engine (0xBD400000) */
#define GE_REG_CTRL   (*(volatile unsigned int *)0xBD400100u)
#define GE_REG_STATUS (*(volatile unsigned int *)0xBD400104u)

static int (*orig_sceGeListEnQueue)(const void *list, void *stall, int cbid, PspGeListArgs *arg) = NULL;

static int hooked_sceGeListEnQueue(const void *list, void *stall, int cbid, PspGeListArgs *arg) {
    g_ge_syncs++;
    /* Uncached-Flush sicherstellen, damit die GE ohne Cache-Stall sofort startet */
    sceKernelDcacheWritebackInvalidateAll();
    if (orig_sceGeListEnQueue) {
        return orig_sceGeListEnQueue(list, stall, cbid, arg);
    }
    return 0;
}

static void install_ge_hooks(void) {
    u32 fn_addr = sctrlHENFindFunction("sceGE_Manager", "sceGe_user", 0xAB49E76A);
    if (fn_addr) {
        orig_sceGeListEnQueue = (void *)fn_addr;
        sctrlHENPatchSyscall((void *)fn_addr, hooked_sceGeListEnQueue);
    }
}

static int ge_turbo_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(1500000);
    install_ge_hooks();

    int tick = 0;
    while (g_running) {
        /* Haelt Bus-/GE-Takt stabil hoch (mindestens 166 MHz im Spiel / 221 MHz bei 443 MHz PLL) */
        int cpu = scePowerGetCpuClockFrequency();
        int bus = scePowerGetBusClockFrequency();
        if (cpu >= 333 && bus < 166) {
            scePowerSetBusClockFrequency(cpu / 2);
        }

        /* Alle 3 Sekunden Telemetrie-Status im RAM / optionalem Status-Buffer aktualisieren */
        if (++tick >= 30) {
            tick = 0;
            g_ge_syncs = 0;
        }
        sceKernelDelayThread(100000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int thid = sceKernelCreateThread("ge_turbo_th", ge_turbo_thread, 0x28, 0x1000, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_running = 0;
    return 0;
}
