#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspusb.h>
#include <psppower.h>
#include <kubridge.h>
#include <string.h>

PSP_MODULE_INFO("PSP_USB_DX_Receiver", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define PSP_W 480
#define PSP_H 272

extern unsigned short *raw_usb_get_fb(unsigned int *out_frames);

static volatile int g_run = 1;
static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; g_run = 0; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    scePowerSetClockFrequency(333, 333, 166);

    pspDebugScreenInit();
    pspDebugScreenPrintf("===================================================\n");
    pspDebugScreenPrintf("  PSP-1001 DIRECT-DMA USB DISPLAY (v17 Raw Endpoint)\n");
    pspDebugScreenPrintf("===================================================\n\n");

    SceUID kmod = kuKernelLoadModule("ms0:/PSP/GAME/PSP_USB_DirectX_Stream/raw_usb_disp.prx", 0, NULL);
    pspDebugScreenPrintf("Direct-DMA USB Treiber Status: 0x%08X\n", (unsigned int)kmod);
    if (kmod >= 0) { int st = 0; sceKernelStartModule(kmod, 0, NULL, &st, NULL); }

    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbStart("RawUsbDispDrv", 0, 0);
    sceUsbActivate(0x1C9);

    pspDebugScreenPrintf("USB Endpoint 0x02 bereit! Starte Start_USB_Streamer.bat...\n");
    pspDebugScreenPrintf("[START] Beenden\n");

    SceCtrlData pad;
    unsigned int last_f = 0;

    while (g_run) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) break;

        unsigned int cur_f = 0;
        unsigned short *usb_fb = raw_usb_get_fb(&cur_f);
        if (usb_fb && cur_f != last_f) {
            last_f = cur_f;
            void *fb = NULL; int stride = 512, pfmt = PSP_DISPLAY_PIXEL_FORMAT_8888;
            sceDisplayGetFrameBuf(&fb, &stride, &pfmt, 0);
            if (!fb) fb = (void *)0x04000000u;
            unsigned int uncached = ((unsigned int)fb) | 0x40000000u;

            for (int y = 0; y < PSP_H; ++y) {
                if (pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
                    unsigned int *row32 = &((unsigned int *)uncached)[y * stride];
                    const unsigned short *row16 = &usb_fb[y * PSP_W];
                    for (int x = 0; x < PSP_W; ++x) {
                        unsigned short c = row16[x];
                        row32[x] = 0xFF000000u | (((c >> 11) & 0x1Fu) << 19) | (((c >> 5) & 0x3Fu) << 10) | ((c & 0x1Fu) << 3);
                    }
                } else {
                    memcpy(&((unsigned short *)uncached)[y * stride], &usb_fb[y * PSP_W], PSP_W * 2);
                }
            }
        } else {
            if (last_f == 0) {
                pspDebugScreenSetXY(0, 7);
                pspDebugScreenPrintf("Warte auf Direct-DMA Frames (Empfangen: %u)...   ", cur_f);
                sceKernelDelayThread(50000);
            } else {
                sceKernelDelayThread(4000);
            }
        }
    }

    sceUsbDeactivate(0x1C9);
    sceUsbStop("RawUsbDispDrv", 0, 0);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceKernelExitGame();
    return 0;
}
