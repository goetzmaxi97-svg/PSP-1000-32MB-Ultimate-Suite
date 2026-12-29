#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("PSP_USB_DX_Receiver", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define FRAME_W 480
#define FRAME_H 272
#define FRAME_BYTES (FRAME_W * FRAME_H * 2) /* RGB565 = 261.120 Bytes */

typedef struct __attribute__((packed)) {
    unsigned int magic;      /* 0x36354458 = "XD56" */
    unsigned int frame_id;
    unsigned int payload_sz;
    unsigned int flags;
} StreamFrameHdr;

typedef struct __attribute__((packed)) {
    unsigned int magic;      /* 0x50444150 = "PADP" */
    unsigned int buttons;
    unsigned char lx;
    unsigned char ly;
    unsigned short pad;
} PadFeedbackPkt;

static unsigned short __attribute__((aligned(64))) rx_frame[FRAME_W * FRAME_H];

static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

static void draw_status_card(const char *line1, const char *line2) {
    unsigned int *vram = (unsigned int *)0x44000000u;
    for (int y = 0; y < 272; ++y)
        for (int x = 0; x < 480; ++x)
            vram[y * 512 + x] = 0xFF0B1324u;
    for (int y = 86; y < 186; ++y)
        for (int x = 44; x < 436; ++x)
            vram[y * 512 + x] = (y == 86 || y == 185 || x == 44 || x == 435) ? 0xFF38BDF8u : 0xFF131C31u;

    pspDebugScreenSetBackColor(0xFF131C31u);
    pspDebugScreenSetTextColor(0xFF38BDF8u);
    pspDebugScreenSetXY(8, 12);
    pspDebugScreenPrintf("PSP-1001 USB DIRECTX DISPLAY BRIDGE (60 FPS RGB565)");
    pspDebugScreenSetTextColor(0xFFF8FAFCu);
    pspDebugScreenSetXY(8, 15);
    pspDebugScreenPrintf("%s", line1);
    pspDebugScreenSetTextColor(0xFF94A3B8u);
    pspDebugScreenSetXY(8, 17);
    pspDebugScreenPrintf("%s", line2);
    pspDebugScreenSetXY(8, 20);
    pspDebugScreenPrintf("[L + R + START] Beenden");
    sceKernelDcacheWritebackInvalidateAll();
}

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);

    scePowerSetClockFrequency(333, 333, 166);
    sceDisplaySetMode(0, 480, 272);
    sceDisplaySetFrameBuf((void *)0x04000000u, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    pspDebugScreenInit();
    pspDebugScreenSetOffset(0);

    /* USB-Treiber starten (fuer usbhostfs / USB-Stream) */
    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbStart("USBHostFSDriver", 0, 0);
    sceUsbActivate(0x1C9);

    SceCtrlData pad;
    unsigned int last_id = 0;
    int connected = 0;

    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        if ((pad.Buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_START)) ==
            (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_START)) {
            break;
        }

        /* 1. Gamepad-Rueckkanal an Windows-Host senden */
        SceUID pfd = sceIoOpen("host0:/psp_pad.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (pfd >= 0) {
            PadFeedbackPkt pkt = { 0x50444150u, pad.Buttons, pad.Lx, pad.Ly, 0 };
            sceIoWrite(pfd, &pkt, sizeof(pkt));
            sceIoClose(pfd);
        }

        /* 2. Aktuellen DirectX-Frame vom Windows-Host lesen */
        SceUID ffd = sceIoOpen("host0:/psp_frame.bin", PSP_O_RDONLY, 0);
        if (ffd >= 0) {
            StreamFrameHdr hdr;
            int hn = sceIoRead(ffd, &hdr, sizeof(hdr));
            if (hn == (int)sizeof(hdr) && hdr.magic == 0x36354458u && hdr.payload_sz == FRAME_BYTES) {
                if (hdr.frame_id != last_id) {
                    int rn = sceIoRead(ffd, rx_frame, FRAME_BYTES);
                    if (rn == FRAME_BYTES) {
                        last_id = hdr.frame_id;
                        if (!connected) {
                            connected = 1;
                            sceDisplaySetFrameBuf((void *)0x04000000u, 512, PSP_DISPLAY_PIXEL_FORMAT_565, PSP_DISPLAY_SETBUF_IMMEDIATE);
                        }
                        unsigned short *vram16 = (unsigned short *)0x44000000u;
                        sceDisplayWaitVblankStart();
                        for (int y = 0; y < FRAME_H; ++y) {
                            memcpy(&vram16[y * 512], &rx_frame[y * FRAME_W], FRAME_W * 2);
                        }
                    }
                }
            }
            sceIoClose(ffd);
        } else {
            if (connected) {
                connected = 0;
                sceDisplaySetFrameBuf((void *)0x04000000u, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
            }
            draw_status_card("Warte auf Windows-Host (Start_USB_Streamer.bat)...",
                             "Verbinde PSP per Mini-USB & starte den PC-Streamer.");
            sceKernelDelayThread(100000);
        }
    }

    sceUsbDeactivate(0x1C9);
    sceKernelExitGame();
    return 0;
}
