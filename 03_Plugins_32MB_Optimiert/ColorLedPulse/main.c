#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <pspinit.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("ColorLedPulse_2026", 0x1000, 1, 4);
PSP_MAIN_THREAD_ATTR(0);

typedef struct {
    char magic[4]; /* "CL26" */
    u8 mode;       /* 0=Aus, 1=Custom/Lebendig, 2=Kino-Kontrast, 3=Nacht-Filter */
    u8 led_pulse;  /* 0/1 */
    s8 r_gain;     /* -20 .. +20 */
    s8 g_gain;     /* -20 .. +20 */
    s8 b_gain;     /* -20 .. +20 */
    u8 contrast;   /* 0 .. 20 */
    u8 ghost_lift; /* 0 .. 8 */
    u8 reserved;
} ColorCfg;

static volatile int g_running = 1;
static volatile int g_reapply_gamma = 1;
static ColorCfg g_cfg = { {'C','L','2','6'}, 1, 1, 0, 2, 6, 8, 3, 0 };

static int (*fn_ctrl_led)(int led, int mode) = NULL;
static int (*fn_set_gamma)(int mode, u32 *r, u32 *g, u32 *b) = NULL;
static int (*fn_set_bright)(int level, int unk) = NULL;
static int (*fn_get_bright)(int *level, int *unk) = NULL;
static int (*fn_hp_exist)(void) = NULL;
static int (*fn_impose_vol)(int vol) = NULL;

static void resolve_hw_funcs(void) {
    fn_ctrl_led   = (void *)sctrlHENFindFunction("sceSyscon_Service", "sceSyscon_driver", 0x18BFBE65);
    fn_set_gamma  = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay_driver", 0x40F1469C);
    fn_set_bright = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay_driver", 0x9E3C6DC6);
    fn_get_bright = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay_driver", 0x31C4BAA8);
    fn_hp_exist   = (void *)sctrlHENFindFunction("sceHprm_Service", "sceHprm_driver", 0x7E69EDA4);
    fn_impose_vol = (void *)sctrlHENFindFunction("sceImpose_Service", "sceImpose_driver", 0x3C318569);
}

static void load_cfg(void) {
    SceUID fd = sceIoOpen("ms0:/seplugins/color_led.cfg", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        ColorCfg tmp;
        if (sceIoRead(fd, &tmp, sizeof(ColorCfg)) == sizeof(ColorCfg) && memcmp(tmp.magic, "CL26", 4) == 0) {
            g_cfg = tmp;
        }
        sceIoClose(fd);
    }
}

static void save_cfg(void) {
    SceUID fd = sceIoOpen("ms0:/seplugins/color_led.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, &g_cfg, sizeof(ColorCfg));
        sceIoClose(fd);
    }
}

static u32 clamp_u8(int v) {
    return (v < 0) ? 0 : (v > 255 ? 255 : (u32)v);
}

static void apply_color_boost(void) {
    if (!fn_set_gamma) return;
    static u32 r_tbl[32], g_tbl[32], b_tbl[32];
    int mode = g_cfg.mode;
    for (int i = 0; i < 32; ++i) {
        int base = i * 8 + (i >> 2);
        if (mode > 0 && i < 3 && g_cfg.ghost_lift > 0) {
            base += ((3 - i) * g_cfg.ghost_lift) / 3;
        }
        int x = i - 16;
        int s_curve = (x * (16 - (x < 0 ? -x : x))) >> 4;
        if (mode == 1) {
            int c = base + ((s_curve * g_cfg.contrast) >> 3);
            r_tbl[i] = clamp_u8(c + (g_cfg.r_gain * i) / 31);
            g_tbl[i] = clamp_u8(c + (g_cfg.g_gain * i) / 31);
            b_tbl[i] = clamp_u8(c + (g_cfg.b_gain * i) / 31);
        } else if (mode == 2) {
            int c = base + s_curve * 2;
            r_tbl[i] = clamp_u8(c); g_tbl[i] = clamp_u8(c); b_tbl[i] = clamp_u8(c);
        } else if (mode == 3) {
            r_tbl[i] = clamp_u8(base);
            g_tbl[i] = clamp_u8((base * 7) >> 3);
            b_tbl[i] = clamp_u8((base * 5) >> 3);
        } else {
            r_tbl[i] = clamp_u8(base); g_tbl[i] = clamp_u8(base); b_tbl[i] = clamp_u8(base);
        }
    }
    fn_set_gamma(mode > 0 ? 1 : 0, r_tbl, g_tbl, b_tbl);
}

static int power_cb(int unknown, int powerInfo, void *common) {
    (void)unknown; (void)common;
    if (powerInfo & PSP_POWER_CB_RESUME_COMPLETE) g_reapply_gamma = 1;
    return 0;
}

static int check_vsh_activity(void) {
    SceIoStat st;
    static SceOff last_ki_sz = -1;
    if (sceIoGetstat("ms0:/PSP/GAME/CAT_01_KI-Assistent/last_reply.txt", &st) >= 0) {
        if (last_ki_sz != -1 && st.st_size != last_ki_sz) { last_ki_sz = st.st_size; return 2; }
        last_ki_sz = st.st_size;
    }
    SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_now.txt", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        char buf[16] = {0};
        sceIoRead(fd, buf, 10);
        sceIoClose(fd);
        if (strncmp(buf, "[PLAY]", 6) == 0) return 1;
    }
    return 0;
}

static int worker_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(2200000);
    resolve_hw_funcs();
    load_cfg();

    int cbid = sceKernelCreateCallback("color_pwr_cb", power_cb, NULL);
    if (cbid >= 0) scePowerRegisterCallback(-1, cbid);

    int is_vsh = (sceKernelInitKeyConfig() == PSP_INIT_KEYCONFIG_VSH);
    int last_hp = fn_hp_exist ? fn_hp_exist() : 1;
    int idle_ticks = 0, dimmed = 0, saved_br = 68;
    SceCtrlData pad; u32 prev = 0;
    int tick = 0, ki_flash = 0;

    while (g_running) {
        if (g_reapply_gamma) {
            load_cfg();
            apply_color_boost();
            g_reapply_gamma = 0;
        }

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        if (pad.Buttons != 0) {
            idle_ticks = 0;
            if (dimmed && fn_set_bright) { fn_set_bright(saved_br, 0); dimmed = 0; }
        } else if (is_vsh) {
            idle_ticks++;
            if (idle_ticks == 450 && !dimmed && fn_set_bright && fn_get_bright) {
                int unk = 0;
                fn_get_bright(&saved_br, &unk);
                if (saved_br > 20) { fn_set_bright(15, 0); dimmed = 1; }
            }
        }

        if (!is_vsh && fn_hp_exist && fn_impose_vol) {
            int cur_hp = fn_hp_exist();
            if (last_hp && !cur_hp) fn_impose_vol(0);
            last_hp = cur_hp;
        }

        if ((pad.Buttons & PSP_CTRL_HOME) && (pr & PSP_CTRL_LTRIGGER)) {
            g_cfg.mode = (g_cfg.mode + 1) % 4;
            save_cfg();
            g_reapply_gamma = 1;
        }
        if ((pad.Buttons & PSP_CTRL_HOME) && (pr & PSP_CTRL_RTRIGGER)) {
            g_cfg.led_pulse = !g_cfg.led_pulse;
            if (!g_cfg.led_pulse && fn_ctrl_led) fn_ctrl_led(1, 0);
            save_cfg();
        }

        if ((tick % 15) == 0 && fn_ctrl_led) {
            if (g_cfg.mode == 3) {
                fn_ctrl_led(0, 0); fn_ctrl_led(1, 0);
            } else if (g_cfg.led_pulse) {
                if (is_vsh) {
                    int act = check_vsh_activity();
                    if (act == 2) ki_flash = 10;
                    if (ki_flash > 0) { fn_ctrl_led(1, (ki_flash & 1)); ki_flash--; }
                    else if (act == 1) fn_ctrl_led(1, ((tick / 15) & 1));
                    else fn_ctrl_led(1, 0);
                }
                int bat = scePowerGetBatteryLifePercent();
                if (bat > 0 && bat <= 15) fn_ctrl_led(0, ((tick / 15) & 1));
            }
        }
        tick++;
        sceKernelDelayThread(100000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int thid = sceKernelCreateThread("color_led_th", worker_thread, 0x30, 0x1000, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_running = 0;
    return 0;
}
