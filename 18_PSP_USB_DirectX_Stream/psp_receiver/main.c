#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <pspusb.h>
#include <kubridge.h>
#include <string.h>

PSP_MODULE_INFO("PSP_USB_DX_Receiver", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define FRAME_W 480
#define FRAME_H 272
#define FRAME_BYTES (FRAME_W * FRAME_H * 2)

typedef struct __attribute__((packed)) {
    unsigned int magic, frame_id, payload_sz, flags;
} StreamFrameHdr;

static unsigned short __attribute__((aligned(64))) rx_frame[FRAME_W * FRAME_H];
static volatile int g_run = 1;

static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; g_run = 0; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    scePowerSetClockFrequency(333, 333, 166);

    pspDebugScreenInit();
    pspDebugScreenPrintf("===================================================\n");
    pspDebugScreenPrintf("  PSP-1001 USB DIRECTX DISPLAY BRIDGE (v12 Auto)\n");
    pspDebugScreenPrintf("===================================================\n\n");

    SceUID kmod = kuKernelLoadModule("ms0:/PSP/GAME/PSP_USB_DirectX_Stream/usb_kload.prx", 0, NULL);
    pspDebugScreenPrintf("Kernel-USB-Bridge Status: 0x%08X\n", (unsigned int)kmod);
    if (kmod >= 0) {
        int st = 0;
        sceKernelStartModule(kmod, 0, NULL, &st, NULL);
    }
    sceKernelDelayThread(200000);
    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbStart("USBHostFSDriver", 0, 0);
    sceUsbActivate(0x1C9);

    pspDebugScreenPrintf("Starte jetzt Start_USB_Streamer.bat auf Windows!\n");
    pspDebugScreenPrintf("[START] Beenden\n");

    unsigned int last_id = 0, rx_cnt = 0;
    int streaming = 0;
    SceCtrlData pad;

    while (g_run) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) break;

        SceUID fd = sceIoOpen("host0:/psp_frame.bin", PSP_O_RDONLY, 0);
        if (fd >= 0) {
            StreamFrameHdr hdr;
            if (sceIoRead(fd, &hdr, sizeof(hdr)) == (int)sizeof(hdr) && hdr.magic == 0x36354458u && hdr.payload_sz == FRAME_BYTES) {
                if (hdr.frame_id != last_id) {
                    int tot = 0;
                    unsigned char *dst_ptr = (unsigned char *)rx_frame;
                    while (tot < FRAME_BYTES) {
                        int chunk = FRAME_BYTES - tot;
                        if (chunk > 32768) chunk = 32768;
                        int r = sceIoRead(fd, dst_ptr + tot, chunk);
                        if (r <= 0) break;
                        tot += r;
                    }
                    if (tot == FRAME_BYTES) {
                        last_id = hdr.frame_id;
                        rx_cnt++;
                        streaming = 1;
                        void *fb = NULL; int stride = 512, pfmt = PSP_DISPLAY_PIXEL_FORMAT_8888;
                        sceDisplayGetFrameBuf(&fb, &stride, &pfmt, 0);
                        if (!fb) fb = (void *)0x04000000u;
                        unsigned int uncached = ((unsigned int)fb) | 0x40000000u;

                        if (pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
                            unsigned int *dst32 = (unsigned int *)uncached;
                            for (int y = 0; y < FRAME_H; ++y) {
                                unsigned int *row32 = &dst32[y * stride];
                                const unsigned short *row16 = &rx_frame[y * FRAME_W];
                                for (int x = 0; x < FRAME_W; ++x) {
                                    unsigned short c = row16[x];
                                    unsigned int r = (c & 0x1Fu) << 3;
                                    unsigned int g = ((c >> 5) & 0x3Fu) << 2;
                                    unsigned int b = ((c >> 11) & 0x1Fu) << 3;
                                    row32[x] = 0xFF000000u | (b << 16) | (g << 8) | r;
                                }
                            }
                        } else {
                            unsigned short *dst16 = (unsigned short *)uncached;
                            for (int y = 0; y < FRAME_H; ++y) {
                                memcpy(&dst16[y * stride], &rx_frame[y * FRAME_W], FRAME_W * 2);
                            }
                        }
                    }
                }
            }
            sceIoClose(fd);
            sceKernelDelayThread(16000);
        } else {
            if (!streaming) {
                pspDebugScreenSetXY(0, 8);
                pspDebugScreenPrintf("Status: sceIoOpen=0x%08X | Empfangen: %u Frames   ", (unsigned int)fd, rx_cnt);
                sceKernelDelayThread(100000);
            }
        }
    }

    sceUsbDeactivate(0x1C9);
    sceUsbStop("USBHostFSDriver", 0, 0);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceKernelExitGame();
    return 0;
}
