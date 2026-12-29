#include <pspsdk.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <string.h>

PSP_MODULE_INFO("PSP_USB_Mirror_PRX", 0x1000, 1, 2);
PSP_MAIN_THREAD_ATTR(0);

#define PSP_W 480
#define PSP_H 272
#define STRIP_H 16
#define STRIP_BYTES (PSP_W * STRIP_H * 2)
#define FRAME_BYTES (PSP_W * PSP_H * 2)

typedef struct __attribute__((packed)) {
    unsigned int magic;      /* 0x504D4952 = "PMIR" */
    unsigned int frame_id;
    unsigned int payload_sz;
    unsigned int pfmt;
} MirrorHdr;

/* Nur 15 KB statt 255 KB statischer BSS-Puffer (-240 KB Kernel-RAM gespart!) */
static unsigned short __attribute__((aligned(64))) tx_strip[PSP_W * STRIP_H];
static volatile int g_running = 1;

static int mirror_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(5000000);

    SceUID fd = -1;
    unsigned int fid = 1;

    while (g_running) {
        if (!(sceUsbGetState() & PSP_USB_CONNECTION_ESTABLISHED)) {
            if (fd >= 0) { sceIoClose(fd); fd = -1; }
            sceKernelDelayThread(250000);
            continue;
        }

        if (fd < 0) {
            fd = sceIoOpen("host0:/psp_mirror.bin", PSP_O_WRONLY | PSP_O_CREAT, 0777);
            if (fd < 0) {
                sceKernelDelayThread(250000);
                continue;
            }
        }

        void *fb = NULL;
        int stride = 512, pfmt = PSP_DISPLAY_PIXEL_FORMAT_8888;
        sceDisplayGetFrameBuf(&fb, &stride, &pfmt, PSP_DISPLAY_SETBUF_IMMEDIATE);

        if (fb && stride >= PSP_W) {
            unsigned int uncached = ((unsigned int)fb) | 0x40000000u;
            MirrorHdr hdr = { 0x504D4952u, fid++, FRAME_BYTES, (unsigned int)pfmt };
            sceIoLseek(fd, 0, PSP_SEEK_SET);

            if (sceIoWrite(fd, &hdr, sizeof(hdr)) == (int)sizeof(hdr)) {
                int ok = 1;
                for (int y0 = 0; y0 < PSP_H; y0 += STRIP_H) {
                    int rows = (y0 + STRIP_H <= PSP_H) ? STRIP_H : (PSP_H - y0);
                    if (pfmt == PSP_DISPLAY_PIXEL_FORMAT_8888) {
                        const unsigned int *src32 = (const unsigned int *)uncached;
                        for (int dy = 0; dy < rows; ++dy) {
                            const unsigned int *row = &src32[(y0 + dy) * stride];
                            unsigned short *dst = &tx_strip[dy * PSP_W];
                            for (int x = 0; x < PSP_W; ++x) {
                                unsigned int px = row[x];
                                dst[x] = (unsigned short)((((px >> 19) & 0x1Fu) << 11) |
                                                          (((px >> 10) & 0x3Fu) << 5)  |
                                                          ((px >> 3) & 0x1Fu));
                            }
                        }
                    } else {
                        const unsigned short *src16 = (const unsigned short *)uncached;
                        for (int dy = 0; dy < rows; ++dy) {
                            memcpy(&tx_strip[dy * PSP_W], &src16[(y0 + dy) * stride], PSP_W * 2);
                        }
                    }
                    int bytes = rows * PSP_W * 2;
                    if (sceIoWrite(fd, tx_strip, bytes) != bytes) { ok = 0; break; }
                }
                if (!ok) { sceIoClose(fd); fd = -1; }
            } else { sceIoClose(fd); fd = -1; }
        }
        sceKernelDelayThread(33000);
    }

    if (fd >= 0) sceIoClose(fd);
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    /* Stack ebenfalls von 8 KB (0x2000) auf 4 KB (0x1000) halbiert */
    SceUID th = sceKernelCreateThread("UsbMirrorTh", mirror_thread, 0x48, 0x1000, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_running = 0;
    return 0;
}
