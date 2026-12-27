#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("ColorLedPulse_2026", 0x1000, 1, 0);
PSP_MAIN_THREAD_ATTR(0);

static volatile int g_running = 1;
static int g_color_mode = 1; /* 0=Aus, 1=Lebendig (PSP-3000), 2=Kino-Kontrast */
static int g_led_pulse  = 1;

static int (*fn_ctrl_led)(int led, int mode) = NULL;
static int (*fn_set_gamma)(int mode, u32 *r, u32 *g, u32 *b) = NULL;

static void resolve_hw_funcs(void) {
    fn_ctrl_led  = (void *)sctrlHENFindFunction("sceSyscon_Service", "sceSyscon_driver", 0x18BFBE65);
    fn_set_gamma = (void *)sctrlHENFindFunction("sceDisplay_Service", "sceDisplay_driver", 0x40F1469C);
}

static void apply_color_boost(int mode) {
    if (!fn_set_gamma) return;
    static u32 r_tbl[32], g_tbl[32], b_tbl[32];
    for (int i = 0; i < 32; ++i) {
        u32 v = (u32)(i * 8 + (i >> 2));
        if (mode == 1) { /* Lebendig (S-Kurve + Sättigungs-Boost) */
            int x = i - 16;
            int boosted = (i * 8) + ((x * (16 - (x < 0 ? -x : x))) >> 4);
            v = (boosted < 0) ? 0 : (boosted > 255 ? 255 : (u32)boosted);
        } else if (mode == 2) { /* Kino-Kontrast */
            int x = i - 16;
            int boosted = (i * 8) + ((x * (16 - (x < 0 ? -x : x))) >> 3);
            v = (boosted < 0) ? 0 : (boosted > 255 ? 255 : (u32)boosted);
        }
        r_tbl[i] = v;
        g_tbl[i] = (mode == 1 && v < 250) ? v + 3 : v;
        b_tbl[i] = (mode == 1 && v < 248) ? v + 5 : v;
    }
    fn_set_gamma(mode > 0 ? 1 : 0, r_tbl, g_tbl, b_tbl);
}

static int check_activity_flag(void) {
    SceIoStat st;
    static SceOff last_ki_sz = -1;
    if (sceIoGetstat("ms0:/PSP/GAME/CAT_01_KI-Assistent/last_reply.txt", &st) >= 0) {
        if (last_ki_sz != -1 && st.st_size != last_ki_sz) {
            last_ki_sz = st.st_size;
            return 2; /* Neue KI-Antwort eingetroffen! */
        }
        last_ki_sz = st.st_size;
    }
    SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_now.txt", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        char buf[16] = {0};
        sceIoRead(fd, buf, 10);
        sceIoClose(fd);
        if (strncmp(buf, "[PLAY]", 6) == 0) return 1; /* WaveOS spielt */
    }
    return 0;
}

static int worker_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(2500000);
    resolve_hw_funcs();
    apply_color_boost(g_color_mode);

    SceCtrlData pad;
    u32 prev = 0;
    int tick = 0, ki_flash = 0;

    while (g_running) {
        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        if ((pad.Buttons & PSP_CTRL_HOME) && (pr & PSP_CTRL_LTRIGGER)) {
            g_color_mode = (g_color_mode + 1) % 3;
            apply_color_boost(g_color_mode);
        }
        if ((pad.Buttons & PSP_CTRL_HOME) && (pr & PSP_CTRL_RTRIGGER)) {
            g_led_pulse = !g_led_pulse;
            if (!g_led_pulse && fn_ctrl_led) {
                fn_ctrl_led(1, 0);
            }
        }

        if ((tick % 10) == 0) {
            apply_color_boost(g_color_mode);
            int act = check_activity_flag();
            if (act == 2) ki_flash = 12;
            if (g_led_pulse && fn_ctrl_led) {
                if (ki_flash > 0) {
                    fn_ctrl_led(1, (ki_flash & 1)); /* Schnelles KI-Signal auf WLAN-LED */
                    ki_flash--;
                } else if (act == 1) {
                    fn_ctrl_led(1, ((tick / 10) & 1)); /* Ruhiger Audio-Puls */
                } else {
                    fn_ctrl_led(1, 0);
                }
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
