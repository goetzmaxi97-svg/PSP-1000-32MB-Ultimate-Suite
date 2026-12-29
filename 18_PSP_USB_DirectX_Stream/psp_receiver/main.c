#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <kubridge.h>
#include <string.h>

PSP_MODULE_INFO("PSP_USB_DX_Receiver", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define PSP_W 480
#define PSP_H 272

typedef struct __attribute__((packed)) {
    unsigned int sync;
    unsigned short row;
    unsigned short frame_id;
    unsigned short pixels[PSP_W];
} RxRowPayload;

static volatile int g_run = 1;
static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; g_run = 0; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    scePowerSetClockFrequency(333, 333, 166);

    pspDebugScreenInit();
    pspDebugScreenPrintf("===================================================\n");
    pspDebugScreenPrintf("  PSP-1001 USB DIRECTX PUSH DISPLAY (v16 Live)\n");
    pspDebugScreenPrintf("===================================================\n\n");

    SceUID kmod = kuKernelLoadModule("ms0:/PSP/GAME/PSP_USB_DirectX_Stream/usb_kload.prx", 0, NULL);
    if (kmod >= 0) { int st = 0; sceKernelStartModule(kmod, 0, NULL, &st, NULL); }
    sceKernelDelayThread(200000);

    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbStart("USBHostFSDriver", 0, 0);
    sceUsbActivate(0x1C9);

    pspDebugScreenPrintf("USB Push-Kanal aktiv! Starte Start_USB_Streamer.bat...\n");
    pspDebugScreenPrintf("[START] Beenden\n");

    SceCtrlData pad;
    static unsigned char rx_buf[2048];
    unsigned int pkts = 0;

    while (g_run) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) break;

        int n = sceIoRead(0, rx_buf, sizeof(RxRowPayload));
        if (n == (int)sizeof(RxRowPayload)) {
            RxRowPayload *p = (RxRowPayload *)rx_buf;
            if (p->sync == 0x38384458u && p->row < PSP_H) {
                pkts++;
                void *fb = NULL; int stride = 512, pfmt = PSP_DISPLAY_PIXEL_FORMAT_8888;
                sceDisplayGetFrameBuf(&fb, &stride, &pfmt, 0);
                if (!fb) fb = (void *)0x04000000u;
                unsigned int uncached = ((unsigned int)fb) | 0x40000000u;

                for (int dy = 0; dy < 2 && (p->row + dy) < PSP_H; ++dy) {
                    if (pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
                        unsigned int *row32 = &((unsigned int *)uncached)[(p->row + dy) * stride];
                        for (int x = 0; x < PSP_W; ++x) {
                            unsigned short c = p->pixels[x];
                            row32[x] = 0xFF000000u | (((c >> 11) & 0x1Fu) << 19) | (((c >> 5) & 0x3Fu) << 10) | ((c & 0x1Fu) << 3);
                        }
                    } else {
                        memcpy(&((unsigned short *)uncached)[(p->row + dy) * stride], p->pixels, PSP_W * 2);
                    }
                }
            }
        } else {
            if (pkts == 0) {
                pspDebugScreenSetXY(0, 7);
                pspDebugScreenPrintf("Warte auf USB-Push (Pakete: %u)...   ", pkts);
                sceKernelDelayThread(50000);
            }
        }
    }

    sceUsbDeactivate(0x1C9);
    sceUsbStop("USBHostFSDriver", 0, 0);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceKernelExitGame();
    return 0;
}
