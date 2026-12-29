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

typedef struct __attribute__((packed)) {
    unsigned int magic;      /* 0x50494E50 = "PINP" */
    unsigned int buttons;
    unsigned char lx;
    unsigned char ly;
    unsigned short seq;
} PspInputPkt;

static unsigned short __attribute__((aligned(64))) rx_frame[FRAME_W * FRAME_H];
static volatile int g_run = 1;

static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; g_run = 0; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    scePowerSetClockFrequency(333, 333, 166);

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    pspDebugScreenInit();
    pspDebugScreenPrintf("===================================================\n");
    pspDebugScreenPrintf("  PSP-1001 USB DIRECTX DISPLAY + GAMEPAD BRIDGE\n");
    pspDebugScreenPrintf("===================================================\n\n");

    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbStart("USBHostFSDriver", 0, 0);
    sceUsbActivate(0x1C9);

    pspDebugScreenPrintf("USB aktiv! Warte auf host0:/psp_frame.bin...\n");
    pspDebugScreenPrintf("Analog-Stick = Maus | X/O = Klick | D-Pad = Pfeile\n");
    pspDebugScreenPrintf("[START] Beenden\n");

    SceCtrlData pad;
    SceUID fd_vid = -1;
    SceUID fd_inp = -1;
    unsigned short seq = 1;

    while (g_run) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) break;

        if (fd_vid < 0) fd_vid = sceIoOpen("host0:/psp_frame.bin", PSP_O_RDONLY, 0);
        if (fd_vid >= 0) {
            sceIoLseek(fd_vid, 0, PSP_SEEK_SET);
            StreamFrameHdr hdr;
            if (sceIoRead(fd_vid, &hdr, sizeof(hdr)) == (int)sizeof(hdr) && hdr.magic == 0x36354458u && hdr.payload_sz == FRAME_BYTES) {
                int tot = 0;
                unsigned char *dst_ptr = (unsigned char *)rx_frame;
                while (tot < FRAME_BYTES) {
                    int chunk = FRAME_BYTES - tot;
                    if (chunk > 32768) chunk = 32768;
                    int r = sceIoRead(fd_vid, dst_ptr + tot, chunk);
                    if (r <= 0) break;
                    tot += r;
                }
                if (tot == FRAME_BYTES) {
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

                    /* Controller-Status ueber USB zurueck an Windows senden */
                    if (fd_inp < 0) fd_inp = sceIoOpen("host0:/psp_input.bin", PSP_O_WRONLY | PSP_O_CREAT, 0777);
                    if (fd_inp >= 0) {
                        PspInputPkt inp;
                        inp.magic = 0x50494E50u;
                        inp.buttons = pad.Buttons;
                        inp.lx = pad.Lx;
                        inp.ly = pad.Ly;
                        inp.seq = seq++;
                        sceIoLseek(fd_inp, 0, PSP_SEEK_SET);
                        if (sceIoWrite(fd_inp, &inp, sizeof(inp)) != (int)sizeof(inp)) {
                            sceIoClose(fd_inp); fd_inp = -1;
                        }
                    }
                } else { sceIoClose(fd_vid); fd_vid = -1; }
            } else { sceIoClose(fd_vid); fd_vid = -1; }
        } else {
            sceKernelDelayThread(50000);
        }
    }

    if (fd_inp >= 0) sceIoClose(fd_inp);
    if (fd_vid >= 0) sceIoClose(fd_vid);
    sceUsbDeactivate(0x1C9);
    sceUsbStop("USBHostFSDriver", 0, 0);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceKernelExitGame();
    return 0;
}
