#include <pspsdk.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <string.h>

PSP_MODULE_INFO("PSP_USB_Mirror_PRX", 0x1000, 1, 0);
PSP_MAIN_THREAD_ATTR(0);

#define PSP_W 480
#define PSP_H 272
#define FRAME_BYTES (PSP_W * PSP_H * 2)

typedef struct __attribute__((packed)) {
    unsigned int magic;      /* 0x504D4952 = "PMIR" */
    unsigned int frame_id;
    unsigned int payload_sz;
    unsigned int pfmt;
} MirrorHdr;

static unsigned short __attribute__((aligned(64))) tx_buf[PSP_W * PSP_H];
static volatile int g_running = 1;

static int mirror_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(4000000); /* 4 Sek. warten bis XMB/Spiel hochgefahren ist */

    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbStart("USBHostFSDriver", 0, 0);
    sceUsbActivate(0x1C9);

    SceUID fd = -1;
    unsigned int fid = 1;

    while (g_running) {
        void *fb = NULL;
        int stride = 512, pfmt = PSP_DISPLAY_PIXEL_FORMAT_8888;
        sceDisplayGetFrameBuf(&fb, &stride, &pfmt, PSP_DISPLAY_SETBUF_IMMEDIATE);

        if (fb && stride >= PSP_W) {
            unsigned int uncached = ((unsigned int)fb) | 0x40000000u;
            if (pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
                const unsigned int *src32 = (const unsigned int *)uncached;
                for (int y = 0; y < PSP_H; ++y) {
                    const unsigned int *row = &src32[y * stride];
                    unsigned short *dst = &tx_buf[y * PSP_W];
                    for (int x = 0; x < PSP_W; ++x) {
                        unsigned int px = row[x];
                        unsigned short r = (unsigned short)((px >> 3) & 0x1Fu);
                        unsigned short g = (unsigned short)((px >> 10) & 0x3Fu);
                        unsigned short b = (unsigned short)((px >> 19) & 0x1Fu);
                        dst[x] = (unsigned short)((b << 11) | (g << 5) | r);
                    }
                }
            } else {
                const unsigned short *src16 = (const unsigned short *)uncached;
                for (int y = 0; y < PSP_H; ++y) {
                    memcpy(&tx_buf[y * PSP_W], &src16[y * stride], PSP_W * 2);
                }
            }

            if (fd < 0) fd = sceIoOpen("host0:/psp_mirror.bin", PSP_O_WRONLY | PSP_O_CREAT, 0777);
            if (fd >= 0) {
                MirrorHdr hdr = { 0x504D4952u, fid++, FRAME_BYTES, (unsigned int)pfmt };
                sceIoLseek(fd, 0, PSP_SEEK_SET);
                if (sceIoWrite(fd, &hdr, sizeof(hdr)) == (int)sizeof(hdr)) {
                    int tot = 0;
                    const unsigned char *p = (const unsigned char *)tx_buf;
                    while (tot < FRAME_BYTES) {
                        int chunk = FRAME_BYTES - tot;
                        if (chunk > 32768) chunk = 32768;
                        int w = sceIoWrite(fd, p + tot, chunk);
                        if (w <= 0) break;
                        tot += w;
                    }
                    if (tot != FRAME_BYTES) { sceIoClose(fd); fd = -1; }
                } else { sceIoClose(fd); fd = -1; }
            }
        }
        sceKernelDelayThread(16000);
    }

    if (fd >= 0) sceIoClose(fd);
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    SceUID th = sceKernelCreateThread("UsbMirrorTh", mirror_thread, 0x20, 0x2000, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_running = 0;
    return 0;
}
