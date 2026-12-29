#include <pspsdk.h>
#include <pspkernel.h>
#include <pspexception.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <systemctrl.h>
#include <string.h>
#include <stdio.h>
#include "dbg_font.h"

PSP_MODULE_INFO("PSPLiveDebugger", 0x1000, 1, 0);
PSP_NO_CREATE_MAIN_THREAD();

static int g_hud_on = 0, g_shot_flash = 0;
static char g_last_shot[32] = "";

static void draw_hud_bar(const char *txt) {
    void *vram = NULL; int bw = 0, pfmt = 0;
    if (sceDisplayGetFrameBuf(&vram, &bw, &pfmt, 0) < 0 || !vram || bw <= 0) return;
    uint32_t addr = (uint32_t)vram | 0x40000000u;
    for (int y = 0; y < 11; ++y)
        for (int x = 0; x < 480; ++x)
            if (pfmt == 3) ((uint32_t *)addr)[y * bw + x] = 0xEE181410u;
            else           ((uint16_t *)addr)[y * bw + x] = 0x1082u;
    int cx = 6;
    for (int i = 0; txt[i] && cx < 472; ++i) {
        char c = txt[i]; if (c >= 'a' && c <= 'z') c -= 32;
        int idx = (c >= 32 && c <= 90) ? (c - 32) : 0;
        for (int col = 0; col < 5; ++col) {
            unsigned char bits = font5x7[idx][col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1 << row)) {
                    int px = cx + col, py = 2 + row;
                    if (pfmt == 3) ((uint32_t *)addr)[py * bw + px] = 0xFF66FF88u;
                    else           ((uint16_t *)addr)[py * bw + px] = 0x07E0u;
                }
            }
        }
        cx += 6;
    }
}

static void save_universal_bmp(void) {
    void *vram = NULL; int bw = 0, pfmt = 0;
    if (sceDisplayGetFrameBuf(&vram, &bw, &pfmt, 0) < 0 || !vram || bw <= 0) return;
    sceIoMkdir("ms0:/PICTURE", 0777);
    char path[64]; int n = 1;
    for (; n < 999; ++n) {
        snprintf(path, sizeof(path), "ms0:/PICTURE/PSP_DBG_%03d.bmp", n);
        SceUID t = sceIoOpen(path, PSP_O_RDONLY, 0777);
        if (t < 0) break;
        sceIoClose(t);
    }
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    uint8_t hdr[54] = {'B','M',0x36,0xFA,0x05,0,0,0,0,0,54,0,0,0,40,0,0,0,0xE0,0x01,0,0,0x10,0x01,0,0,1,0,24,0,0,0,0,0,0x00,0xFA,0x05,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    sceIoWrite(fd, hdr, 54);
    static uint8_t row_buf[480 * 3];
    uint32_t addr = (uint32_t)vram | 0x40000000u;
    for (int y = 271; y >= 0; --y) {
        for (int x = 0; x < 480; ++x) {
            uint8_t r = 0, g = 0, b = 0;
            if (pfmt == 3) { uint32_t c = ((uint32_t *)addr)[y * bw + x]; r = c & 0xFF; g = (c >> 8) & 0xFF; b = (c >> 16) & 0xFF; }
            else if (pfmt == 0) { uint16_t c = ((uint16_t *)addr)[y * bw + x]; r = ((c & 0x1F) * 255) / 31; g = (((c >> 5) & 0x3F) * 255) / 63; b = (((c >> 11) & 0x1F) * 255) / 31; }
            else { uint16_t c = ((uint16_t *)addr)[y * bw + x]; r = ((c & 0x1F) * 255) / 31; g = (((c >> 5) & 0x1F) * 255) / 31; b = (((c >> 10) & 0x1F) * 255) / 31; }
            row_buf[x * 3 + 0] = b; row_buf[x * 3 + 1] = g; row_buf[x * 3 + 2] = r;
        }
        sceIoWrite(fd, row_buf, sizeof(row_buf));
    }
    sceIoClose(fd);
    snprintf(g_last_shot, sizeof(g_last_shot), "SHOT: PSP_DBG_%03d.BMP", n);
    g_shot_flash = 80;
}

static void fill_box(uint32_t addr, int bw, int pfmt, int x0, int y0, int w, int h, uint32_t c32, uint16_t c16) {
    if (x0 < 0) { w += x0; x0 = 0; }
    if (y0 < 0) { h += y0; y0 = 0; }
    if (x0 + w > 480) w = 480 - x0;
    if (y0 + h > 272) h = 272 - y0;
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x)
            if (pfmt == 3) ((uint32_t *)addr)[y * bw + x] = c32;
            else           ((uint16_t *)addr)[y * bw + x] = c16;
}

static void draw_str5x7(uint32_t addr, int bw, int pfmt, int x0, int y0, const char *txt, uint32_t c32, uint16_t c16) {
    int cx = x0;
    for (int i = 0; txt[i] && cx < 470; ++i) {
        char c = txt[i]; if (c >= 'a' && c <= 'z') c -= 32;
        int idx = (c >= 32 && c <= 90) ? (c - 32) : 0;
        for (int col = 0; col < 5; ++col) {
            unsigned char bits = font5x7[idx][col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1 << row)) {
                    int px = cx + col, py = y0 + row;
                    if (pfmt == 3) ((uint32_t *)addr)[py * bw + px] = c32;
                    else           ((uint16_t *)addr)[py * bw + px] = c16;
                }
            }
        }
        cx += 6;
    }
}

static SceUID g_paused_th[64];
static int g_paused_cnt = 0;

static void usb_pause_vsh(int pause) {
    if (pause && g_paused_cnt == 0) {
        SceUID my_id = sceKernelGetThreadId();
        SceUID ids[64]; int cnt = 0;
        if (sceKernelGetThreadmanIdList(SCE_KERNEL_TMID_Thread, ids, 64, &cnt) >= 0) {
            for (int i = 0; i < cnt && g_paused_cnt < 64; ++i) {
                if (ids[i] == my_id) continue;
                SceKernelThreadInfo info; memset(&info, 0, sizeof(info)); info.size = sizeof(info);
                if (sceKernelReferThreadStatus(ids[i], &info) >= 0) {
                    if (strstr(info.name, "vsh") || strstr(info.name, "Vsh") || strstr(info.name, "Paf") || strstr(info.name, "paf")) {
                        if (sceKernelSuspendThread(ids[i]) >= 0) g_paused_th[g_paused_cnt++] = ids[i];
                    }
                }
            }
        }
    } else if (!pause && g_paused_cnt > 0) {
        for (int i = 0; i < g_paused_cnt; ++i) sceKernelResumeThread(g_paused_th[i]);
        g_paused_cnt = 0;
    }
}

static void draw_round_box_dbg(uint32_t addr, int bw, int pfmt, int x, int y, int w, int h, uint32_t c32, uint16_t c16) {
    if (w < 4 || h < 4) { fill_box(addr, bw, pfmt, x, y, w, h, c32, c16); return; }
    fill_box(addr, bw, pfmt, x + 2, y, w - 4, 1, c32, c16);
    fill_box(addr, bw, pfmt, x + 1, y + 1, w - 2, 1, c32, c16);
    fill_box(addr, bw, pfmt, x, y + 2, w, h - 4, c32, c16);
    fill_box(addr, bw, pfmt, x + 1, y + h - 2, w - 2, 1, c32, c16);
    fill_box(addr, bw, pfmt, x + 2, y + h - 1, w - 4, 1, c32, c16);
}

static void draw_round_card_dbg(uint32_t addr, int bw, int pfmt, int x, int y, int w, int h, uint32_t fill32, uint16_t fill16, uint32_t bord32, uint16_t bord16) {
    draw_round_box_dbg(addr, bw, pfmt, x, y, w, h, bord32, bord16);
    draw_round_box_dbg(addr, bw, pfmt, x + 1, y + 1, w - 2, h - 2, fill32, fill16);
}

static void draw_windows_usb_dialog(int pct, int kbps, unsigned int moved_kb, int eta_sec, const char *fname, int active_xfer) {
    void *fb0 = NULL, *fb1 = NULL; int bw = 0, pfmt = 0;
    sceDisplayGetFrameBuf(&fb0, &bw, &pfmt, 0);
    sceDisplayGetFrameBuf(&fb1, &bw, &pfmt, 1);
    if (!fb0 || bw <= 0) return;

    void *fbs[2] = { fb0, (fb1 && fb1 != fb0) ? fb1 : NULL };
    for (int i = 0; i < 2; ++i) {
        if (!fbs[i]) continue;
        uint32_t addr = (uint32_t)fbs[i] | 0x40000000u;

        /* Kompakte 2026 PlayStation-Glass-Kapsel unten (py=138..246 -> 138px Luft oben!) */
        int wx = 58, wy = 138, ww = 364, wh = 108;

        /* Tiefenschatten & Deep-Midnight Glass Hintergrund */
        draw_round_box_dbg(addr, bw, pfmt, wx + 3, wy + 3, ww, wh, 0xFF040812u, 0x0000u);
        draw_round_card_dbg(addr, bw, pfmt, wx, wy, ww, wh, 0xFF0B1324u, 0x08A4u, 0xFF38BDF8u, 0x3DFBu);

        /* Obere Cyan-Leuchtlinie & Header */
        fill_box(addr, bw, pfmt, wx + 16, wy, 110, 2, 0xFF7DD3FCu, 0x7E9Fu);
        draw_str5x7(addr, bw, pfmt, wx + 14, wy + 10, "PSP USB-TRANSFER // 2026", 0xFF38BDF8u, 0x3DFBu);

        /* Status-Pille oben rechts */
        if (active_xfer) {
            draw_round_card_dbg(addr, bw, pfmt, wx + ww - 74, wy + 7, 62, 15, 0xFF0C3B2Eu, 0x09C5u, 0xFF34D399u, 0x3693u);
            draw_str5x7(addr, bw, pfmt, wx + ww - 61, wy + 11, "AKTIV", 0xFF6EE7B7u, 0x6F36u);
        } else {
            draw_round_card_dbg(addr, bw, pfmt, wx + ww - 74, wy + 7, 62, 15, 0xFF102442u, 0x1128u, 0xFF38BDF8u, 0x3DFBu);
            draw_str5x7(addr, bw, pfmt, wx + ww - 64, wy + 11, "BEREIT", 0xFF7DD3FCu, 0x7E9Fu);
        }

        /* Telemetrie-Zeilen */
        char l1[64], l2[64];
        snprintf(l1, sizeof(l1), "DATEI : %.42s", fname);
        if (active_xfer) {
            snprintf(l2, sizeof(l2), "%d KB/S (%d.%d MB/S)  |  %u KB  |  ETA %02d:%02d",
                     kbps, kbps / 1024, (kbps % 1024) / 103, moved_kb, eta_sec / 60, eta_sec % 60);
        } else {
            snprintf(l2, sizeof(l2), "USB 2.0 HIGH-SPEED  |  WARTE AUF PC-DATEN");
        }
        draw_str5x7(addr, bw, pfmt, wx + 14, wy + 28, l1, 0xFFF8FAFCu, 0xFFFFu);
        draw_str5x7(addr, bw, pfmt, wx + 14, wy + 41, l2, 0xFFBAE6FDu, 0xBF3Fu);

        /* 2026 Electric-Blue / Cyan Fortschrittsbalken */
        int bx = wx + 14, by = wy + 56, bw_bar = ww - 28, bh = 22;
        draw_round_card_dbg(addr, bw, pfmt, bx, by, bw_bar, bh, 0xFF070D1Au, 0x0063u, 0xFF1E3A5Fu, 0x19CBu);
        int fill_w = ((bw_bar - 4) * pct) / 100;
        if (fill_w > 4) {
            draw_round_box_dbg(addr, bw, pfmt, bx + 2, by + 2, fill_w, bh - 4, 0xFF0284C7u, 0x0418u);
            fill_box(addr, bw, pfmt, bx + 4, by + 3, fill_w - 4, 6, 0xFF38BDF8u, 0x3DFBu);
        }
        char pct_s[16];
        snprintf(pct_s, sizeof(pct_s), "%d %%", pct);
        draw_str5x7(addr, bw, pfmt, bx + bw_bar / 2 - 12, by + 8, pct_s, 0xFFFFFFFFu, 0xFFFFu);

        /* Dezente Fusszeile */
        draw_str5x7(addr, bw, pfmt, wx + 14, wy + wh - 15, "[O] TRENNEN   |   FAT-SCHREIBSCHUTZ AKTIV", 0xFF64748Bu, 0x63B1u);
    }
}

static void append_debug_log(const char *tag) {
    if (sceUsbGetState() & PSP_USB_ACTIVATED) return;
    SceUID fd = sceIoOpen("ms0:/PSP_DEBUG_LOG.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd < 0) return;
    int cpu = scePowerGetCpuClockFrequency(), bus = scePowerGetBusClockFrequency();
    int bat = scePowerGetBatteryLifePercent(), mv = scePowerGetBatteryVolt(), tmp = scePowerGetBatteryTemp();
    unsigned int free_kb = (unsigned int)(sceKernelPartitionTotalFreeMemSize(2) / 1024);
    unsigned int max_kb  = (unsigned int)(sceKernelPartitionMaxFreeMemSize(2) / 1024);
    void *vram = NULL; int bw = 0, pfmt = 0;
    sceDisplayGetFrameBuf(&vram, &bw, &pfmt, 0);
    ScePspDateTime dt; memset(&dt, 0, sizeof(dt)); sceRtcGetCurrentClockLocalTime(&dt);
    char line[192];
    int len = snprintf(line, sizeof(line), "[%02d:%02d:%02d] %s | RAM=%uKB (MAX=%uKB) | CPU=%d/%dMHz | BAT=%d%% (%dmV,%dC) | FMT=%d\r\n",
                       dt.hour, dt.minute, dt.second, tag, free_kb, max_kb, cpu, bus, bat, mv, tmp, pfmt);
    if (len > 0) sceIoWrite(fd, line, (size_t)len);
    sceIoClose(fd);
}

static int debugger_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(3000000);
    append_debug_log("BOOT_PLUGIN_ACTIVE");
    SceCtrlData pad; uint32_t prev = 0; int tick_div = 0;
    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if ((pad.Buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) == (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER) && (pr & PSP_CTRL_SELECT)) {
            g_hud_on = !g_hud_on;
            append_debug_log(g_hud_on ? "HUD_ON" : "HUD_OFF");
        }
        if ((pr & PSP_CTRL_NOTE) || ((pad.Buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) == (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER) && (pr & PSP_CTRL_START))) { save_universal_bmp(); append_debug_log(g_last_shot); }
        if (g_hud_on || g_shot_flash > 0) {
            char hud[96];
            if (g_shot_flash > 0) { g_shot_flash--; snprintf(hud, sizeof(hud), "%s SAVED TO MS0:/PICTURE/", g_last_shot); }
            else {
                void *vram = NULL; int bw = 0, pfmt = 0; sceDisplayGetFrameBuf(&vram, &bw, &pfmt, 0);
                snprintf(hud, sizeof(hud), "DBG RAM:%uKB CPU:%dMHZ BAT:%dMV %dC FMT:%d",
                         (unsigned int)(sceKernelPartitionTotalFreeMemSize(2) / 1024), scePowerGetCpuClockFrequency(),
                         scePowerGetBatteryVolt(), scePowerGetBatteryTemp(), pfmt);
            }
            draw_hud_bar(hud);
        }
        /* Windows-USB-Kopierfenster im PSP USB-Modus anzeigen */
        int usb_st = sceUsbGetState();
        if (usb_st & PSP_USB_ACTIVATED) {
            usb_pause_vsh(1);
            static uint64_t last_usb_tick = 0;
            static uint32_t last_free_clusters = 0;
            static int cur_kbps = 0, usb_pct = 0, active_cnt = 0;
            static unsigned int total_moved_kb = 0;
            uint64_t now_t = 0; sceRtcGetCurrentTick(&now_t);
            uint32_t tres = sceRtcGetTickResolution();
            if (tres > 0 && (now_t - last_usb_tick) >= (tres / 4)) {
                last_usb_tick = now_t;
                struct { uint32_t max_cl; uint32_t free_cl; uint32_t sec_per_cl; uint32_t byte_per_sec; } ms_info = {0};
                void *p_info = &ms_info;
                if (sceIoDevctl("ms0:", 0x02425818, &p_info, sizeof(p_info), NULL, 0) >= 0 && ms_info.free_cl > 0) {
                    if (last_free_clusters > 0 && last_free_clusters != ms_info.free_cl) {
                        int diff_cl = (int)last_free_clusters - (int)ms_info.free_cl;
                        if (diff_cl < 0) diff_cl = -diff_cl;
                        unsigned int kb_delta = (unsigned int)(((uint64_t)diff_cl * ms_info.sec_per_cl * ms_info.byte_per_sec) / 1024ULL);
                        cur_kbps = (int)(kb_delta * 4);
                        total_moved_kb += kb_delta;
                        active_cnt = 12;
                        usb_pct += 7; if (usb_pct > 96) usb_pct = 18;
                    } else if (active_cnt > 0) {
                        active_cnt--;
                        if (active_cnt == 0) { usb_pct = 100; cur_kbps = 0; }
                    } else {
                        usb_pct = 0; total_moved_kb = 0;
                    }
                    last_free_clusters = ms_info.free_cl;
                }
            }
            int eta = (cur_kbps > 0) ? (((100 - usb_pct) * 40) / 100) : 0;
            draw_windows_usb_dialog(usb_pct, cur_kbps, total_moved_kb, eta,
                                    (active_cnt > 0) ? "MS0:/PSP/GAME/EBOOT.PBP" : "MS0: MEMORY STICK",
                                    active_cnt > 0);
            SceCtrlData up;
            sceCtrlPeekBufferPositive(&up, 1);
            if (up.Buttons & (PSP_CTRL_CIRCLE | PSP_CTRL_HOME)) {
                usb_pause_vsh(0);
                sceKernelDelayThread(120000);
                sceUsbDeactivate(0x1c8);
                sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0);
                sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
                sceKernelDelayThread(400000);
            }
        } else {
            usb_pause_vsh(0);
        }

        if (++tick_div >= 300) { tick_div = 0; append_debug_log("HEARTBEAT"); }
        if ((usb_st & PSP_USB_ACTIVATED) || g_hud_on || g_shot_flash > 0) {
            sceDisplayWaitVblankStart();
        } else {
            sceKernelDelayThread(20000);
        }
    }
    return 0;
}

static const char *exc_code_name(unsigned int cause) {
    unsigned int code = (cause >> 2) & 0x1F;
    switch (code) {
        case 4:  return "AdEL (Address Error Load / Null-Pointer)";
        case 5:  return "AdES (Address Error Store)";
        case 6:  return "IBE (Instruction Bus Error)";
        case 7:  return "DBE (Data Bus Error)";
        case 8:  return "Sys (Syscall)";
        case 9:  return "Bp (Breakpoint)";
        case 10: return "RI (Reserved Instruction)";
        case 11: return "CpU (Coprocessor Unusable)";
        case 12: return "Ov (Arithmetic Overflow)";
        default: return "Unknown CPU Exception";
    }
}

static void psp_crash_exception_handler(PspDebugRegBlock *regs) {
    if (!regs) return;
    SceUID fd = sceIoOpen("ms0:/PSP_CRASH_DUMP.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd >= 0) {
        ScePspDateTime dt; memset(&dt, 0, sizeof(dt));
        sceRtcGetCurrentClockLocalTime(&dt);
        char buf[640];
        int n = snprintf(buf, sizeof(buf),
            "=== PSP KERNEL CRASH DUMP [%04d-%02d-%02d %02d:%02d:%02d] ===\r\n"
            "Cause : 0x%08X -> %s\r\n"
            "EPC   : 0x%08X | RA: 0x%08X | SP: 0x%08X | BadVAddr: 0x%08X\r\n"
            "Status: 0x%08X | RAM_FREE: %u KB | CPU: %d MHz | BAT: %d mV\r\n"
            "r0-r7 : %08X %08X %08X %08X %08X %08X %08X %08X\r\n"
            "r8-r15: %08X %08X %08X %08X %08X %08X %08X %08X\r\n"
            "r16-23: %08X %08X %08X %08X %08X %08X %08X %08X\r\n"
            "r24-31: %08X %08X %08X %08X %08X %08X %08X %08X\r\n\r\n",
            dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second,
            (unsigned int)regs->cause, exc_code_name((unsigned int)regs->cause),
            (unsigned int)regs->epc, (unsigned int)regs->r[31], (unsigned int)regs->r[29], (unsigned int)regs->badvaddr,
            (unsigned int)regs->status, (unsigned int)(sceKernelPartitionTotalFreeMemSize(2) / 1024),
            scePowerGetCpuClockFrequency(), scePowerGetBatteryVolt(),
            (unsigned int)regs->r[0], (unsigned int)regs->r[1], (unsigned int)regs->r[2], (unsigned int)regs->r[3],
            (unsigned int)regs->r[4], (unsigned int)regs->r[5], (unsigned int)regs->r[6], (unsigned int)regs->r[7],
            (unsigned int)regs->r[8], (unsigned int)regs->r[9], (unsigned int)regs->r[10], (unsigned int)regs->r[11],
            (unsigned int)regs->r[12], (unsigned int)regs->r[13], (unsigned int)regs->r[14], (unsigned int)regs->r[15],
            (unsigned int)regs->r[16], (unsigned int)regs->r[17], (unsigned int)regs->r[18], (unsigned int)regs->r[19],
            (unsigned int)regs->r[20], (unsigned int)regs->r[21], (unsigned int)regs->r[22], (unsigned int)regs->r[23],
            (unsigned int)regs->r[24], (unsigned int)regs->r[25], (unsigned int)regs->r[26], (unsigned int)regs->r[27],
            (unsigned int)regs->r[28], (unsigned int)regs->r[29], (unsigned int)regs->r[30], (unsigned int)regs->r[31]);
        if (n > 0) sceIoWrite(fd, buf, (size_t)n);
        sceIoClose(fd);
    }
    append_debug_log("CRASH_DUMP_WRITTEN");
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelRegisterDefaultExceptionHandler((void *)psp_crash_exception_handler);
    int th = sceKernelCreateThread("PSPLiveDebuggerTh", debugger_thread, 0x18, 0x2000, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    return 0;
}
int module_stop(SceSize args, void *argp) { (void)args; (void)argp; return 0; }
