#include <pspsdk.h>
#include <pspkernel.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_apctl.h>
#include <pspnet_inet.h>
#include <psprtc.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("psp_wpa3_bridge", 0x1007, 1, 3);
PSP_NO_CREATE_MAIN_THREAD();

static volatile int g_run = 1;
static char g_ssid[36] = "FRITZ!Box 6591 Cable";
static int  g_auto_connect = 1;
static int  g_cur_profile = 1;
static int  g_retry_cnt = 0;
static int  g_ntp_synced = 0;

static void sync_ntp_fritzbox(void) {
    if (g_ntp_synced) return;
    int sock = sceNetInetSocket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) return;

    struct timeval tv;
    tv.tv_sec = 2; tv.tv_usec = 0;
    sceNetInetSetsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(123);
    sa.sin_addr.s_addr = htonl(0xC0A8B201u); /* 192.168.178.1 (fritz.box) */

    uint8_t pkt[48];
    memset(pkt, 0, sizeof(pkt));
    pkt[0] = 0x1B; /* NTP v3 Client */

    if (sceNetInetSendto(sock, pkt, sizeof(pkt), 0, (struct sockaddr *)&sa, sizeof(sa)) == 48) {
        socklen_t slen = sizeof(sa);
        if (sceNetInetRecvfrom(sock, pkt, sizeof(pkt), 0, (struct sockaddr *)&sa, &slen) >= 48) {
            uint32_t sec1900 = ((uint32_t)pkt[40] << 24) | ((uint32_t)pkt[41] << 16) |
                               ((uint32_t)pkt[42] << 8)  |  (uint32_t)pkt[43];
            if (sec1900 > 2208988800u) {
                /* NTP Epoche (1900) -> PSP RTC Tick (Jahr 0001) + MEZ (+3600s) */
                u64 unix_sec = (u64)(sec1900 - 2208988800u) + 3600ULL;
                u64 psp_tick = (unix_sec + 62135596800ULL) * 1000000ULL;
                ScePspDateTime dt;
                if (sceRtcSetTick(&dt, &psp_tick) >= 0) {
                    sceRtcSetCurrentClockLocalTime(&dt);
                    g_ntp_synced = 1;
                }
            }
        }
    }
    sceNetInetClose(sock);
}

static void load_fritz_cfg(void) {
    SceUID fd = sceIoOpen("ms0:/seplugins/wpa3_bridge.cfg", PSP_O_RDONLY, 0);
    if (fd < 0) {
        sceIoMkdir("ms0:/seplugins", 0777);
        SceUID w = sceIoOpen("ms0:/seplugins/wpa3_bridge.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (w >= 0) {
            const char *def =
                "# FRITZ!Box 6591 Cable Max-Compatibility Profile v1.3\n"
                "ssid=FRITZ!Box 6591 Cable\n"
                "router_ip=192.168.178.1\n"
                "auto_connect=1\n"
                "ntp_sync_fritzbox=1\n";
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
        char out[260];
        int n = snprintf(out, sizeof(out),
            "Router: %s (FRITZ!Box 6591 Cable)\nStatus: %s (Profil %d)\nIP: %s | Kanal: %d | Signal: %d%% | NTP: %s\n",
            g_ssid, status, g_cur_profile, ip ? ip : "0.0.0.0", ch, rssi, g_ntp_synced ? "SYNCED" : "WAIT");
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
                if (st == PSP_NET_APCTL_STATE_DISCONNECTED && g_auto_connect) {
                    idle_ticks++;
                    if (idle_ticks >= 4 && g_retry_cnt < 6) {
                        idle_ticks = 0;
                        g_retry_cnt++;
                        if (g_retry_cnt == 4) g_cur_profile = 2;
                        sceNetApctlConnect(g_cur_profile);
                    }
                } else {
                    idle_ticks = 0;
                }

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

                if (st != last_st || st == PSP_NET_APCTL_STATE_GOT_IP) {
                    last_st = st;
                    if (st == PSP_NET_APCTL_STATE_GOT_IP) {
                        g_retry_cnt = 0;
                        sync_ntp_fritzbox();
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
            g_ntp_synced = 0;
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
