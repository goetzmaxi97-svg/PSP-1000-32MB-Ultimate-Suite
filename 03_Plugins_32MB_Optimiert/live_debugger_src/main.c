#include <pspsdk.h>
#include <pspkernel.h>
#include <pspexception.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <psprtc.h>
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

static void append_debug_log(const char *tag) {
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
        if (++tick_div >= 250) { tick_div = 0; append_debug_log("HEARTBEAT"); }
        sceKernelDelayThread(20000);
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
