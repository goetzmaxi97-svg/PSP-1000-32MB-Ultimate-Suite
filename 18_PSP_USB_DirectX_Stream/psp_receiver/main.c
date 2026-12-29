#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <psppower.h>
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
    pspDebugScreenPrintf("  PSP-1001 USB DIRECTX DISPLAY BRIDGE (Dual-VRAM)\n");
    pspDebugScreenPrintf("===================================================\n\n");

    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbStart("USBHostFSDriver", 0, 0);
    sceUsbActivate(0x1C9);

    pspDebugScreenPrintf("USB aktiv! Warte auf host0:/psp_frame.bin...\n");
    pspDebugScreenPrintf("[START] Beenden\n");

    SceCtrlData pad;
    SceUID fd = -1;
    unsigned int rx_cnt = 0;

    while (g_run) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) break;

        if (fd < 0) fd = sceIoOpen("host0:/psp_frame.bin", PSP_O_RDONLY, 0);
        if (fd >= 0) {
            sceIoLseek(fd, 0, PSP_SEEK_SET);
            StreamFrameHdr hdr;
            if (sceIoRead(fd, &hdr, sizeof(hdr)) == (int)sizeof(hdr) && hdr.magic == 0x36354458u && hdr.payload_sz == FRAME_BYTES) {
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
                    rx_cnt++;
                    void *fb0 = NULL; int stride = 512, pfmt = PSP_DISPLAY_PIXEL_FORMAT_8888;
                    sceDisplayGetFrameBuf(&fb0, &stride, &pfmt, 0);
                    unsigned int *vram_a = (unsigned int *)0x44000000u;
                    unsigned int *vram_b = (unsigned int *)0x44088000u;

                    for (int y = 0; y < FRAME_H; ++y) {
                        unsigned int *ra = &vram_a[y * 512];
                        unsigned int *rb = &vram_b[y * 512];
                        const unsigned short *row16 = &rx_frame[y * FRAME_W];
                        for (int x = 0; x < FRAME_W; ++x) {
                            unsigned short c = row16[x];
                            unsigned int px = 0xFF000000u | (((c >> 11) & 0x1Fu) << 19) | (((c >> 5) & 0x3Fu) << 10) | ((c & 0x1Fu) << 3);
                            ra[x] = px;
                            rb[x] = px;
                        }
                    }
                } else { sceIoClose(fd); fd = -1; }
            } else { sceIoClose(fd); fd = -1; }
        } else {
            pspDebugScreenSetXY(0, 7);
            pspDebugScreenPrintf("Status: sceIoOpen=0x%08X | Frames: %u   ", (unsigned int)fd, rx_cnt);
            sceKernelDelayThread(100000);
        }
    }

    if (fd >= 0) sceIoClose(fd);
    sceUsbDeactivate(0x1C9);
    sceUsbStop("USBHostFSDriver", 0, 0);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceKernelExitGame();
    return 0;
}
