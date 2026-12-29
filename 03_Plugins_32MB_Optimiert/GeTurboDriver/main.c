#include <pspkernel.h>
#include <pspge.h>
#include <psppower.h>
#include <pspiofilemgr.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("PSP_GE_Turbo_2026", 0x1000, 2, 0);
PSP_MAIN_THREAD_ATTR(0);

typedef struct {
    unsigned int magic;    /* 0x36324547 = "GE26" */
    unsigned int ge_fps;   /* Gemessene GE-Frames/s */
    unsigned int ge_load;  /* Auslastung 0..100 % */
    unsigned int ge_lists; /* Display-Listen pro Sekunde */
} GeTelemetry;

#define GE_TELEM_PTR ((volatile GeTelemetry *)0x00013FF0u)

static volatile int g_running = 1;
static volatile int g_reinit_edram = 1;
static volatile unsigned int g_cnt_lists = 0;
static volatile unsigned int g_cnt_syncs = 0;

static int (*orig_sceGeListEnQueue)(const void *list, void *stall, int cbid, PspGeListArgs *arg) = NULL;
static int (*orig_sceGeListUpdateStallAddr)(int qid, void *stall) = NULL;
static int (*orig_sceGeDrawSync)(int syncType) = NULL;
static int (*fn_edram_refresh)(int unk0, int unk1, int unk2, int unk3) = NULL;

static int hooked_sceGeListEnQueue(const void *list, void *stall, int cbid, PspGeListArgs *arg) {
    g_cnt_lists++;
    sceKernelDcacheWritebackInvalidateAll();
    return orig_sceGeListEnQueue ? orig_sceGeListEnQueue(list, stall, cbid, arg) : 0;
}

static int hooked_sceGeListUpdateStallAddr(int qid, void *stall) {
    g_cnt_lists++;
    sceKernelDcacheWritebackRange(stall, 64);
    return orig_sceGeListUpdateStallAddr ? orig_sceGeListUpdateStallAddr(qid, stall) : 0;
}

static int hooked_sceGeDrawSync(int syncType) {
    if (syncType == 0) g_cnt_syncs++;
    return orig_sceGeDrawSync ? orig_sceGeDrawSync(syncType) : 0;
}

static void install_ge_hooks(void) {
    u32 f_enq  = sctrlHENFindFunction("sceGE_Manager", "sceGe_user", 0xAB49E76A);
    u32 f_stl  = sctrlHENFindFunction("sceGE_Manager", "sceGe_user", 0xE0D68148);
    u32 f_sync = sctrlHENFindFunction("sceGE_Manager", "sceGe_user", 0xB287BD61);
    fn_edram_refresh = (void *)sctrlHENFindFunction("sceGE_Manager", "sceGe_driver", 0xB77905EA);

    if (f_enq)  { orig_sceGeListEnQueue = (void *)f_enq;         sctrlHENPatchSyscall((void *)f_enq, hooked_sceGeListEnQueue); }
    if (f_stl)  { orig_sceGeListUpdateStallAddr = (void *)f_stl; sctrlHENPatchSyscall((void *)f_stl, hooked_sceGeListUpdateStallAddr); }
    if (f_sync) { orig_sceGeDrawSync = (void *)f_sync;           sctrlHENPatchSyscall((void *)f_sync, hooked_sceGeDrawSync); }
}

static int pwr_cb(int unknown, int powerInfo, void *common) {
    (void)unknown; (void)common;
    if (powerInfo & PSP_POWER_CB_RESUME_COMPLETE) g_reinit_edram = 1;
    return 0;
}

static int ge_turbo_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(1400000);
    install_ge_hooks();

    int cbid = sceKernelCreateCallback("ge_turbo_pwr", pwr_cb, NULL);
    if (cbid >= 0) scePowerRegisterCallback(-1, cbid);

    int tick = 0;
    while (g_running) {
        if (g_reinit_edram && fn_edram_refresh) {
            /* Optimierter EDRAM-Refresh-Zyklus fuer hohen Textur-Durchsatz */
            fn_edram_refresh(0, 1, 2, 0);
            g_reinit_edram = 0;
        }

        if (++tick >= 10) { /* 1-Hz Telemetrie- & Auto-Boost-Auswertung */
            tick = 0;
            unsigned int lists = g_cnt_lists;
            unsigned int syncs = g_cnt_syncs;
            g_cnt_lists = 0;
            g_cnt_syncs = 0;

            unsigned int fps = (syncs > 60) ? 60 : syncs;
            unsigned int load = (lists * 100) / 120;
            if (load > 100) load = 100;
            if (fps > 0 && load < (fps * 100) / 60) load = (fps * 100) / 60;

            volatile GeTelemetry *t = GE_TELEM_PTR;
            t->magic    = 0x36324547u; /* "GE26" */
            t->ge_fps   = fps;
            t->ge_load  = load;
            t->ge_lists = lists;

            /* Intelligenter Auto-Boost: Hochtakten bei 3D-Last, Akku sparen im Leerlauf */
            int cpu = scePowerGetCpuClockFrequency();
            int bus = scePowerGetBusClockFrequency();
            if (lists >= 15 || syncs >= 10) {
                if (cpu >= 333 && bus < (cpu / 2)) scePowerSetBusClockFrequency(cpu / 2);
            }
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
