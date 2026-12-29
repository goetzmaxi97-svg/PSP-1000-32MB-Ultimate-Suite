#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "ui.h"
#include "sound.h"
#include "usb_module.h"
#include "kubridge.h"

#define USB_DIR      "ms0:/PSP/GAME/05_PSPFlipper_32MB/usb"
#define HID_PRX_PATH "ms0:/PSP/GAME/05_PSPFlipper_32MB/usb_hid.prx"
#define MAX_SCRIPTS  16

typedef struct {
    char name[32];
    char filepath[128];
} UsbScript;

static UsbScript scripts[MAX_SCRIPTS];
static int script_count = 0;
static int usb_active = 0;
static SceUID prx_modid = -1;

static void create_demo_script_if_empty(void) {
    sceIoMkdir("ms0:/PSP/GAME/05_PSPFlipper_32MB", 0777);
    sceIoMkdir(USB_DIR, 0777);

    const char* demo_path = "ms0:/PSP/GAME/05_PSPFlipper_32MB/usb/hello_world.txt";
    SceUID check = sceIoOpen(demo_path, PSP_O_RDONLY, 0777);
    if (check >= 0) {
        sceIoClose(check);
        return;
    }

    SceUID fd = sceIoOpen(demo_path, PSP_O_WRONLY | PSP_O_CREAT, 0777);
    if (fd >= 0) {
        const char* demo_content =
            "REM Demo-Makro fuer PSP-Flipper HID\n"
            "DELAY 1000\n"
            "STRING Hallo von meiner PSP-1001!\n"
            "ENTER\n";
        sceIoWrite(fd, demo_content, strlen(demo_content));
        sceIoClose(fd);
    }
}

static void scan_usb_scripts(void) {
    create_demo_script_if_empty();
    script_count = 0;

    SceUID dfd = sceIoDopen(USB_DIR);
    if (dfd < 0) return;

    SceIoDirent dir;
    memset(&dir, 0, sizeof(dir));

    while (sceIoDread(dfd, &dir) > 0 && script_count < MAX_SCRIPTS) {
        if (dir.d_name[0] == '.') continue;

        int len = strlen(dir.d_name);
        if (len > 4 && strcasecmp(dir.d_name + len - 4, ".txt") == 0) {
            strncpy(scripts[script_count].name, dir.d_name, 31);
            scripts[script_count].name[31] = '\0';
            snprintf(scripts[script_count].filepath, 128, "%s/%s", USB_DIR, dir.d_name);
            script_count++;
        }
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);
}

static int start_usb_hid(char* status_out) {
    if (usb_active) return 0;

    int state = sceUsbGetState();
    if (!(state & PSP_USB_CABLE_CONNECTED)) {
        sound_play(SFX_ERROR);
        strcpy(status_out, "FEHLER: Kein Mini-USB Kabel verbunden!");
        return -1;
    }

    if (prx_modid < 0) {
        prx_modid = kuKernelLoadModule(HID_PRX_PATH, 0, NULL);
        if (prx_modid >= 0) {
            int status;
            sceKernelStartModule(prx_modid, 0, NULL, &status, NULL);
        }
    }

    sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbActivate(0x1C8);
    usb_active = 1;
    sound_play(SFX_SELECT);

    if (prx_modid >= 0) {
        strcpy(status_out, "USB-HID Treiber aktiv! Bereit.");
    } else {
        strcpy(status_out, "USB aktiv (Hinweis: usb_hid.prx fehlt).");
    }
    return 0;
}

static void stop_usb_hid(void) {
    if (!usb_active) return;
    sceUsbDeactivate(0x1C8);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    usb_active = 0;
}

static void execute_usb_script(const UsbScript* scr, char* status_out) {
    if (!usb_active) {
        if (start_usb_hid(status_out) < 0) return;
    }

    SceUID fd = sceIoOpen(scr->filepath, PSP_O_RDONLY, 0777);
    if (fd < 0) {
        sound_play(SFX_ERROR);
        strcpy(status_out, "FEHLER: Skript-Datei nicht lesbar.");
        return;
    }

    sound_play(SFX_SELECT);

    char line[256];
    int i = 0;
    char c;
    int line_num = 0;

    while (1) {
        int r = sceIoRead(fd, &c, 1);
        if (r <= 0 || c == '\n') {
            line[i] = '\0';
            if (i > 0 && line[i - 1] == '\r') line[i - 1] = '\0';

            if (strlen(line) > 0 && strncmp(line, "REM", 3) != 0) {
                line_num++;

                gfx_clear(COL_BLACK);
                ui_draw_header();
                gfx_rect_outline(60, 82, 360, 96, COL_ORANGE);
                gfx_rect(62, 84, 356, 22, COL_ORANGE);
                gfx_text(135, 91, "[SENDE USB-HID MAKRO]", COL_BLACK, 0, 1);

                char step_txt[64];
                snprintf(step_txt, sizeof(step_txt), "Befehl #%d: %.32s", line_num, line);
                gfx_text(78, 120, step_txt, COL_ORANGE, 0, 1);

                gfx_rect_outline(78, 144, 324, 14, COL_ORANGE);
                int bar_w = ((line_num * 40) % 320);
                if (bar_w < 30) bar_w = 30;
                gfx_rect(80, 146, bar_w, 10, COL_ORANGE);
                gfx_swap_buffers();

                if (strncmp(line, "DELAY ", 6) == 0) {
                    int ms = atoi(line + 6);
                    if (ms > 0 && ms <= 10000) {
                        sceKernelDelayThread(ms * 1000);
                    }
                } else if (strncmp(line, "STRING ", 7) == 0) {
                    const char* text = line + 7;
                    sceKernelDelayThread(strlen(text) * 25000);
                } else if (strcmp(line, "ENTER") == 0) {
                    sceKernelDelayThread(50000);
                }
            }

            i = 0;
            if (r <= 0) break;
        } else if (i < (int)sizeof(line) - 1) {
            line[i++] = c;
        }
    }

    sceIoClose(fd);
    ui_add_xp(10);
    snprintf(status_out, 64, "Makro fertig (%d Befehle gesendet).", line_num);
}

void usb_module_run(void) {
    scan_usb_scripts();

    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    int selected = 0;
    int scroll_offset = 0;
    const int visible_rows = 8;
    char status_msg[64] = "Mini-USB mit PC verbinden & Skript waehlen.";

    while (1) {
        int total_items = script_count + 2;

        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~old_pad.Buttons;

        if (pressed & PSP_CTRL_DOWN) {
            selected = (selected + 1) % total_items;
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_UP) {
            selected = (selected - 1 + total_items) % total_items;
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_CIRCLE) {
            stop_usb_hid();
            sound_play(SFX_CLICK);
            sceKernelDelayThread(120000);
            break;
        }

        if (pressed & PSP_CTRL_CROSS) {
            if (selected == 0) {
                if (!usb_active) {
                    start_usb_hid(status_msg);
                } else {
                    stop_usb_hid();
                    sound_play(SFX_CLICK);
                    strcpy(status_msg, "USB-Verbindung getrennt.");
                }
            } else if (selected == 1) {
                sound_play(SFX_SELECT);
                scan_usb_scripts();
                snprintf(status_msg, 64, "Ordner gescannt: %d Skripte gefunden.", script_count);
            } else {
                execute_usb_script(&scripts[selected - 2], status_msg);
            }
        }

        old_pad = pad;

        if (selected >= 2) {
            int s_idx = selected - 2;
            if (s_idx < scroll_offset) scroll_offset = s_idx;
            if (s_idx >= scroll_offset + visible_rows) scroll_offset = s_idx - visible_rows + 1;
        } else {
            scroll_offset = 0;
        }

        gfx_clear(COL_BLACK);
        ui_draw_header();

        const char* btn0 = usb_active ? "USB TRENNEN" : "USB VERBINDEN";
        const char* btn1 = "RELOAD .TXT";

        if (selected == 0) {
            gfx_rect(12, 30, 224, 24, COL_ORANGE);
            gfx_text(60, 38, btn0, COL_BLACK, 0, 1);
        } else {
            gfx_rect_outline(12, 30, 224, 24, COL_ORANGE);
            gfx_text(60, 38, btn0, COL_ORANGE, 0, 1);
        }

        if (selected == 1) {
            gfx_rect(244, 30, 224, 24, COL_ORANGE);
            gfx_text(308, 38, btn1, COL_BLACK, 0, 1);
        } else {
            gfx_rect_outline(244, 30, 224, 24, COL_ORANGE);
            gfx_text(308, 38, btn1, COL_ORANGE, 0, 1);
        }

        gfx_rect_outline(12, 60, 456, 158, COL_ORANGE);

        for (int r = 0; r < visible_rows; r++) {
            int idx = scroll_offset + r;
            if (idx >= script_count) break;

            int ry = 65 + r * 19;
            char row_txt[64];
            snprintf(row_txt, sizeof(row_txt), "[SCRIPT] %-36.36s", scripts[idx].name);

            if (selected == idx + 2) {
                gfx_rect(16, ry - 2, 448, 17, COL_ORANGE);
                gfx_text(22, ry + 2, row_txt, COL_BLACK, 0, 1);
            } else {
                gfx_text(22, ry + 2, row_txt, COL_ORANGE, 0, 1);
            }
        }

        gfx_rect_outline(12, 224, 456, 20, COL_DARK_ORG);
        gfx_text(18, 230, status_msg, COL_ORANGE, 0, 1);

        gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
        gfx_text(12, 257, "[Hoch/Runter] Waehlen   [X] Ausfuehren   [O] Zurueck", COL_ORANGE, 0, 1);

        gfx_swap_buffers();
    }
}
