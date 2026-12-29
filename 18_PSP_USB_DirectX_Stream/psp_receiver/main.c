#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputility.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <pspwlan.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <string.h>

PSP_MODULE_INFO("PSP_DX_Live_Display", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define PSP_W 480
#define PSP_H 272
#define UDP_PORT 19018
#define ROWS_PER_PKT 2
#define PKT_PIXELS (PSP_W * ROWS_PER_PKT)

typedef struct __attribute__((packed)) {
    unsigned int magic;
    unsigned short frame_id;
    unsigned short start_row;
    unsigned short row_count;
    unsigned short pad;
    unsigned short pixels[PKT_PIXELS];
} UdpSlicePkt;

static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    scePowerSetClockFrequency(333, 333, 166);

    /* Sauberer 32-Bit Framebuffer-Reset (verhindert weisse Pixel-Artefakte oben!) */
    sceDisplaySetMode(0, 480, 272);
    sceDisplaySetFrameBuf((void *)0x04000000u, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    pspDebugScreenInitEx((void *)0x04000000u, PSP_DISPLAY_PIXEL_FORMAT_8888, 0);
    pspDebugScreenClear();

    pspDebugScreenPrintf("===================================================\n");
    pspDebugScreenPrintf("  PSP-1001 DIRECTX LIVE DISPLAY (UDP 60 FPS)\n");
    pspDebugScreenPrintf("===================================================\n\n");

    if (sceWlanGetSwitchState() == 0) {
        pspDebugScreenPrintf("HINWEIS: WLAN-Schalter an der PSP ist AUS!\n");
        pspDebugScreenPrintf("Bitte WLAN-Schalter nach oben schieben...\n");
        while (sceWlanGetSwitchState() == 0) sceKernelDelayThread(100000);
    }

    pspDebugScreenPrintf("[1/2] Lade Netzwerk-Module...\n");
    sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
    sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
    sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
    sceNetInetInit();
    sceNetApctlInit(0x8000, 48);

    pspDebugScreenPrintf("[2/2] Verbinde mit WLAN-Profil 1...\n");
    sceNetApctlConnect(1);
    int state = 0;
    SceCtrlData pad;
    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) { sceKernelExitGame(); return 0; }
        sceNetApctlGetState(&state);
        if (state == PSP_NET_APCTL_STATE_GOT_IP) break;
        sceKernelDelayThread(100000);
    }

    union SceNetApctlInfo info;
    memset(&info, 0, sizeof(info));
    sceNetApctlGetInfo(PSP_NET_APCTL_INFO_IP, &info);

    pspDebugScreenPrintf("\nVERBUNDEN! Deine PSP-IP-Adresse: %s\n", info.ip);
    pspDebugScreenPrintf("Starte jetzt Start_USB_Streamer.bat auf dem PC und gib diese IP ein!\n");
    pspDebugScreenPrintf("[START] Beenden\n");

    int sock = sceNetInetSocket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(UDP_PORT);
    addr.sin_addr.s_addr = INADDR_ANY;
    sceNetInetBind(sock, (struct sockaddr *)&addr, sizeof(addr));

    int nonblock = 1;
    sceNetInetSetsockopt(sock, SOL_SOCKET, SO_NONBLOCK, &nonblock, sizeof(nonblock));

    UdpSlicePkt pkt;
    int streaming = 0;

    while (1) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) break;

        int got = 0;
        while (1) {
            int n = sceNetInetRecv(sock, &pkt, sizeof(pkt), 0);
            if (n == (int)sizeof(pkt) && pkt.magic == 0x36354458u && pkt.start_row < PSP_H) {
                if (!streaming) {
                    streaming = 1;
                    sceDisplaySetFrameBuf((void *)0x04000000u, 512, PSP_DISPLAY_PIXEL_FORMAT_565, PSP_DISPLAY_SETBUF_IMMEDIATE);
                }
                unsigned short *vram16 = (unsigned short *)0x44000000u;
                for (int r = 0; r < pkt.row_count && (pkt.start_row + r) < PSP_H; ++r) {
                    memcpy(&vram16[(pkt.start_row + r) * 512], &pkt.pixels[r * PSP_W], PSP_W * 2);
                }
                got = 1;
            } else { break; }
        }
        if (!got) sceKernelDelayThread(1000);
    }

    sceNetInetClose(sock);
    sceNetApctlTerm();
    sceNetInetTerm();
    sceNetTerm();
    sceKernelExitGame();
    return 0;
}
