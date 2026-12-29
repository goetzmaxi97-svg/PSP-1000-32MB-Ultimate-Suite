#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psputility.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>

/* User-Mode WLAN BSS Scan Prototypen (PSPSDK handlers in -lpspnet_apctl) */
int sceNetApctlScanUser(void);
int sceNetApctlGetBSSDescIDListUser(int *size, void *buf);
int sceNetApctlGetBSSDescEntryUser(int id, int infoId, union SceNetApctlInfo *info);

#include <pspwlan.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "ui.h"
#include "sound.h"
#include "wifi_module.h"

#define MAX_APS 16

typedef struct {
    char ssid[33];
    unsigned char bssid[6];
    int channel;
    int rssi;
} ScannedAP;

static ScannedAP ap_list[MAX_APS];
static int ap_count = 0;
static int net_initialized = 0;

static const char* lookup_vendor_oui(const unsigned char b[6]) {
    unsigned int oui = ((unsigned int)b[0] << 16) | ((unsigned int)b[1] << 8) | b[2];
    if (oui == 0x00040E || oui == 0x00150C || oui == 0x001C4A || oui == 0x001F3F ||
        oui == 0x0024FE || oui == 0x246511 || oui == 0x3431C4 || oui == 0x3810D5 ||
        oui == 0x444E6D || oui == 0x5C4979 || oui == 0x7CFF4D || oui == 0x9CC7A6 ||
        oui == 0xBC0543 || oui == 0xC80E14 || oui == 0xDC396F || oui == 0xE0286D) return "AVM FRITZ!Box";
    if (oui == 0x001D19 || oui == 0x00264D || oui == 0x1883BF || oui == 0x743170 || oui == 0x880355) return "Telekom Speedport";
    if (oui == 0x002719 || oui == 0x14CC20 || oui == 0x50C7BF || oui == 0x60E327 || oui == 0x98DAC4 || oui == 0xB0BE76) return "TP-Link";
    if (oui == 0x001FC6 || oui == 0x049226 || oui == 0x10BF48 || oui == 0x2C56DC || oui == 0xAC9E17) return "ASUS";
    if (oui == 0x001E2A || oui == 0x204E7F || oui == 0x4494FC || oui == 0xA021B7 || oui == 0xC03F0E) return "Netgear";
    if (oui == 0x000393 || oui == 0x0017F2 || oui == 0x28CFE9 || oui == 0xA45E60 || oui == 0xF0DCE2) return "Apple";
    if (oui == 0x001632 || oui == 0x002119 || oui == 0x3423BA || oui == 0x8C7712 || oui == 0xCC07AB) return "Samsung";
    return "Unbekannt";
}

static void draw_signal_bars(int x, int y, int rssi, unsigned int fg_col, unsigned int dim_col) {
    int bars = (rssi + 15) / 20;
    if (bars < 1 && rssi > 0) bars = 1;
    if (bars > 5) bars = 5;

    for (int b = 0; b < 5; b++) {
        int bar_h = 4 + b * 2;
        int bx = x + b * 5;
        int by = y + (12 - bar_h);
        gfx_rect(bx, by, 3, bar_h, (b < bars) ? fg_col : dim_col);
    }
}

static int init_wifi_stack(char* status_out) {
    if (net_initialized) return 0;

    if (sceWlanGetSwitchState() != 1) {
        sound_play(SFX_ERROR);
        strcpy(status_out, "FEHLER: WLAN-Schalter an der PSP ist AUS!");
        return -1;
    }

    sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
    sceUtilityLoadNetModule(PSP_NET_MODULE_INET);

    if (sceNetInit(0x20000, 0x20, 0x1000, 0x20, 0x1000) < 0 ||
        sceNetInetInit() < 0 ||
        sceNetApctlInit(0x8000, 0x30) < 0) {
        sound_play(SFX_ERROR);
        strcpy(status_out, "FEHLER: Netzwerk-Stack Init fehlgeschlagen.");
        return -1;
    }

    sceKernelDelayThread(300000);
    net_initialized = 1;
    return 0;
}

static void perform_wifi_scan(char* status_out) {
    if (sceWlanGetSwitchState() != 1) {
        sound_play(SFX_ERROR);
        strcpy(status_out, "FEHLER: Bitte WLAN-Schalter links auf ON!");
        return;
    }

    if (init_wifi_stack(status_out) < 0) return;

    sound_play(SFX_SELECT);

    gfx_clear(COL_BLACK);
    ui_draw_header();
    gfx_round_rect_outline(90, 95, 300, 70, COL_ORANGE);
    gfx_rect(92, 97, 296, 22, COL_ORANGE);
    gfx_text(135, 104, "[2.4 GHz WI-FI SCANNER]", COL_BLACK, 0, 1);
    gfx_text(112, 134, "Suche Access Points auf Kanal 1-13...", COL_ORANGE, 0, 1);
    gfx_swap_buffers();

    sceNetApctlDisconnect();
    sceKernelDelayThread(150000);
    if (sceNetApctlScanUser() < 0) {
        sound_play(SFX_ERROR);
        strcpy(status_out, "FEHLER: Scan konnte nicht starten.");
        return;
    }

    sceKernelDelayThread(1500000);

    unsigned char scan_buf[0x1000];
    int buf_size = sizeof(scan_buf);
    memset(scan_buf, 0, buf_size);

    if (sceNetApctlGetBSSDescIDListUser(&buf_size, scan_buf) < 0) {
        strcpy(status_out, "Keine 2.4 GHz Netze gefunden.");
        ap_count = 0;
        return;
    }

    int* id_list = (int*)scan_buf;
    int num_ids = buf_size / sizeof(int);
    ap_count = 0;

    for (int i = 0; i < num_ids && ap_count < MAX_APS; i++) {
        union SceNetApctlInfo info;
        memset(&info, 0, sizeof(info));

        if (sceNetApctlGetBSSDescEntryUser(id_list[i], PSP_NET_APCTL_INFO_SSID, &info) == 0) {
            if (strlen(info.ssid) == 0) {
                strcpy(ap_list[ap_count].ssid, "<Verstecktes Netz>");
            } else {
                strncpy(ap_list[ap_count].ssid, info.ssid, 32);
                ap_list[ap_count].ssid[32] = '\0';
            }
        } else {
            strcpy(ap_list[ap_count].ssid, "Unbekannt");
        }

        if (sceNetApctlGetBSSDescEntryUser(id_list[i], PSP_NET_APCTL_INFO_BSSID, &info) == 0) {
            memcpy(ap_list[ap_count].bssid, info.bssid, 6);
        }
        if (sceNetApctlGetBSSDescEntryUser(id_list[i], PSP_NET_APCTL_INFO_CHANNEL, &info) == 0) {
            ap_list[ap_count].channel = info.channel;
        }
        if (sceNetApctlGetBSSDescEntryUser(id_list[i], PSP_NET_APCTL_INFO_STRENGTH, &info) == 0) {
            ap_list[ap_count].rssi = info.strength;
        }
        ap_count++;
    }

    ui_add_xp(10);
    snprintf(status_out, 64, "Scan fertig: %d WLAN-Netze gefunden!", ap_count);
}
void wifi_module_run(void) {
    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    char status_msg[64] = "Druecke [X] um einen 2.4 GHz Scan zu starten.";
    int selected = 0;
    int scroll_offset = 0;
    const int visible_rows = 8;

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~old_pad.Buttons;

        if (pressed & PSP_CTRL_CIRCLE) {
            sound_play(SFX_CLICK);
            sceKernelDelayThread(120000);
            break;
        }
        if (pressed & PSP_CTRL_CROSS) {
            perform_wifi_scan(status_msg);
            selected = 0;
            scroll_offset = 0;
        }
        if (ap_count > 0) {
            if (pressed & PSP_CTRL_DOWN) {
                selected = (selected + 1) % ap_count;
                sound_play(SFX_CLICK);
            }
            if (pressed & PSP_CTRL_UP) {
                selected = (selected - 1 + ap_count) % ap_count;
                sound_play(SFX_CLICK);
            }
        }

        old_pad = pad;

        if (selected < scroll_offset) scroll_offset = selected;
        if (selected >= scroll_offset + visible_rows) scroll_offset = selected - visible_rows + 1;

        gfx_clear(COL_BLACK);
        ui_draw_header();

        gfx_rect(12, 28, 456, 20, COL_DARK_ORG);
        gfx_text(20, 34, "SSID (NETZWERK)        CH   MAC-ADRESSE         SIGNAL", COL_ORANGE, 0, 1);

        if ((pressed & PSP_CTRL_SQUARE) && ap_count > 0) {
            sceIoMkdir("ms0:/PSP/GAME/05_PSPFlipper_32MB", 0777);
            SceUID lfd = sceIoOpen("ms0:/PSP/GAME/05_PSPFlipper_32MB/wifi_scan.log", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
            if (lfd >= 0) {
                char line[128];
                int hlen = snprintf(line, sizeof(line), "=== PSPFlipper Wi-Fi Scan (%d APs) ===\r\n", ap_count);
                sceIoWrite(lfd, line, hlen);
                for (int i = 0; i < ap_count; i++) {
                    int llen = snprintf(line, sizeof(line), "%-24s | CH:%02d | %02X:%02X:%02X:%02X:%02X:%02X | RSSI:%3d%%\r\n",
                        ap_list[i].ssid, ap_list[i].channel,
                        ap_list[i].bssid[0], ap_list[i].bssid[1], ap_list[i].bssid[2],
                        ap_list[i].bssid[3], ap_list[i].bssid[4], ap_list[i].bssid[5],
                        ap_list[i].rssi);
                    sceIoWrite(lfd, line, llen);
                }
                sceIoClose(lfd);
                sound_play(SFX_SELECT);
                ui_add_xp(15);
                strcpy(status_msg, "Gespeichert: ms0:/PSP/GAME/05_PSPFlipper_32MB/wifi_scan.log");
            }
        }
        if ((pressed & PSP_CTRL_TRIANGLE) && ap_count > 0) {
            int sig = ap_list[selected].rssi;
            sound_play(sig >= 60 ? SFX_LEVELUP : (sig >= 30 ? SFX_IR_CHIRP : SFX_CLICK));
            snprintf(status_msg, 64, "%s | %d%% (CH %d) | %s", ap_list[selected].ssid, sig, ap_list[selected].channel, lookup_vendor_oui(ap_list[selected].bssid));
        }

        gfx_round_rect_outline(12, 50, 456, 168, COL_ORANGE);

        if (ap_count == 0) {
            gfx_text(26, 80, "Noch keine Netze gescannt.", COL_ORANGE, 0, 1);
            gfx_text(26, 102, "1. WLAN-Schalter links auf ON schieben", COL_ORANGE, 0, 1);
            gfx_text(26, 120, "2. Taste [X] druecken zum Scannen", COL_ORANGE, 0, 1);
        } else {
            for (int r = 0; r < visible_rows; r++) {
                int idx = scroll_offset + r;
                if (idx >= ap_count) break;

                int ry = 55 + r * 20;
                int is_sel = (idx == selected);

                if (is_sel) {
                    gfx_round_rect(16, ry - 2, 448, 18, COL_ORANGE);
                }

                unsigned int fg  = is_sel ? COL_BLACK : COL_ORANGE;
                unsigned int dim = COL_DARK_ORG;

                char row_txt[64];
                snprintf(row_txt, sizeof(row_txt), "%-20.20s  %2d   %02X:%02X:%02X:%02X:%02X:%02X",
                    ap_list[idx].ssid, ap_list[idx].channel,
                    ap_list[idx].bssid[0], ap_list[idx].bssid[1], ap_list[idx].bssid[2],
                    ap_list[idx].bssid[3], ap_list[idx].bssid[4], ap_list[idx].bssid[5]);

                gfx_text(20, ry + 3, row_txt, fg, 0, 1);

                draw_signal_bars(392, ry + 1, ap_list[idx].rssi, fg, dim);
                char pct_txt[16];
                snprintf(pct_txt, sizeof(pct_txt), "%3d%%", ap_list[idx].rssi);
                gfx_text(424, ry + 3, pct_txt, fg, 0, 1);
            }
        }

        gfx_round_rect_outline(12, 224, 456, 20, COL_DARK_ORG);
        gfx_text(18, 230, status_msg, COL_ORANGE, 0, 1);

        gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
        gfx_text(12, 257, "[X] Scan  [Quadrat] Log  [Dreieck] Radar  [O] Zurueck", COL_ORANGE, 0, 1);

        gfx_swap_buffers();
    }
}

void wifi_module_shutdown(void) {
    if (!net_initialized) return;
    sceNetApctlTerm();
    sceNetInetTerm();
    sceNetTerm();
    sceUtilityUnloadNetModule(PSP_NET_MODULE_INET);
    sceUtilityUnloadNetModule(PSP_NET_MODULE_COMMON);
    net_initialized = 0;
}
