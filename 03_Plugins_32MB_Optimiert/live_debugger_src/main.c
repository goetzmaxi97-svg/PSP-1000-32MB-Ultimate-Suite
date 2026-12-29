#include <pspsdk.h>
#include <pspkernel.h>
#include <pspexception.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspusb.h>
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
    int bw = 512, pfmt = 1; /* 16-Bit RGB565 in eigenem ruhigen EDRAM-Puffer 0x041B8000 */
    uint32_t addr = 0x441B8000u;

    /* Ruhiger, tiefdunkler 2026er Material-3 Hintergrund (kein GE-Wellen-Flackern!) */
    fill_box(addr, bw, pfmt, 0, 0, 480, 272, 0xFF0B0E17u, 0x0841u);

    int wx = 68, wy = 62, ww = 344, wh = 148;
    draw_round_box_dbg(addr, bw, pfmt, wx + 4, wy + 4, ww, wh, 0xFF05070Cu, 0x0000u);
    draw_round_card_dbg(addr, bw, pfmt, wx, wy, ww, wh, 0xFF131824u, 0x10A2u, 0xFF3A4966u, 0x3A4Cu);

    draw_round_card_dbg(addr, bw, pfmt, wx + 6, wy + 6, ww - 12, 28, 0xFF1B2334u, 0x1904u, 0xFF2F3D57u, 0x29E9u);
    fill_box(addr, bw, pfmt, wx + 14, wy + 6, 88, 2, 0xFFF8B48Au, 0x45BFu);
    draw_str5x7(addr, bw, pfmt, wx + 14, wy + 13, "USB 2.0 TRANSFER // 2026", 0xFFF8B48Au, 0x45BFu);
    draw_str5x7(addr, bw, pfmt, wx + 14, wy + 23, "HIGH-SPEED MASS STORAGE (MS0:)", 0xFF94A3B8u, 0x9492u);

    if (active_xfer) {
        draw_round_card_dbg(addr, bw, pfmt, wx + ww - 72, wy + 11, 58, 17, 0xFF133829u, 0x09C2u, 0xFF4ADE80u, 0x46E9u);
        draw_str5x7(addr, bw, pfmt, wx + ww - 60, wy + 16, "AKTIV", 0xFF86EFACu, 0x8775u);
    } else {
        draw_round_card_dbg(addr, bw, pfmt, wx + ww - 72, wy + 11, 58, 17, 0xFF1A2233u, 0x1904u, 0xFF60A5FAu, 0x653Fu);
        draw_str5x7(addr, bw, pfmt, wx + ww - 62, wy + 16, "BEREIT", 0xFF93C5FDu, 0x963Fu);
    }

    draw_round_card_dbg(addr, bw, pfmt, wx + 8, wy + 40, ww - 16, 48, 0xFF182030u, 0x1904u, 0xFF2B3952u, 0x29C8u);
    char l1[64], l2[64], l3[64];
    snprintf(l1, sizeof(l1), "ZIEL  : %.38s", fname);
    if (active_xfer) {
        snprintf(l2, sizeof(l2), "TEMPO : %d KB/S (%d.%d MB/S) | %u KB", kbps, kbps / 1024, (kbps % 1024) / 103, moved_kb);
        snprintf(l3, sizeof(l3), "STATUS: %d%% KOPIERT  |  ETA %02d:%02d MIN", pct, eta_sec / 60, eta_sec % 60);
    } else {
        snprintf(l2, sizeof(l2), "TEMPO : 0 KB/S (USB 2.0 VERBUNDEN)");
        snprintf(l3, sizeof(l3), "STATUS: WARTE AUF DATEIEN VOM PC...");
    }
    draw_str5x7(addr, bw, pfmt, wx + 16, wy + 47, l1, 0xFFFFFFFFu, 0xFFFFu);
    draw_str5x7(addr, bw, pfmt, wx + 16, wy + 60, l2, 0xFF93C5FDu, 0x963Fu);
    draw_str5x7(addr, bw, pfmt, wx + 16, wy + 73, l3, active_xfer ? 0xFF86EFACu : 0xFFCBD5E1u, active_xfer ? 0x8775u : 0xCE59u);

    int bx = wx + 8, by = wy + 95, bw_bar = ww - 16, bh = 22;
    draw_round_card_dbg(addr, bw, pfmt, bx, by, bw_bar, bh, 0xFF0E1420u, 0x08A2u, 0xFF334155u, 0x3208u);
    int fill_w = ((bw_bar - 4) * pct) / 100;
    if (fill_w > 4) {
        draw_round_box_dbg(addr, bw, pfmt, bx + 2, by + 2, fill_w, bh - 4, 0xFF22C55Eu, 0x262Bu);
        fill_box(addr, bw, pfmt, bx + 4, by + 3, fill_w - 4, 5, 0xFF86EFACu, 0x8775u);
    }
    char pct_s[16];
    snprintf(pct_s, sizeof(pct_s), "%d %%", pct);
    draw_str5x7(addr, bw, pfmt, bx + bw_bar / 2 - 12, by + 8, pct_s, 0xFFFFFFFFu, 0xFFFFu);

    draw_round_card_dbg(addr, bw, pfmt, wx + 6, wy + wh - 20, ww - 12, 14, 0xFF182030u, 0x1904u, 0xFF29354Cu, 0x29A7u);
    draw_str5x7(addr, bw, pfmt, wx + 16, wy + wh - 16, "[O] USB TRENNEN   |   FAT-SCHUTZ AKTIV", 0xFF94A3B8u, 0x9492u);

    sceDisplaySetFrameBuf((void *)0x041B8000u, 512, 1, 1);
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
        static int was_usb = 0;
        static void *saved_xmb_fb = NULL; static int saved_xmb_bw = 512, saved_xmb_fmt = 3;
        int usb_st = sceUsbGetState();
        if (usb_st & PSP_USB_ACTIVATED) {
            if (!was_usb) {
                sceDisplayGetFrameBuf(&saved_xmb_fb, &saved_xmb_bw, &saved_xmb_fmt, 0);
                was_usb = 1;
            }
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
        } else if (was_usb) {
            was_usb = 0;
            if (saved_xmb_fb) sceDisplaySetFrameBuf(saved_xmb_fb, saved_xmb_bw, saved_xmb_fmt, 1);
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
