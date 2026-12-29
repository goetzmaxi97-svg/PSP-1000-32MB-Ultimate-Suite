#include <pspkernel.h>
#include <pspge.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <pspiofilemgr.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("PSP_GE_Turbo_2026", 0x1000, 4, 0);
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
static volatile int g_shader_mode = 0; /* 0=Ultra-Realism, 1=Anisotropic Sharp, 2=Atmospheric Depth, 3=Studio Reference */
static volatile int g_dyn_lod_bias = 0;
static volatile int g_osd_frames = 0;
static volatile unsigned int g_cnt_lists = 0;
static volatile unsigned int g_cnt_syncs = 0;

static int (*orig_sceGeListEnQueue)(const void *list, void *stall, int cbid, PspGeListArgs *arg) = NULL;
static int (*orig_sceGeListUpdateStallAddr)(int qid, void *stall) = NULL;
static int (*orig_sceGeDrawSync)(int syncType) = NULL;
static int (*fn_edram_refresh)(int unk0, int unk1, int unk2, int unk3) = NULL;

static void patch_ge_display_list(const void *list, const void *stall) {
    if (!list) return;
    u32 addr = ((u32)list) & 0x1FFFFFFFu;
    if (addr < 0x04000000u || addr >= 0x0A000000u) return;
    volatile u32 *cmd = (volatile u32 *)(addr | 0x40000000u);
    u32 end_addr = stall ? (((u32)stall) & 0x1FFFFFFFu) : (addr + 384 * 4);
    if (end_addr <= addr || (end_addr - addr) > 384 * 4) end_addr = addr + 384 * 4;

    int max_ops = (int)((end_addr - addr) >> 2);
    int mode = g_shader_mode;
    if (mode == 3) return;

    for (int i = 0; i < max_ops; ++i) {
        u32 w = cmd[i];
        u8 op = (u8)(w >> 24);
        if (op == 0x0B || op == 0x0C || op == 0x08 || op == 0x0A) break;

        if (mode == 0) {
            if (op == 0x22u)      cmd[i] = (0x22u << 24) | 1u;          /* Hardware Edge-AA ON */
            else if (op == 0x24u) cmd[i] = (0x24u << 24) | 1u;          /* Hardware Bayer-Dithering ON */
            else if (op == 0xE2u) cmd[i] = (0xE2u << 24) | 0x0082A0u;   /* DITH0 */
            else if (op == 0xE3u) cmd[i] = (0xE3u << 24) | 0x00C6E4u;   /* DITH1 */
            else if (op == 0xE4u) cmd[i] = (0xE4u << 24) | 0x00280Au;   /* DITH2 */
            else if (op == 0xE5u) cmd[i] = (0xE5u << 24) | 0x006C4Eu;   /* DITH3 */
            else if (op == 0xC6u) cmd[i] = (0xC6u << 24) | 0x00000101u; /* Bilinear Mag+Min */
            else if (op == 0xC5u && g_dyn_lod_bias != 0)
                                  cmd[i] = (0xC5u << 24) | (((u32)(g_dyn_lod_bias & 0xFF)) << 16);
            else if (op == 0x50u) cmd[i] = (0x50u << 24) | 1u;          /* Smooth Gouraud */
            else if (op == 0x5Bu) cmd[i] = (0x5Bu << 24) | 0x41C00000u; /* Specular 24.0 */
            else if (op == 0x58u) cmd[i] = (0x58u << 24) | 0x00DCE6F2u; /* D65 Studio Glanz */
        } else if (mode == 1) {
            if (op == 0x22u)      cmd[i] = (0x22u << 24) | 1u;
            else if (op == 0x24u) cmd[i] = (0x24u << 24) | 1u;
            else if (op == 0xC6u) cmd[i] = (0xC6u << 24) | 0x00000105u;
            else if (op == 0xC5u) {
                int bias = (g_dyn_lod_bias > 0) ? 0 : -24;
                cmd[i] = (0xC5u << 24) | (((u32)(bias & 0xFF)) << 16);
            }
        } else if (mode == 2) {
            if (op == 0x22u)      cmd[i] = (0x22u << 24) | 1u;
            else if (op == 0x24u) cmd[i] = (0x24u << 24) | 1u;
            else if (op == 0xC6u) cmd[i] = (0xC6u << 24) | 0x00000101u;
            else if (op == 0x50u) cmd[i] = (0x50u << 24) | 1u;
            else if (op == 0x26u) cmd[i] = (0x26u << 24) | 1u;
            else if (op == 0xCFu) cmd[i] = (0xCFu << 24) | 0x00C8B8A8u;
        }
    }
}

static int hooked_sceGeListEnQueue(const void *list, void *stall, int cbid, PspGeListArgs *arg) {
    g_cnt_lists++;
    patch_ge_display_list(list, stall);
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

static void draw_shader_pill(void) {
    if (g_osd_frames <= 0) return;
    g_osd_frames--;
    void *fb = NULL; int bw = 0, pfmt = 0;
    if (sceDisplayGetFrameBuf(&fb, &bw, &pfmt, 0) < 0 || !fb || bw <= 0) return;
    u32 addr = (u32)fb | 0x40000000u;
    u32 accent[4] = { 0xFF38BDF8u, 0xFF34D399u, 0xFFF8B48Au, 0xFF94A3B8u };
    u32 col = accent[g_shader_mode & 3];
    for (int y = 6; y < 18; ++y) {
        for (int x = 8; x < 146; ++x) {
            if (pfmt == 3) ((u32 *)addr)[y * bw + x] = (y == 6 || y == 17 || x == 8 || x == 145) ? col : 0xFF0B1324u;
            else           ((u16 *)addr)[y * bw + x] = (y == 6 || y == 17 || x == 8 || x == 145) ? 0x3DFBu : 0x08A4u;
        }
    }
    int seg_w = 28 * ((g_shader_mode & 3) + 1);
    for (int y = 10; y < 14; ++y)
        for (int x = 14; x < 14 + seg_w; ++x)
            if (pfmt == 3) ((u32 *)addr)[y * bw + x] = col;
            else           ((u16 *)addr)[y * bw + x] = 0x3DFBu;
}

static int ge_turbo_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(1400000);
    install_ge_hooks();

    int cbid = sceKernelCreateCallback("ge_turbo_pwr", pwr_cb, NULL);
    if (cbid >= 0) scePowerRegisterCallback(-1, cbid);

    int tick = 0;
    SceCtrlData pad; u32 prev = 0;
    while (g_running) {
        if (g_reinit_edram && fn_edram_refresh) {
            fn_edram_refresh(0, 1, 2, 0);
            g_reinit_edram = 0;
        }

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (((pad.Buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) == (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) && (pr & PSP_CTRL_DOWN)) {
            g_shader_mode = (g_shader_mode + 1) & 3;
            g_osd_frames = 24;
        }
        if (g_osd_frames > 0) draw_shader_pill();

        if (++tick >= 20) {
            tick = 0;
            unsigned int lists = g_cnt_lists;
            unsigned int syncs = g_cnt_syncs;
            g_cnt_lists = 0; g_cnt_syncs = 0;

            unsigned int fps = (syncs > 60) ? 60 : syncs;
            unsigned int load = (lists * 100) / 120;
            if (load > 100) load = 100;
            if (fps > 0 && load < (fps * 100) / 60) load = (fps * 100) / 60;

            if (fps >= 10 && fps < 26 && lists > 25) g_dyn_lod_bias = 16;
            else if (fps >= 29) g_dyn_lod_bias = 0;

            volatile GeTelemetry *t = GE_TELEM_PTR;
            t->magic    = 0x36324547u;
            t->ge_fps   = fps;
            t->ge_load  = load;
            t->ge_lists = lists;

            int cpu = scePowerGetCpuClockFrequency();
            int bus = scePowerGetBusClockFrequency();
            if (lists >= 15 || syncs >= 10) {
                if (cpu >= 333 && bus < (cpu / 2)) scePowerSetBusClockFrequency(cpu / 2);
            }
        }
        sceKernelDelayThread(50000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int thid = sceKernelCreateThread("ge_turbo_th", ge_turbo_thread, 0x34, 0x1000, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_running = 0;
    return 0;
}
