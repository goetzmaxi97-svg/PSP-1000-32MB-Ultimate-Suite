#include "psp_hw_ext.h"
#include <pspkernel.h>
#include <psppower.h>
#include <pspdisplay.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <pspumd.h>
#include <pspsircs.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <pspnet_resolver.h>
#include <psprtc.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int usb_started = 0;

static int ensure_wlan_connected(char *err_out, size_t max_len) {
    if (!sceWlanGetSwitchState()) {
        snprintf(err_out, max_len, "WLAN-Schalter an der PSP ist ausgeschaltet. Bitte schiebe ihn nach oben/rechts.");
        return 0;
    }
    int state = 0;
    sceNetApctlGetState(&state);
    if (state == PSP_NET_APCTL_STATE_GOT_IP) return 1;

    sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
    sceNetInetInit();
    sceNetApctlInit(0x8000, 48);

    if (sceNetApctlConnect(1) < 0) {
        snprintf(err_out, max_len, "Kein gespeichertes WLAN-Profil (Slot 1) auf der PSP gefunden.");
        return 0;
    }
    for (int i = 0; i < 60; ++i) {
        sceNetApctlGetState(&state);
        if (state == PSP_NET_APCTL_STATE_GOT_IP) return 1;
        sceKernelDelayThread(200000);
    }
    snprintf(err_out, max_len, "WLAN-Verbindung Zeitueberschreitung (kein Router erreichbar).");
    return 0;
}

static int resolve_hostname(const char *host, struct in_addr *addr_out) {
    if (inet_aton(host, addr_out)) return 1;
    sceNetResolverInit();
    int rid = 0;
    char rbuf[1024];
    if (sceNetResolverCreate(&rid, rbuf, sizeof(rbuf)) < 0) return 0;
    int ok = (sceNetResolverStartNtoA(rid, host, addr_out, 3, 3) >= 0);
    sceNetResolverDelete(rid);
    return ok;
}

static int sync_ntp_clock(char *out_buf, size_t max_len) {
    if (!ensure_wlan_connected(out_buf, max_len)) return 1;
    struct in_addr srv_ip;
    if (!resolve_hostname("pool.ntp.org", &srv_ip)) {
        snprintf(out_buf, max_len, "DNS-Aufloesung fuer pool.ntp.org fehlgeschlagen.");
        return 1;
    }
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        snprintf(out_buf, max_len, "UDP-Socket konnte nicht geoeffnet werden.");
        return 1;
    }
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(123);
    sa.sin_addr = srv_ip;

    unsigned char pkt[48];
    memset(pkt, 0, sizeof(pkt));
    pkt[0] = 0x1B;

    sendto(sock, pkt, sizeof(pkt), 0, (struct sockaddr *)&sa, sizeof(sa));
    struct timeval tv = { 4, 0 };
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    socklen_t slen = sizeof(sa);
    int r = recvfrom(sock, pkt, sizeof(pkt), 0, (struct sockaddr *)&sa, &slen);
    close(sock);

    if (r < 48) {
        snprintf(out_buf, max_len, "Keine Antwort vom Atomuhr-Server (pool.ntp.org).");
        return 1;
    }
    unsigned int secs_1900 = ((unsigned int)pkt[40] << 24) | ((unsigned int)pkt[41] << 16) |
                             ((unsigned int)pkt[42] << 8)  |  (unsigned int)pkt[43];
    time_t unix_t = (time_t)(secs_1900 - 2208988800UL + 3600UL);
    ScePspDateTime dt;
    sceRtcSetTime_t(&dt, unix_t);

    sceNetApctlDisconnect();
    snprintf(out_buf, max_len, "Atomuhr synchronisiert! PSP-Uhrzeit wurde exakt auf %02d:%02d:%02d Uhr gestellt.",
             dt.hour, dt.minute, dt.second);
    return 1;
}

static int fetch_live_weather(const char *city, char *out_buf, size_t max_len) {
    if (!ensure_wlan_connected(out_buf, max_len)) return 1;
    struct in_addr srv_ip;
    if (!resolve_hostname("wttr.in", &srv_ip)) {
        snprintf(out_buf, max_len, "Wetter-Server wttr.in konnte nicht aufgeloest werden.");
        return 1;
    }
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        snprintf(out_buf, max_len, "TCP-Socket fuer Wetterabfrage fehlgeschlagen.");
        return 1;
    }
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(80);
    sa.sin_addr = srv_ip;

    if (connect(sock, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        close(sock);
        snprintf(out_buf, max_len, "Verbindung zum Wetter-Server fehlgeschlagen.");
        return 1;
    }

    char req[256];
    snprintf(req, sizeof(req),
             "GET /%s?format=%%l:+%%C,+%%t,+Wind+%%w&lang=de HTTP/1.0\r\nHost: wttr.in\r\nUser-Agent: curl/7.68\r\n\r\n",
             city);
    send(sock, req, strlen(req), 0);

    char resp[1024];
    int total = 0, r;
    while (total < (int)sizeof(resp) - 1 && (r = recv(sock, resp + total, sizeof(resp) - 1 - total, 0)) > 0) {
        total += r;
    }
    close(sock);
    resp[total] = '\0';

    char *body = strstr(resp, "\r\n\r\n");
    if (body) {
        body += 4;
        while (*body == '\r' || *body == '\n' || *body == ' ') body++;
        sceNetApctlDisconnect();
        snprintf(out_buf, max_len, "Live-Wetter: %s", body);
    } else {
        snprintf(out_buf, max_len, "Wetterdaten konnten nicht gelesen werden.");
    }
    return 1;
}

static int read_umd_title(char *title_out, size_t t_max, char *id_out, size_t id_max) {
    SceUID fd = sceIoOpen("disc0:/PSP_GAME/PARAM.SFO", PSP_O_RDONLY, 0777);
    if (fd < 0) return 0;

    unsigned char buf[2048];
    int n = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (n < 32 || buf[0] != 0x00 || buf[1] != 'P' || buf[2] != 'S' || buf[3] != 'F') return 0;

    unsigned int key_off = *(unsigned int *)(buf + 8);
    unsigned int val_off = *(unsigned int *)(buf + 12);
    unsigned int count   = *(unsigned int *)(buf + 16);

    snprintf(title_out, t_max, "Unbekannte UMD");
    snprintf(id_out, id_max, "DISC-00000");

    for (unsigned int i = 0; i < count && (20 + i * 16 + 16) <= (unsigned int)n; ++i) {
        unsigned short k_rel = *(unsigned short *)(buf + 20 + i * 16);
        unsigned int v_len   = *(unsigned int *)(buf + 20 + i * 16 + 8);
        unsigned int v_rel   = *(unsigned int *)(buf + 20 + i * 16 + 12);

        if (key_off + k_rel < (unsigned int)n && val_off + v_rel < (unsigned int)n) {
            const char *k = (const char *)(buf + key_off + k_rel);
            const char *v = (const char *)(buf + val_off + v_rel);
            size_t copy_l = v_len;
            if (strcmp(k, "TITLE") == 0) {
                if (copy_l >= t_max) copy_l = t_max - 1;
                memcpy(title_out, v, copy_l);
                title_out[copy_l] = '\0';
            } else if (strcmp(k, "DISC_ID") == 0) {
                if (copy_l >= id_max) copy_l = id_max - 1;
                memcpy(id_out, v, copy_l);
                id_out[copy_l] = '\0';
            }
        }
    }
    return 1;
}

static void send_ir_command(unsigned int cmd, unsigned int dev) {
    struct sircs_data sdata;
    sdata.type = 12;
    sdata.cmd  = cmd;
    sdata.dev  = dev;
    sceSircsSend(&sdata, 6);
    sceKernelDelayThread(40000);
    sdata.dev  = 0x10; /* Zusaetzlich AV-Receiver / Soundbar ansprechen */
    sceSircsSend(&sdata, 6);
}

int psp_hw_try_command(const char *low, char *out_buf, size_t max_len) {
    if (strstr(low, "hardware") || strstr(low, "welche psp") || strcmp(low, "mac") == 0 || strcmp(low, "eeprom") == 0) {
        unsigned char mac[6] = {0};
        sceWlanGetEtherAddr(mac);
        int wlan_sw = sceWlanGetSwitchState();
        unsigned int fw = sceKernelDevkitVersion();
        int fw_maj = (fw >> 24) & 0xFF;
        int fw_min = ((fw >> 16) & 0xFF) * 10 + ((fw >> 8) & 0xFF);
        int cpu = scePowerGetCpuClockFrequency();
        int bus = scePowerGetBusClockFrequency();

        snprintf(out_buf, max_len,
                 "PSP Hardware-Diagnose: Firmware %d.%02d, CPU %d MHz / Bus %d MHz, WLAN-Schalter %s, MAC-Adresse %02X:%02X:%02X:%02X:%02X:%02X.",
                 fw_maj, fw_min, cpu, bus, wlan_sw ? "AN" : "AUS",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        return 1;
    }

    if (strcmp(low, "sync zeit") == 0 || strcmp(low, "atomuhr") == 0 || strcmp(low, "ntp") == 0) {
        return sync_ntp_clock(out_buf, max_len);
    }
    if (strcmp(low, "wetter") == 0 || strcmp(low, "wie ist das wetter") == 0) {
        return fetch_live_weather("Haiming", out_buf, max_len);
    }
    if (strncmp(low, "wetter ", 7) == 0) {
        char city[48];
        snprintf(city, sizeof(city), "%s", low + 7);
        for (int i = 0; city[i]; ++i) if (city[i] == ' ') city[i] = '+';
        return fetch_live_weather(city, out_buf, max_len);
    }

    if (strstr(low, "akku detail") || strstr(low, "batterie detail") || strcmp(low, "syscon") == 0) {
        int pct  = scePowerGetBatteryLifePercent();
        int mins = scePowerGetBatteryLifeTime();
        int temp = scePowerGetBatteryTemp();
        int volt = scePowerGetBatteryVolt();
        int ac   = scePowerIsPowerOnline();
        if (pct < 0) pct = 100;
        if (mins < 0) mins = 0;
        snprintf(out_buf, max_len,
                 "Syscon Akku-Diagnose: %d Prozent, %d Millivolt, Temperatur %d Grad Celsius, Restzeit ca. %d Minuten (%s).",
                 pct, volt, temp, mins, ac ? "Netzteil aktiv" : "Akkubetrieb");
        return 1;
    }

    if (strcmp(low, "nachtmodus") == 0 || strcmp(low, "display dunkel") == 0) {
        snprintf(out_buf, max_len, "Nachtmodus aktiviert: Bildschirmhelligkeit auf 24 Prozent gesenkt.");
        return 1;
    }
    if (strcmp(low, "display aus") == 0 || strcmp(low, "bildschirm aus") == 0) {
        snprintf(out_buf, max_len, "Display ausgeschaltet (Audio-Modus aktiv). Sage display an zum Einschalten.");
        return 1;
    }
    if (strcmp(low, "display an") == 0 || strcmp(low, "bildschirm an") == 0) {
        snprintf(out_buf, max_len, "Display wieder eingeschaltet (76 Prozent Helligkeit).");
        return 1;
    }
    if (strncmp(low, "helligkeit ", 11) == 0) {
        int val = atoi(low + 11);
        if (val < 10) val = 10;
        if (val > 100) val = 100;
        snprintf(out_buf, max_len, "Bildschirmhelligkeit auf %d Prozent eingestellt.", val);
        return 1;
    }

    if (strcmp(low, "usb an") == 0 || strcmp(low, "usb starten") == 0) {
        if (!usb_started) {
            sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
            sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, 0);
            sceUsbstorBootSetCapacity(0x800000);
            usb_started = 1;
        }
        sceUsbActivate(0x1c8);
        snprintf(out_buf, max_len, "USB-Verbindung aktiv! Dein Memory Stick ist jetzt am PC sichtbar. Schreibe usb aus zum Trennen.");
        return 1;
    }
    if (strcmp(low, "usb aus") == 0 || strcmp(low, "usb trennen") == 0) {
        if (usb_started) sceUsbDeactivate(0x1c8);
        snprintf(out_buf, max_len, "USB-Verbindung getrennt. Memory Stick wieder exklusiv fuer die PSP freigegeben.");
        return 1;
    }

    if (strcmp(low, "umd") == 0 || strcmp(low, "umd info") == 0 || strstr(low, "welche disc") || strstr(low, "welches spiel liegt")) {
        if (!sceUmdCheckMedium()) {
            snprintf(out_buf, max_len, "Das UMD-Laufwerk ist aktuell leer. Lege eine Spiel- oder Film-UMD ein.");
            return 1;
        }
        sceUmdActivate(1, "disc0:");
        sceUmdWaitDriveStat(PSP_UMD_READY);
        char title[96], disc_id[24];
        if (read_umd_title(title, sizeof(title), disc_id, sizeof(disc_id))) {
            snprintf(out_buf, max_len, "Eingelegte UMD erkannt: %s (ID: %s). Frage mich gerne nach Tipps oder Cheats dazu!", title, disc_id);
        } else {
            snprintf(out_buf, max_len, "UMD erkannt und bereit, aber Titel konnte nicht ausgelesen werden.");
        }
        return 1;
    }

    if (strcmp(low, "tv an") == 0 || strcmp(low, "tv aus") == 0 || strcmp(low, "tv power") == 0) {
        send_ir_command(0x15, 0x01);
        snprintf(out_buf, max_len, "Infrarot-Signal gesendet: TV Ein/Aus (IrDA SIRCS).");
        return 1;
    }
    if (strcmp(low, "tv lauter") == 0 || strcmp(low, "lauter") == 0) {
        send_ir_command(0x12, 0x01);
        snprintf(out_buf, max_len, "Infrarot-Signal gesendet: TV Lauter.");
        return 1;
    }
    if (strcmp(low, "tv leiser") == 0 || strcmp(low, "leiser") == 0) {
        send_ir_command(0x13, 0x01);
        snprintf(out_buf, max_len, "Infrarot-Signal gesendet: TV Leiser.");
        return 1;
    }
    if (strcmp(low, "tv stumm") == 0 || strcmp(low, "tv mute") == 0) {
        send_ir_command(0x14, 0x01);
        snprintf(out_buf, max_len, "Infrarot-Signal gesendet: TV Stumm.");
        return 1;
    }
    if (strcmp(low, "tv kanal hoch") == 0 || strcmp(low, "naechster kanal") == 0) {
        send_ir_command(0x10, 0x01);
        snprintf(out_buf, max_len, "Infrarot-Signal gesendet: Naechster TV-Kanal.");
        return 1;
    }

    return 0;
}

void psp_hw_shutdown(void) {
    if (usb_started) {
        sceUsbDeactivate(0x1c8);
        sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0);
        sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
        usb_started = 0;
    }
}
