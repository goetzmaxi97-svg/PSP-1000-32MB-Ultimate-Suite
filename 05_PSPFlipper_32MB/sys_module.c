#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <pspwlan.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "ui.h"
#include "sound.h"
#include "ir_parser.h"
#include "sys_module.h"
#include "kubridge.h"

#define MAX_VIEW_PROFILES 32

static const char* get_psp_model_name(int model_id) {
    switch (model_id) {
        case 0:  return "PSP-1000/1001 (Fat - IrDA OK!)";
        case 1:  return "PSP-2000 (Slim - Kein IrDA)";
        case 2:  return "PSP-3000 (Bright - Kein IrDA)";
        case 3:  return "PSP-3000 (04g - Kein IrDA)";
        case 4:  return "PSP-N1000 (Go - Kein IrDA)";
        case 10: return "PSP-E1000 (Street - Kein IrDA)";
        default: return "Unbekannt / Emulator";
    }
}

static int check_irda_hardware(void) {
    SceUID fd = sceIoOpen("irda0:", PSP_O_WRONLY, 0);
    if (fd >= 0) {
        sceIoClose(fd);
        return 1;
    }
    return 0;
}

static int load_profiles_for_view(IRProfile* list) {
    SceUID fd = sceIoOpen(LEARNED_FILE, PSP_O_RDONLY, 0777);
    if (fd < 0) return 0;

    int count = 0;
    while (count < MAX_VIEW_PROFILES && sceIoRead(fd, &list[count], sizeof(IRProfile)) == sizeof(IRProfile)) {
        count++;
    }
    sceIoClose(fd);
    return count;
}

static void draw_hw_tab(int model_id, int irda_ok) {
    int cpu = scePowerGetCpuClockFrequency();
    int bus = scePowerGetBusClockFrequency();
    int volt = scePowerGetBatteryVolt();
    int temp = scePowerGetBatteryTemp();
    int wlan_sw = sceWlanGetSwitchState();
    SceSize free_ram = sceKernelTotalFreeMemSize();

    unsigned char mac[8] = {0};
    sceWlanGetEtherAddr(mac);

    gfx_rect_outline(12, 60, 456, 182, COL_ORANGE);

    char line[64];
    int y = 70;
    int step = 21;

    snprintf(line, sizeof(line), "Modell (ID %d): %s", model_id, get_psp_model_name(model_id));
    gfx_text(22, y, line, COL_ORANGE, 0, 1); y += step;

    snprintf(line, sizeof(line), "IR-Port (irda0): %s", irda_ok ? "AKTIV & BEREIT" : "NICHT GEFUNDEN");
    gfx_text(22, y, line, COL_ORANGE, 0, 1); y += step;

    snprintf(line, sizeof(line), "WLAN-Schalter  : %s", (wlan_sw == 1) ? "ON (2.4 GHz aktiv)" : "OFF (Ausgeschaltet)");
    gfx_text(22, y, line, COL_ORANGE, 0, 1); y += step;

    snprintf(line, sizeof(line), "WLAN-MAC       : %02X:%02X:%02X:%02X:%02X:%02X",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    gfx_text(22, y, line, COL_ORANGE, 0, 1); y += step;

    snprintf(line, sizeof(line), "CPU / Bus Takt : %d MHz / %d MHz", cpu, bus);
    gfx_text(22, y, line, COL_ORANGE, 0, 1); y += step;

    snprintf(line, sizeof(line), "Freier RAM     : %.2f MB (%u Bytes)", free_ram / (1024.0f * 1024.0f), (unsigned int)free_ram);
    gfx_text(22, y, line, COL_ORANGE, 0, 1); y += step;

    snprintf(line, sizeof(line), "Akku-Diagnose  : %d mV | Temp: %d C", volt, temp);
    gfx_text(22, y, line, COL_ORANGE, 0, 1); y += step;

    unsigned int buf[5];
    unsigned int *pbuf = buf;
    if (sceIoDevctl("ms0:", 0x02425818, &pbuf, sizeof(pbuf), NULL, 0) >= 0) {
        unsigned long long free_ms = (unsigned long long)buf[1] * (unsigned long long)buf[3] * (unsigned long long)buf[4];
        snprintf(line, sizeof(line), "Memory Stick   : %.1f MB frei", free_ms / (1024.0f * 1024.0f));
    } else {
        strcpy(line, "Memory Stick   : Nicht eingelegt / Unbekannt");
    }
    gfx_text(22, y, line, COL_ORANGE, 0, 1);
}

static void draw_hex_tab(IRProfile* list, int count, int sel_idx, const char* status) {
    gfx_rect_outline(12, 60, 456, 158, COL_ORANGE);

    if (count == 0) {
        gfx_text(24, 80, "Keine gelernten IR-Signale gespeichert.", COL_ORANGE, 0, 1);
        gfx_text(24, 102, "Datei: ms0:/PSP/GAME/05_PSPFlipper_32MB/ir_learned.dat", COL_ORANGE, 0, 1);
        gfx_text(24, 124, "Nutze im IR-Menue [IR-LERNEN] zum Aufnehmen.", COL_ORANGE, 0, 1);
    } else {
        IRProfile* p = &list[sel_idx];

        gfx_rect(14, 62, 452, 20, COL_DARK_ORG);
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Signal [%d/%d]: %-22s (%d Bytes)", sel_idx + 1, count, p->name, p->length);
        gfx_text(20, 68, hdr, COL_ORANGE, 0, 1);

        // Hex-Dump in Zeilen zu je 12 Bytes darstellen
        int bytes_per_row = 12;
        for (int offset = 0; offset < p->length; offset += bytes_per_row) {
            int row = offset / bytes_per_row;
            if (row >= 6) break;

            char hex_line[64];
            int pos = snprintf(hex_line, sizeof(hex_line), "%02X: ", offset);

            for (int b = 0; b < bytes_per_row; b++) {
                if (offset + b < p->length) {
                    pos += snprintf(hex_line + pos, sizeof(hex_line) - pos, "%02X ", p->payload[offset + b]);
                }
            }
            gfx_text(24, 92 + row * 19, hex_line, COL_ORANGE, 0, 1);
        }
    }

    gfx_rect_outline(12, 224, 456, 20, COL_DARK_ORG);
    gfx_text(18, 230, status, COL_ORANGE, 0, 1);
}

void sys_module_run(void) {
    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    int tab = 0;
    int model_id = kuKernelGetModel();
    int irda_ok = check_irda_hardware();

    IRProfile learned_list[MAX_VIEW_PROFILES];
    int learned_count = load_profiles_for_view(learned_list);
    int hex_selected = 0;
    char status_msg[64] = "[Hoch/Runter] Signal | [Dreieck] Loeschen";

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~old_pad.Buttons;

        if (pressed & PSP_CTRL_CIRCLE) {
            sound_play(SFX_CLICK);
            sceKernelDelayThread(120000);
            break;
        }

        if (pressed & PSP_CTRL_RTRIGGER && tab != 1) {
            tab = 1;
            sound_play(SFX_CLICK);
            learned_count = load_profiles_for_view(learned_list);
            if (hex_selected >= learned_count) hex_selected = 0;
        }
        if (pressed & PSP_CTRL_LTRIGGER && tab != 0) {
            tab = 0;
            sound_play(SFX_CLICK);
        }

        if (tab == 1) {
            if (learned_count > 0) {
                if (pressed & PSP_CTRL_DOWN || pressed & PSP_CTRL_RIGHT) {
                    hex_selected = (hex_selected + 1) % learned_count;
                    sound_play(SFX_CLICK);
                }
                if (pressed & PSP_CTRL_UP || pressed & PSP_CTRL_LEFT) {
                    hex_selected = (hex_selected - 1 + learned_count) % learned_count;
                    sound_play(SFX_CLICK);
                }
            }

            if (pressed & PSP_CTRL_TRIANGLE && learned_count > 0) {
                if (sceIoRemove(LEARNED_FILE) >= 0) {
                    learned_count = 0;
                    hex_selected = 0;
                    sound_play(SFX_SELECT);
                    strcpy(status_msg, "ir_learned.dat erfolgreich geloescht!");
                } else {
                    sound_play(SFX_ERROR);
                    strcpy(status_msg, "Fehler beim Loeschen der Datei.");
                }
            }
        }

        old_pad = pad;

        gfx_clear(COL_BLACK);
        ui_draw_header();

        // Zwei Tab-Buttons oben
        if (tab == 0) {
            gfx_rect(12, 30, 224, 24, COL_ORANGE);
            gfx_text(44, 38, "[L] HARDWARE-DIAGNOSE", COL_BLACK, 0, 1);

            gfx_rect_outline(244, 30, 224, 24, COL_ORANGE);
            gfx_text(286, 38, "[R] IR HEX-VIEWER", COL_ORANGE, 0, 1);

            draw_hw_tab(model_id, irda_ok);

            gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
            gfx_text(12, 257, "[R] IR Hex-Viewer   [O] Zurueck zum Hauptmenue", COL_ORANGE, 0, 1);
        } else {
            gfx_rect_outline(12, 30, 224, 24, COL_ORANGE);
            gfx_text(44, 38, "[L] HARDWARE-DIAGNOSE", COL_ORANGE, 0, 1);

            gfx_rect(244, 30, 224, 24, COL_ORANGE);
            gfx_text(286, 38, "[R] IR HEX-VIEWER", COL_BLACK, 0, 1);

            draw_hex_tab(learned_list, learned_count, hex_selected, status_msg);

            gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
            gfx_text(12, 257, "[L] Hardware   [Hoch/Runter] Wahl   [Dreieck] Del   [O] Back", COL_ORANGE, 0, 1);
        }

        gfx_swap_buffers();
    }
}
