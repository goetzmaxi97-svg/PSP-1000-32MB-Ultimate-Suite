#ifndef CX_NET_H
#define CX_NET_H

#include <pspkernel.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <pspnet_resolver.h>
#include <pspwlan.h>
#include <psputility.h>
#include <pspiofilemgr.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "cx_gfx.h"

static int g_net_ready = 0;
static char g_ip_str[32] = "Nicht verbunden";
static volatile int g_ftp_running = 0;

static int ensure_wifi_connected(char *status_out, int out_sz) {
    if (g_net_ready) return 1;
    if (sceWlanGetSwitchState() == 0) {
        snprintf(status_out, out_sz, "WLAN-Schalter links auf EIN stellen!");
        return 0;
    }
    sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
    sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
    sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
    sceNetInetInit();
    sceNetResolverInit();
    sceNetApctlInit(0x8000, 48);

    int connected_ok = 0;
    for (int prof = 1; prof <= 10; ++prof) {
        if (sceNetApctlConnect(prof) >= 0) {
            connected_ok = 1;
            break;
        }
    }
    if (!connected_ok) {
        snprintf(status_out, out_sz, "Kein WLAN-Profil (1-10) in PSP-Einstellungen!");
        return 0;
    }
    int state = 0, tries = 0;
    while (tries < 60) {
        sceNetApctlGetState(&state);
        if (state == PSP_NET_APCTL_STATE_GOT_IP) {
            union SceNetApctlInfo info;
            if (sceNetApctlGetInfo(PSP_NET_APCTL_INFO_IP, &info) >= 0) {
                strncpy(g_ip_str, info.ip, 31);
            }
            g_net_ready = 1;
            snprintf(status_out, out_sz, "Verbunden: %s", g_ip_str);
            return 1;
        }
        sceKernelDelayThread(250000);
        tries++;
    }
    snprintf(status_out, out_sz, "WLAN-Zeitueberschreitung (Profil #1)");
    return 0;
}

static void run_ftp_server_screen(void) {
    char msg[64] = "Verbinde mit WLAN...";
    gfx_rect(0, 0, 480, 272, CX_BG);
    gfx_rect(0, 0, 480, 44, CX_TEAL);
    gfx_text(14, 18, "Zugriff vom PC (WiFi FTP-Server)", CX_WHITE);
    gfx_text(20, 70, msg, CX_TEXT);
    cx_flip();

    if (!ensure_wifi_connected(msg, sizeof(msg))) {
        gfx_rect(14, 64, 450, 24, CX_BG);
        gfx_text(20, 70, msg, CX_RED);
        gfx_text(20, 240, "[O] Zurueck", CX_MUTED);
        SceCtrlData p;
        while (1) { sceCtrlPeekBufferPositive(&p, 1); if (p.Buttons & PSP_CTRL_CIRCLE) break; cx_flip(); }
        return;
    }

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) return;
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(2121);
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(srv, 2) < 0) {
        close(srv); return;
    }
    fcntl(srv, F_SETFL, O_NONBLOCK);

    char url[64];
    snprintf(url, sizeof(url), "ftp://%s:2121", g_ip_str);
    g_ftp_running = 1;

    SceCtrlData pad; u32 prev = 0;
    while (g_ftp_running) {
        gfx_rect(14, 58, 452, 170, CX_CARD);
        gfx_text(26, 72, "Gib diese Adresse im Windows-Explorer ein:", CX_TEXT);
        gfx_text(26, 94, url, CX_BLUE);
        gfx_text(26, 120, "Benutzer: anonymous (kein Passwort)", CX_MUTED);
        gfx_text(26, 140, "Stammverzeichnis: ms0:/ (16 GB SD-Karte)", CX_MUTED);
        gfx_text(26, 196, "[O] FTP-Server beenden & zurueck", CX_RED);

        struct sockaddr_in cli_addr;
        socklen_t clen = sizeof(cli_addr);
        int cli = accept(srv, (struct sockaddr *)&cli_addr, &clen);
        if (cli >= 0) {
            send(cli, "220 Cx File Explorer 2026 PSP FTP bereit\r\n", 42, 0);
            char cwd[256] = "ms0:/";
            int pasv_srv = -1;
            char line[320];
            while (1) {
                int r = recv(cli, line, sizeof(line) - 1, 0);
                if (r <= 0) break;
                line[r] = 0;
                char *nl = strpbrk(line, "\r\n"); if (nl) *nl = 0;
                if (!strncasecmp(line, "USER", 4)) send(cli, "331 OK\r\n", 8, 0);
                else if (!strncasecmp(line, "PASS", 4)) send(cli, "230 Angemeldet\r\n", 16, 0);
                else if (!strncasecmp(line, "SYST", 4)) send(cli, "215 UNIX Type: L8\r\n", 19, 0);
                else if (!strncasecmp(line, "FEAT", 4)) send(cli, "211 END\r\n", 9, 0);
                else if (!strncasecmp(line, "TYPE", 4)) send(cli, "200 Type set\r\n", 14, 0);
                else if (!strncasecmp(line, "PWD", 3)) {
                    char resp[300];
                    snprintf(resp, sizeof(resp), "257 \"%s\"\r\n", cwd);
                    send(cli, resp, strlen(resp), 0);
                } else if (!strncasecmp(line, "CWD ", 4)) {
                    const char *arg = line + 4;
                    if (!strcmp(arg, "/")) strcpy(cwd, "ms0:/");
                    else if (!strncmp(arg, "ms0:", 4)) strncpy(cwd, arg, 255);
                    else {
                        if (cwd[strlen(cwd)-1] != '/') strcat(cwd, "/");
                        strncat(cwd, arg, 255 - strlen(cwd));
                    }
                    send(cli, "250 OK\r\n", 8, 0);
                } else if (!strncasecmp(line, "PASV", 4)) {
                    if (pasv_srv >= 0) close(pasv_srv);
                    pasv_srv = socket(AF_INET, SOCK_STREAM, 0);
                    struct sockaddr_in pa; memset(&pa, 0, sizeof(pa));
                    pa.sin_family = AF_INET; pa.sin_addr.s_addr = INADDR_ANY; pa.sin_port = 0;
                    bind(pasv_srv, (struct sockaddr *)&pa, sizeof(pa));
                    listen(pasv_srv, 1);
                    socklen_t plen = sizeof(pa);
                    getsockname(pasv_srv, (struct sockaddr *)&pa, &plen);
                    u16 port = ntohs(pa.sin_port);
                    int ip1, ip2, ip3, ip4;
                    sscanf(g_ip_str, "%d.%d.%d.%d", &ip1, &ip2, &ip3, &ip4);
                    char presp[96];
                    snprintf(presp, sizeof(presp), "227 Entering Passive Mode (%d,%d,%d,%d,%d,%d)\r\n", ip1, ip2, ip3, ip4, port >> 8, port & 0xFF);
                    send(cli, presp, strlen(presp), 0);
                } else if (!strncasecmp(line, "LIST", 4) || !strncasecmp(line, "NLST", 4)) {
                    send(cli, "150 Listing\r\n", 13, 0);
                    int dcli = (pasv_srv >= 0) ? accept(pasv_srv, NULL, NULL) : -1;
                    if (dcli >= 0) {
                        SceUID dfd = sceIoDopen(cwd);
                        if (dfd >= 0) {
                            SceIoDirent ent; memset(&ent, 0, sizeof(ent));
                            while (sceIoDread(dfd, &ent) > 0) {
                                if (ent.d_name[0] != '.') {
                                    char item[320];
                                    int is_d = FIO_S_ISDIR(ent.d_stat.st_mode);
                                    snprintf(item, sizeof(item), "%s 1 psp psp %10lld Jan 01 2026 %s\r\n",
                                             is_d ? "drwxrwxrwx" : "-rw-rw-rw-", (long long)ent.d_stat.st_size, ent.d_name);
                                    send(dcli, item, strlen(item), 0);
                                }
                                memset(&ent, 0, sizeof(ent));
                            }
                            sceIoDclose(dfd);
                        }
                        close(dcli);
                    }
                    if (pasv_srv >= 0) { close(pasv_srv); pasv_srv = -1; }
                    send(cli, "226 Done\r\n", 10, 0);
                } else if (!strncasecmp(line, "RETR ", 5) || !strncasecmp(line, "STOR ", 5)) {
                    int is_stor = (!strncasecmp(line, "STOR ", 5));
                    char fpath[256];
                    snprintf(fpath, sizeof(fpath), "%s%s%s", cwd, (cwd[strlen(cwd)-1]=='/')?"":"/", line + 5);
                    send(cli, "150 Data\r\n", 10, 0);
                    int dcli = (pasv_srv >= 0) ? accept(pasv_srv, NULL, NULL) : -1;
                    if (dcli >= 0) {
                        static u8 fbuf[16384];
                        SceUID fd = sceIoOpen(fpath, is_stor ? (PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC) : PSP_O_RDONLY, 0777);
                        if (fd >= 0) {
                            if (is_stor) {
                                int n; while ((n = recv(dcli, fbuf, sizeof(fbuf), 0)) > 0) sceIoWrite(fd, fbuf, n);
                            } else {
                                int n; while ((n = sceIoRead(fd, fbuf, sizeof(fbuf))) > 0) send(dcli, fbuf, n, 0);
                            }
                            sceIoClose(fd);
                        }
                        close(dcli);
                    }
                    if (pasv_srv >= 0) { close(pasv_srv); pasv_srv = -1; }
                    send(cli, "226 Transfer complete\r\n", 23, 0);
                } else if (!strncasecmp(line, "QUIT", 4)) {
                    send(cli, "221 Bye\r\n", 9, 0); break;
                } else send(cli, "200 OK\r\n", 8, 0);
            }
            if (pasv_srv >= 0) close(pasv_srv);
            close(cli);
        }

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_CIRCLE) g_ftp_running = 0;
        cx_flip();
    }
    close(srv);
}

typedef struct {
    char name[48];
    char host[64];
    int port;
    char ctrl_url[128];
} DlnaServer;

typedef struct {
    char title[48];
    char id[48];
    char url[192];
    int is_dir;
} DlnaItem;

static DlnaServer g_dlna_srvs[8];
static int g_dlna_srv_cnt = 0;

static void parse_http_url(const char *url, char *host, int *port, char *path) {
    *port = 80; strcpy(path, "/");
    const char *p = strstr(url, "://");
    p = p ? p + 3 : url;
    const char *sl = strchr(p, '/');
    int hlen = sl ? (int)(sl - p) : (int)strlen(p);
    if (hlen > 63) hlen = 63;
    strncpy(host, p, hlen); host[hlen] = 0;
    if (sl) strncpy(path, sl, 127);
    char *col = strchr(host, ':');
    if (col) { *col = 0; *port = atoi(col + 1); }
}

static int http_req_simple(const char *host, int port, const char *req, char *resp, int max_resp) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;
    struct sockaddr_in sa; memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET; sa.sin_port = htons(port);
    sa.sin_addr.s_addr = inet_addr(host);
    if (connect(s, (struct sockaddr *)&sa, sizeof(sa)) < 0) { close(s); return -1; }
    send(s, req, strlen(req), 0);
    int tot = 0, r;
    while (tot < max_resp - 1 && (r = recv(s, resp + tot, max_resp - 1 - tot, 0)) > 0) tot += r;
    resp[tot] = 0;
    close(s);
    return tot;
}

static char *find_ci(const char *hay, const char *needle) {
    size_t nl = strlen(needle);
    if (!nl) return (char *)hay;
    for (; *hay; ++hay) {
        if (!strncasecmp(hay, needle, nl)) return (char *)hay;
    }
    return NULL;
}

static void dlna_discover_servers(void) {
    g_dlna_srv_cnt = 0;
    int udp = socket(AF_INET, SOCK_DGRAM, 0);
    if (udp < 0) return;
    struct sockaddr_in dst; memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET; dst.sin_port = htons(1900);
    dst.sin_addr.s_addr = inet_addr("239.255.255.250");

    const char *msearch =
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
        "ST: urn:schemas-upnp-org:service:ContentDirectory:1\r\n\r\n";

    sendto(udp, msearch, strlen(msearch), 0, (struct sockaddr *)&dst, sizeof(dst));
    fcntl(udp, F_SETFL, O_NONBLOCK);

    static char pkt[1024], xml[4096];
    for (int t = 0; t < 25 && g_dlna_srv_cnt < 8; ++t) {
        int r = recvfrom(udp, pkt, sizeof(pkt) - 1, 0, NULL, NULL);
        if (r > 0) {
            pkt[r] = 0;
            char *loc = find_ci(pkt, "LOCATION:");
            if (loc) {
                loc += 9; while (*loc == ' ') loc++;
                char *eol = strpbrk(loc, "\r\n"); if (eol) *eol = 0;
                char host[64], path[128]; int port = 80;
                parse_http_url(loc, host, &port, path);
                int dup = 0;
                for (int i = 0; i < g_dlna_srv_cnt; ++i)
                    if (!strcmp(g_dlna_srvs[i].host, host) && g_dlna_srvs[i].port == port) dup = 1;
                if (!dup) {
                    DlnaServer *ds = &g_dlna_srvs[g_dlna_srv_cnt];
                    strncpy(ds->host, host, 63); ds->port = port;
                    snprintf(ds->name, 47, "DLNA Server (%s)", host);
                    strcpy(ds->ctrl_url, "/ContentDirectory/control");
                    char hreq[256];
                    snprintf(hreq, sizeof(hreq), "GET %s HTTP/1.0\r\nHost: %s:%d\r\n\r\n", path, host, port);
                    if (http_req_simple(host, port, hreq, xml, sizeof(xml)) > 0) {
                        char *fn1 = strstr(xml, "<friendlyName>");
                        char *fn2 = fn1 ? strstr(fn1, "</friendlyName>") : NULL;
                        if (fn1 && fn2 && fn2 > fn1 + 14) {
                            int nl = (int)(fn2 - (fn1 + 14)); if (nl > 46) nl = 46;
                            strncpy(ds->name, fn1 + 14, nl); ds->name[nl] = 0;
                        }
                        char *cd = strstr(xml, "ContentDirectory:1");
                        char *cu1 = cd ? strstr(cd, "<controlURL>") : NULL;
                        char *cu2 = cu1 ? strstr(cu1, "</controlURL>") : NULL;
                        if (cu1 && cu2 && cu2 > cu1 + 12) {
                            int cl = (int)(cu2 - (cu1 + 12)); if (cl > 127) cl = 127;
                            strncpy(ds->ctrl_url, cu1 + 12, cl); ds->ctrl_url[cl] = 0;
                        }
                    }
                    g_dlna_srv_cnt++;
                }
            }
        }
        sceKernelDelayThread(60000);
    }
    close(udp);
}

static void dlna_download_file(const char *url, const char *title) {
    char host[64], path[128]; int port = 80;
    parse_http_url(url, host, &port, path);
    char dest[256];
    const char *ext = strrchr(title, '.');
    int is_aud = (ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav") || !strcasecmp(ext, ".at3")));
    snprintf(dest, sizeof(dest), "%s/%s", is_aud ? "ms0:/MUSIC" : "ms0:/DOWNLOAD", title);
    sceIoMkdir("ms0:/DOWNLOAD", 0777);

    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return;
    struct sockaddr_in sa; memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET; sa.sin_port = htons(port); sa.sin_addr.s_addr = inet_addr(host);
    if (connect(s, (struct sockaddr *)&sa, sizeof(sa)) < 0) { close(s); return; }

    char req[320];
    snprintf(req, sizeof(req), "GET %s HTTP/1.0\r\nHost: %s:%d\r\n\r\n", path, host, port);
    send(s, req, strlen(req), 0);

    static u8 buf[8192];
    int r = recv(s, buf, sizeof(buf) - 1, 0);
    if (r > 0) {
        buf[r] = 0;
        char *body = strstr((char *)buf, "\r\n\r\n");
        SceUID fd = sceIoOpen(dest, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0 && body) {
            body += 4;
            int hlen = (int)(body - (char *)buf);
            if (r > hlen) sceIoWrite(fd, body, r - hlen);
            while ((r = recv(s, buf, sizeof(buf), 0)) > 0) sceIoWrite(fd, buf, r);
            sceIoClose(fd);
        }
    }
    close(s);
}

static void run_dlna_browser(void) {
    char msg[64] = "Suche UPnP/DLNA Medienserver im Heimnetz...";
    gfx_rect(0, 0, 480, 272, CX_BG);
    gfx_rect(0, 0, 480, 44, CX_TEAL);
    gfx_text(14, 18, "DLNA / UPnP Medienserver (FRITZ!Box / NAS / PC)", CX_WHITE);
    gfx_text(20, 70, msg, CX_TEXT);
    cx_flip();

    if (!ensure_wifi_connected(msg, sizeof(msg))) {
        gfx_rect(14, 64, 450, 24, CX_BG);
        gfx_text(20, 70, msg, CX_RED);
        gfx_text(20, 240, "[O] Zurueck", CX_MUTED);
        SceCtrlData p; while (1) { sceCtrlPeekBufferPositive(&p, 1); if (p.Buttons & PSP_CTRL_CIRCLE) break; cx_flip(); }
        return;
    }

    dlna_discover_servers();
    int sel = 0;
    SceCtrlData pad; u32 prev = 0;
    while (1) {
        gfx_rect(0, 44, 480, 228, CX_BG);
        if (g_dlna_srv_cnt == 0) {
            gfx_text(20, 70, "Keine DLNA-Server gefunden (FRITZ!Box Mediaserver aktiv?)", CX_RED);
            gfx_text(20, 94, "[[] Erneut scannen   |   [O] Zurueck", CX_TEXT);
        } else {
            gfx_text(16, 54, "Gefundene Medienserver (waehle mit [X]):", CX_MUTED);
            for (int i = 0; i < g_dlna_srv_cnt; ++i) {
                int y = 74 + i * 24;
                gfx_rect(14, y, 452, 20, (i == sel) ? CX_TEAL : CX_CARD);
                gfx_text(22, y + 6, g_dlna_srvs[i].name, (i == sel) ? CX_WHITE : CX_TEXT);
            }
            gfx_text(16, 248, "[X] Oeffnen  [[] Neu scannen  [O] Zurueck", CX_MUTED);
        }
        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_CIRCLE) break;
        if (pr & PSP_CTRL_SQUARE) { dlna_discover_servers(); sel = 0; }
        if (pr & PSP_CTRL_UP && g_dlna_srv_cnt > 0) sel = (sel + g_dlna_srv_cnt - 1) % g_dlna_srv_cnt;
        if (pr & PSP_CTRL_DOWN && g_dlna_srv_cnt > 0) sel = (sel + 1) % g_dlna_srv_cnt;
        if (pr & PSP_CTRL_CROSS && g_dlna_srv_cnt > 0) {
            DlnaServer *ds = &g_dlna_srvs[sel];
            char obj_id[48] = "0";
            static DlnaItem items[32];
            int icnt = 0, isel = 0;
            while (1) {
                char soap_body[512], http_post[896];
                static char sresp[16384];
                snprintf(soap_body, sizeof(soap_body),
                    "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://xmlsoap.org\" s:encodingStyle=\"http://xmlsoap.org\">"
                    "<s:Body><u:Browse xmlns:u=\"urn:schemas-upnp-org:service:ContentDirectory:1\"><ObjectID>%s</ObjectID><BrowseFlag>BrowseDirectChildren</BrowseFlag>"
                    "<Filter>*</Filter><StartingIndex>0</StartingIndex><RequestedCount>32</RequestedCount><SortCriteria></SortCriteria></u:Browse></s:Body></s:Envelope>", obj_id);
                snprintf(http_post, sizeof(http_post),
                    "POST %s HTTP/1.0\r\nHost: %s:%d\r\nContent-Type: text/xml; charset=\"utf-8\"\r\n"
                    "SOAPACTION: \"urn:schemas-upnp-org:service:ContentDirectory:1#Browse\"\r\nContent-Length: %d\r\n\r\n%s",
                    ds->ctrl_url, ds->host, ds->port, (int)strlen(soap_body), soap_body);
                icnt = 0; isel = 0;
                if (http_req_simple(ds->host, ds->port, http_post, sresp, sizeof(sresp)) > 0) {
                    char *p = sresp;
                    while (icnt < 32 && (p = strstr(p, "&lt;container ")) != NULL) {
                        char *idp = strstr(p, "id=&quot;");
                        char *tp1 = strstr(p, "&lt;dc:title&gt;");
                        char *tp2 = tp1 ? strstr(tp1, "&lt;/dc:title&gt;") : NULL;
                        if (idp && tp1 && tp2) {
                            idp += 9; char *idq = strstr(idp, "&quot;");
                            if (idq) { int l = (int)(idq - idp); if (l > 47) l = 47; strncpy(items[icnt].id, idp, l); items[icnt].id[l] = 0; }
                            tp1 += 16; int tl = (int)(tp2 - tp1); if (tl > 47) tl = 47;
                            strncpy(items[icnt].title, tp1, tl); items[icnt].title[tl] = 0;
                            items[icnt].is_dir = 1; items[icnt].url[0] = 0; icnt++;
                        }
                        p += 14;
                    }
                    p = sresp;
                    while (icnt < 32 && (p = strstr(p, "&lt;item ")) != NULL) {
                        char *tp1 = strstr(p, "&lt;dc:title&gt;");
                        char *tp2 = tp1 ? strstr(tp1, "&lt;/dc:title&gt;") : NULL;
                        char *rp1 = strstr(p, "&lt;res");
                        char *rp2 = rp1 ? strstr(rp1, "&gt;") : NULL;
                        char *rp3 = rp2 ? strstr(rp2, "&lt;/res&gt;") : NULL;
                        if (tp1 && tp2 && rp2 && rp3) {
                            tp1 += 16; int tl = (int)(tp2 - tp1); if (tl > 47) tl = 47;
                            strncpy(items[icnt].title, tp1, tl); items[icnt].title[tl] = 0;
                            rp2 += 4; int ul = (int)(rp3 - rp2); if (ul > 191) ul = 191;
                            strncpy(items[icnt].url, rp2, ul); items[icnt].url[ul] = 0;
                            items[icnt].is_dir = 0; icnt++;
                        }
                        p += 9;
                    }
                }
                int back_srv = 0;
                while (1) {
                    gfx_rect(0, 44, 480, 228, CX_BG);
                    gfx_text(16, 52, ds->name, CX_BLUE);
                    int vis = 7, scr = (isel >= vis) ? isel - vis + 1 : 0;
                    for (int i = 0; i < vis && scr + i < icnt; ++i) {
                        int idx = scr + i, y = 68 + i * 24;
                        gfx_rect(14, y, 452, 20, (idx == isel) ? CX_TEAL : CX_CARD);
                        char row_t[64];
                        snprintf(row_t, sizeof(row_t), "%s %s", items[idx].is_dir ? "[DIR]" : "[DL ]", items[idx].title);
                        gfx_text(20, y + 6, row_t, (idx == isel) ? CX_WHITE : CX_TEXT);
                    }
                    gfx_text(16, 248, "[X] Oeffnen / Download nach ms0:  [O] Zurueck", CX_MUTED);
                    sceCtrlPeekBufferPositive(&pad, 1);
                    u32 pr2 = pad.Buttons & ~prev; prev = pad.Buttons;
                    if (pr2 & PSP_CTRL_CIRCLE) { back_srv = 1; break; }
                    if (pr2 & PSP_CTRL_UP && icnt > 0) isel = (isel + icnt - 1) % icnt;
                    if (pr2 & PSP_CTRL_DOWN && icnt > 0) isel = (isel + 1) % icnt;
                    if (pr2 & PSP_CTRL_CROSS && icnt > 0) {
                        if (items[isel].is_dir) { strncpy(obj_id, items[isel].id, 47); break; }
                        else if (items[isel].url[0]) {
                            gfx_rect(80, 110, 320, 44, CX_TEAL_D);
                            gfx_text(96, 126, "Lade Datei auf SD-Karte...", CX_WHITE);
                            cx_flip();
                            dlna_download_file(items[isel].url, items[isel].title);
                        }
                    }
                    cx_flip();
                }
                if (back_srv) break;
            }
        }
        cx_flip();
    }
}

static void run_smb_nas_screen(void) {
    char msg[64] = "Verbinde mit WLAN...";
    gfx_rect(0, 0, 480, 272, CX_BG);
    gfx_rect(0, 0, 480, 44, CX_TEAL);
    gfx_text(14, 18, "SMB / CIFS & NAS-Netzwerklaufwerke", CX_WHITE);
    gfx_text(20, 70, msg, CX_TEXT);
    cx_flip();

    ensure_wifi_connected(msg, sizeof(msg));
    sceIoMkdir("ms0:/PSP/SYSTEM", 0777);
    SceUID cfd = sceIoOpen("ms0:/PSP/SYSTEM/net_drives.cfg", PSP_O_RDONLY, 0);
    if (cfd < 0) {
        cfd = sceIoOpen("ms0:/PSP/SYSTEM/net_drives.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (cfd >= 0) {
            const char *def = "# Format: Name|IP|Port|Freigabe\nFRITZ!Box NAS|192.168.178.1|445|FRITZ.NAS\nWindows PC Share|192.168.178.20|445|PSP_Share\n";
            sceIoWrite(cfd, def, strlen(def));
            sceIoClose(cfd);
        }
    } else sceIoClose(cfd);

    char names[8][32], hosts[8][32], shares[8][32];
    int ports[8], cnt = 0, sel = 0;
    cfd = sceIoOpen("ms0:/PSP/SYSTEM/net_drives.cfg", PSP_O_RDONLY, 0);
    if (cfd >= 0) {
        char buf[1024] = {0};
        int r = sceIoRead(cfd, buf, sizeof(buf) - 1);
        sceIoClose(cfd);
        if (r > 0) {
            char *ln = strtok(buf, "\r\n");
            while (ln && cnt < 8) {
                if (ln[0] != '#' && ln[0]) {
                    char *p1 = strchr(ln, '|');
                    char *p2 = p1 ? strchr(p1 + 1, '|') : NULL;
                    char *p3 = p2 ? strchr(p2 + 1, '|') : NULL;
                    if (p1 && p2 && p3) {
                        *p1 = *p2 = *p3 = 0;
                        strncpy(names[cnt], ln, 31);
                        strncpy(hosts[cnt], p1 + 1, 31);
                        ports[cnt] = atoi(p2 + 1);
                        strncpy(shares[cnt], p3 + 1, 31);
                        cnt++;
                    }
                }
                ln = strtok(NULL, "\r\n");
            }
        }
    }

    char status[64] = "Freigaben in ms0:/PSP/SYSTEM/net_drives.cfg anpassen";
    SceCtrlData pad; u32 prev = 0;
    while (1) {
        gfx_rect(0, 44, 480, 228, CX_BG);
        gfx_text(16, 54, "Gespeicherte SMB/CIFS-Laufwerke (TCP Port 445):", CX_MUTED);
        for (int i = 0; i < cnt; ++i) {
            int y = 74 + i * 26;
            gfx_rect(14, y, 452, 22, (i == sel) ? CX_TEAL : CX_CARD);
            char row[64];
            snprintf(row, sizeof(row), "%s  (\\%s\\%s)", names[i], hosts[i], shares[i]);
            gfx_text(22, y + 7, row, (i == sel) ? CX_WHITE : CX_TEXT);
        }
        gfx_text(16, 226, status, CX_BLUE);
        gfx_text(16, 248, "[X] Testen  |  [Dreieck] LAN-Scan  |  [O] Zurueck", CX_MUTED);

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_CIRCLE) break;
        if (pr & PSP_CTRL_UP && cnt > 0) sel = (sel + cnt - 1) % cnt;
        if (pr & PSP_CTRL_DOWN && cnt > 0) sel = (sel + 1) % cnt;
        if (pr & PSP_CTRL_TRIANGLE) {
            /* Schneller LAN-Scan nach SMB/NAS-Servern (Port 445) im eigenen Subnetz */
            char prefix[24] = "192.168.178.";
            char *last_dot = strrchr(g_ip_str, '.');
            if (last_dot) {
                int plen = (int)(last_dot - g_ip_str) + 1;
                if (plen > 0 && plen < 23) { memcpy(prefix, g_ip_str, plen); prefix[plen] = 0; }
            }
            cnt = 0;
            for (int host_id = 1; host_id <= 254 && cnt < 8; ++host_id) {
                if (host_id % 16 == 1) {
                    gfx_rect(14, 220, 452, 18, CX_BG);
                    char sc_msg[64];
                    snprintf(sc_msg, sizeof(sc_msg), "Scanne Subnetz %s%d..254 (Port 445)...", prefix, host_id);
                    gfx_text(16, 226, sc_msg, CX_BLUE);
                    cx_flip();
                }
                char ip_cand[32];
                snprintf(ip_cand, sizeof(ip_cand), "%s%d", prefix, host_id);
                if (strcmp(ip_cand, g_ip_str) == 0) continue;
                int ts = socket(AF_INET, SOCK_STREAM, 0);
                if (ts >= 0) {
                    int flags = fcntl(ts, F_GETFL, 0);
                    fcntl(ts, F_SETFL, flags | O_NONBLOCK);
                    struct sockaddr_in sa; memset(&sa, 0, sizeof(sa));
                    sa.sin_family = AF_INET; sa.sin_port = htons(445); sa.sin_addr.s_addr = inet_addr(ip_cand);
                    connect(ts, (struct sockaddr *)&sa, sizeof(sa));
                    fd_set wfds; FD_ZERO(&wfds); FD_SET(ts, &wfds);
                    struct timeval tv = {0, 18000}; /* 18ms Timeout pro IP -> komplettes Netz in ~4s */
                    if (select(ts + 1, NULL, &wfds, NULL, &tv) > 0) {
                        int err = 0; socklen_t elen = sizeof(err);
                        if (getsockopt(ts, SOL_SOCKET, SO_ERROR, &err, &elen) == 0 && err == 0) {
                            snprintf(names[cnt], 32, "NAS / PC #%d", cnt + 1);
                            snprintf(hosts[cnt], 32, "%s", ip_cand);
                            ports[cnt] = 445;
                            snprintf(shares[cnt], 32, "Shared");
                            cnt++;
                        }
                    }
                    close(ts);
                }
            }
            sel = 0;
            snprintf(status, sizeof(status), cnt > 0 ? "%d SMB/NAS-Server im LAN gefunden!" : "Kein Port 445 offen (Windows-Freigabe pruefen)", cnt);
        }
        if (pr & PSP_CTRL_CROSS && cnt > 0) {
            int s = socket(AF_INET, SOCK_STREAM, 0);
            struct sockaddr_in sa; memset(&sa, 0, sizeof(sa));
            sa.sin_family = AF_INET; sa.sin_port = htons(ports[sel]); sa.sin_addr.s_addr = inet_addr(hosts[sel]);
            if (s >= 0 && connect(s, (struct sockaddr *)&sa, sizeof(sa)) == 0) {
                static const u8 smb_neg[] = {
                    0x00,0x00,0x00,0x2f, 0xff,'S','M','B', 0x72, 0,0,0,0, 0x18, 0x53,0xc8,
                    0,0, 0,0,0,0,0,0,0,0, 0,0, 0xff,0xff, 0x01,0x00, 0x00,0x00, 0x00,0x00,
                    0x00, 0x0c,0x00, 0x02,'N','T',' ','L','M',' ','0','.','1','2',0x00
                };
                send(s, smb_neg, sizeof(smb_neg), 0);
                u8 rbuf[64];
                int rr = recv(s, rbuf, sizeof(rbuf), 0);
                if (rr > 8 && rbuf[4] == 0xff && rbuf[5] == 'S')
                    snprintf(status, sizeof(status), "SMB/CIFS Online! \\%s\\%s (SMB1 OK)", hosts[sel], shares[sel]);
                else
                    snprintf(status, sizeof(status), "TCP 445 offen auf %s (SMB2/3 -> FTP/DLNA nutzen)", hosts[sel]);
            } else {
                snprintf(status, sizeof(status), "Host %s:%d nicht erreichbar (IP pruefen)", hosts[sel], ports[sel]);
            }
            if (s >= 0) close(s);
        }
        cx_flip();
    }
}

#endif
