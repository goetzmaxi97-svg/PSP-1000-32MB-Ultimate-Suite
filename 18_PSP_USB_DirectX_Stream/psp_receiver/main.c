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

typedef struct __attribute__((packed)) {
    unsigned int magic;
    unsigned short frame_id;
    unsigned short row;
    unsigned int pixels[PSP_W];
} UdpRow8888Pkt;

static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    scePowerSetClockFrequency(333, 333, 166);

    pspDebugScreenInit();
    pspDebugScreenPrintf("===================================================\n");
    pspDebugScreenPrintf("  PSP-1001 DIRECTX LIVE DISPLAY (TrueColor 32-Bit)\n");
    pspDebugScreenPrintf("===================================================\n\n");

    if (sceWlanGetSwitchState() == 0) {
        pspDebugScreenPrintf("HINWEIS: WLAN-Schalter an der PSP ist AUS!\n");
        while (sceWlanGetSwitchState() == 0) sceKernelDelayThread(100000);
    }

    sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
    sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
    sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
    sceNetInetInit();
    sceNetApctlInit(0x8000, 48);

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

    pspDebugScreenPrintf("VERBUNDEN! Deine PSP-IP-Adresse: %s\n", info.ip);
    pspDebugScreenPrintf("Starte jetzt Start_USB_Streamer.bat auf dem PC!\n");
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

    UdpRow8888Pkt pkt;
    unsigned int *vram32 = (unsigned int *)0x44000000u;

    while (1) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START) break;

        int got = 0;
        while (1) {
            int n = sceNetInetRecv(sock, &pkt, sizeof(pkt), 0);
            if (n == (int)sizeof(pkt) && pkt.magic == 0x38384458u && pkt.row < PSP_H) {
                memcpy(&vram32[pkt.row * 512], pkt.pixels, PSP_W * 4);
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
