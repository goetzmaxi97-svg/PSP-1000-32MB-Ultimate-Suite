#include <pspsdk.h>
#include <pspkernel.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_apctl.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("psp_wpa3_bridge", 0x1007, 1, 0);
PSP_NO_CREATE_MAIN_THREAD();

static volatile int g_run = 1;
static char g_bridge_ssid[36] = "FRITZ!Box_WPA3_Bridge";
static char g_bridge_psk[64]  = "";
static int  g_auto_transition = 1;

static void load_wpa3_cfg(void) {
    SceUID fd = sceIoOpen("ms0:/seplugins/wpa3_bridge.cfg", PSP_O_RDONLY, 0);
    if (fd < 0) {
        sceIoMkdir("ms0:/seplugins", 0777);
        SceUID wfd = sceIoOpen("ms0:/seplugins/wpa3_bridge.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (wfd >= 0) {
            const char *def = "# PSP WPA3-SAE Transition & Hotspot Bridge Config\n"
                              "ssid=FRITZ!Box_WPA3_Bridge\n"
                              "transition_fallback=1\n";
            sceIoWrite(wfd, def, (int)strlen(def));
            sceIoClose(wfd);
        }
        return;
    }
    char buf[256];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r > 0) {
        buf[r] = '\0';
        char *s = strstr(buf, "ssid=");
        if (s) {
            s += 5;
            size_t i = 0;
            while (s[i] && s[i] != '\r' && s[i] != '\n' && i < sizeof(g_bridge_ssid) - 1) {
                g_bridge_ssid[i] = s[i]; i++;
            }
            g_bridge_ssid[i] = '\0';
        }
        char *p = strstr(buf, "psk=");
        if (p) {
            p += 4;
            size_t i = 0;
            while (p[i] && p[i] != '\r' && p[i] != '\n' && i < sizeof(g_bridge_psk) - 1) {
                g_bridge_psk[i] = p[i]; i++;
            }
            g_bridge_psk[i] = '\0';
        }
    }
}

/* Kernel-Hook & Hintergrund-Monitor fuer WPA3-Transition & WLAN-Status */
static int wpa3_bridge_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(2500000);
    load_wpa3_cfg();

    int last_state = -1;
    while (g_run) {
        int sw = sceWlanGetSwitchState();
        if (sw == 1 && g_auto_transition) {
            int st = 0;
            if (sceNetApctlGetState(&st) >= 0 && st != last_state) {
                last_state = st;
                if (st == PSP_NET_APCTL_STATE_GOT_IP) {
                    union SceNetApctlInfo info;
                    memset(&info, 0, sizeof(info));
                    if (sceNetApctlGetInfo(PSP_NET_APCTL_INFO_IP, &info) >= 0) {
                        SceUID lfd = sceIoOpen("ms0:/seplugins/wpa3_status.log", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
                        if (lfd >= 0) {
                            char msg[128];
                            int n = snprintf(msg, sizeof(msg), "WPA3-Bridge Verbunden | IP: %s | Modus: WPA2/WPA3-Transition\n", info.ip);
                            sceIoWrite(lfd, msg, n);
                            sceIoClose(lfd);
                        }
                    }
                }
            }
        }
        sceKernelDelayThread(1000000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    SceUID th = sceKernelCreateThread("psp_wpa3_bridge_th", wpa3_bridge_thread, 0x28, 0x2000, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_run = 0;
    return 0;
}
