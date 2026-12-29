#include <pspsdk.h>
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <systemctrl.h>
#include <string.h>
#include <stdio.h>

PSP_MODULE_INFO("CopilotSwitcher", 0x1000, 1, 0);
PSP_NO_CREATE_MAIN_THREAD();

static void save_bmp_screenshot(void) {
    void *vram = NULL; int bw = 0, pfmt = 0;
    if (sceDisplayGetFrameBuf(&vram, &bw, &pfmt, 0) < 0 || !vram) return;
    sceIoMkdir("ms0:/PICTURE", 0777);
    char path[64];
    snprintf(path, sizeof(path), "ms0:/PICTURE/PSP_SHOT_%u.bmp", (unsigned int)(sceKernelGetSystemTimeLow() / 10000U));
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;

    uint8_t hdr[54]; memset(hdr, 0, 54);
    uint32_t img_sz = 480 * 272 * 3, file_sz = 54 + img_sz;
    hdr[0] = 'B'; hdr[1] = 'M';
    memcpy(hdr + 2, &file_sz, 4); hdr[10] = 54; hdr[14] = 40;
    uint32_t w = 480, h = 272; uint16_t pl = 1, bpp = 24;
    memcpy(hdr + 18, &w, 4); memcpy(hdr + 22, &h, 4);
    memcpy(hdr + 26, &pl, 2); memcpy(hdr + 28, &bpp, 2);
    sceIoWrite(fd, hdr, 54);

    static uint8_t line[480 * 3];
    uint32_t *fb32 = (uint32_t *)((uint32_t)vram | 0x40000000u);
    for (int y = 271; y >= 0; --y) {
        for (int x = 0; x < 480; ++x) {
            uint32_t c = fb32[y * bw + x];
            line[x * 3 + 0] = (uint8_t)((c >> 16) & 0xFF);
            line[x * 3 + 1] = (uint8_t)((c >> 8) & 0xFF);
            line[x * 3 + 2] = (uint8_t)(c & 0xFF);
        }
        sceIoWrite(fd, line, sizeof(line));
    }
    sceIoClose(fd);
}

static void launch_suite_app(const char *eboot_path) {
    struct SceKernelLoadExecVSHParam param;
    memset(&param, 0, sizeof(param));
    param.size = sizeof(param);
    param.args = strlen(eboot_path) + 1;
    param.argp = (void *)eboot_path;
    param.key = "game";
    sctrlKernelLoadExecVSHMs2(eboot_path, &param);
}

static int switcher_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(4000000);
    SceCtrlData pad; uint32_t prev = 0;
    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        /* [NOTE + R]: Sofortiger Verlustfreier BMP-Screenshot nach ms0:/PICTURE/ */
        if ((pad.Buttons & PSP_CTRL_NOTE) && (pr & PSP_CTRL_RTRIGGER)) {
            save_bmp_screenshot();
        }
        /* [L + R + NOTE + Tasten]: Direkt-App-Switcher zu allen Suite-Modulen */
        if ((pad.Buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_NOTE)) == (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_NOTE)) {
            if (pr & PSP_CTRL_TRIANGLE) launch_suite_app("ms0:/PSP/GAME/CAT_06_SDRPlusPlus/EBOOT.PBP");
            if (pr & PSP_CTRL_CIRCLE)   launch_suite_app("ms0:/PSP/GAME/CAT_06_PSPEarthPro/EBOOT.PBP");
            if (pr & PSP_CTRL_SQUARE)   launch_suite_app("ms0:/PSP/GAME/09_Cx_File_Explorer_2026/EBOOT.PBP");
            if (pr & PSP_CTRL_CROSS)    launch_suite_app("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/EBOOT.PBP");
        }
        sceKernelDelayThread(25000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int th = sceKernelCreateThread("CopilotSwitcherTh", switcher_thread, 0x18, 0x1000, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    return 0;
}
int module_stop(SceSize args, void *argp) { (void)args; (void)argp; return 0; }
