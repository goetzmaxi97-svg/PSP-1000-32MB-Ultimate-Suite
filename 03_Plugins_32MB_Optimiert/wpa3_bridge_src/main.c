#include <pspsdk.h>
#include <pspkernel.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_apctl.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("psp_wpa3_bridge", 0x1007, 1, 2);
PSP_NO_CREATE_MAIN_THREAD();

static volatile int g_run = 1;
static char g_ssid[36] = "FRITZ!Box 6591 Cable";
static int  g_auto_connect = 1;
static int  g_cur_profile = 1;
static int  g_retry_cnt = 0;

static void load_fritz_cfg(void) {
    SceUID fd = sceIoOpen("ms0:/seplugins/wpa3_bridge.cfg", PSP_O_RDONLY, 0);
    if (fd < 0) {
        sceIoMkdir("ms0:/seplugins", 0777);
        SceUID w = sceIoOpen("ms0:/seplugins/wpa3_bridge.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (w >= 0) {
            const char *def =
                "# FRITZ!Box 6591 Cable Max-Compatibility Profile v1.2\n"
                "ssid=FRITZ!Box 6591 Cable\n"
                "router_ip=192.168.178.1\n"
                "auto_connect=1\n"
                "fallback_profile=2\n";
            sceIoWrite(w, def, (int)strlen(def));
            sceIoClose(w);
        }
        return;
    }
    char buf[256];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r > 0) {
        buf[r] = '\0';
        char *p = strstr(buf, "ssid=");
        if (p) {
            p += 5;
            size_t i = 0;
            while (p[i] && p[i] != '\r' && p[i] != '\n' && i < sizeof(g_ssid) - 1) { g_ssid[i] = p[i]; i++; }
            g_ssid[i] = '\0';
        }
        if (strstr(buf, "auto_connect=0")) g_auto_connect = 0;
    }
}

static void write_fritz_log(const char *status, const char *ip, int ch, int rssi) {
    SceUID fd = sceIoOpen("ms0:/seplugins/wpa3_status.log", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        char out[240];
        int n = snprintf(out, sizeof(out),
            "Router: %s (FRITZ!Box 6591 Cable)\nStatus: %s (Profil %d)\nIP: %s | Kanal: %d | Signal: %d%% | Retries: %d\n",
            g_ssid, status, g_cur_profile, ip ? ip : "0.0.0.0", ch, rssi, g_retry_cnt);
        sceIoWrite(fd, out, n);
        sceIoClose(fd);
    }
}

static int fritz_compat_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(2500000);
    load_fritz_cfg();

    int joining_ticks = 0;
    int idle_ticks = 0;
    int last_st = -1;

    while (g_run) {
        if (sceWlanGetSwitchState() == 1) {
            int st = 0;
            if (sceNetApctlGetState(&st) >= 0) {
                /* 1. Auto-Connect bei getrenntem WLAN (Start & nach Standby) */
                if (st == PSP_NET_APCTL_STATE_DISCONNECTED && g_auto_connect) {
                    idle_ticks++;
                    if (idle_ticks >= 4 && g_retry_cnt < 6) {
                        idle_ticks = 0;
                        g_retry_cnt++;
                        if (g_retry_cnt == 4) g_cur_profile = 2; /* Fallback auf Gastzugang / Hotspot */
                        sceNetApctlConnect(g_cur_profile);
                    }
                } else {
                    idle_ticks = 0;
                }

                /* 2. PMF / WPA2+WPA3 Handshake-Watchdog */
                if (st == PSP_NET_APCTL_STATE_JOINING || st == PSP_NET_APCTL_STATE_GETTING_IP) {
                    joining_ticks++;
                    if (joining_ticks >= 6 && g_retry_cnt < 6) {
                        g_retry_cnt++;
                        joining_ticks = 0;
                        if (g_retry_cnt == 4) g_cur_profile = 2;
                        sceNetApctlDisconnect();
                        sceKernelDelayThread(400000);
                        sceNetApctlConnect(g_cur_profile);
                    }
                } else {
                    joining_ticks = 0;
                }

                /* 3. Status- & Signal-Telemetrie */
                if (st != last_st || st == PSP_NET_APCTL_STATE_GOT_IP) {
                    last_st = st;
                    if (st == PSP_NET_APCTL_STATE_GOT_IP) {
                        g_retry_cnt = 0;
                        union SceNetApctlInfo ip_info, ch_info, str_info;
                        memset(&ip_info, 0, sizeof(ip_info));
                        memset(&ch_info, 0, sizeof(ch_info));
                        memset(&str_info, 0, sizeof(str_info));
                        sceNetApctlGetInfo(PSP_NET_APCTL_INFO_IP, &ip_info);
                        sceNetApctlGetInfo(PSP_NET_APCTL_INFO_CHANNEL, &ch_info);
                        sceNetApctlGetInfo(PSP_NET_APCTL_INFO_STRENGTH, &str_info);
                        write_fritz_log("VERBUNDEN (WPA2/WPA3 Transition OK)", ip_info.ip, (int)ch_info.channel, (int)str_info.strength);
                    } else if (st == PSP_NET_APCTL_STATE_SCANNING) {
                        write_fritz_log("SUCHE FRITZ!BOX 2.4GHz...", "0.0.0.0", 0, 0);
                    }
                }
            }
        } else {
            g_retry_cnt = 0;
            g_cur_profile = 1;
        }
        sceKernelDelayThread(1000000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    SceUID th = sceKernelCreateThread("psp_fritz6591_wpa3", fritz_compat_thread, 0x26, 0x2000, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_run = 0;
    return 0;
}
