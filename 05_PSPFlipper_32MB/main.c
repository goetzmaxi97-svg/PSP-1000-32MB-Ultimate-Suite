#include <psputility.h>
#include "kubridge.h"
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <pspusb.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "sound.h"
#include "ui.h"
#include "ir_module.h"
#include "usb_module.h"
#include "wifi_module.h"
#include "audio_module.h"
#include "gen_module.h"
#include "sys_module.h"

PSP_MODULE_INFO("PSPFlipper", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(4096);

typedef enum {
    MENU_INFRARED = 0,
    MENU_BADUSB,
    MENU_WIFI,
    MENU_AUDIO,
    MENU_GEN,
    MENU_SYSINFO,
    MENU_EXIT,
    MENU_COUNT
} MenuOption;

const char* menu_labels[MENU_COUNT] = {
    "INFRARED (IR)",
    "USB-HID MAKROS",
    "WI-FI SCANNER",
    "AUDIO & MORSE",
    "KEY GENERATOR",
    "SYSTEM & HEX",
    "BEENDEN"
};

// Gibt alle Hardware-Ressourcen sauber frei und kehrt ins XMB zurück
static void cleanup_and_exit(void) {
    scePowerSetClockFrequency(222, 222, 111); // Standard-Takt vor Exit wiederherstellen
    sound_shutdown();
    wifi_module_shutdown();
    sceUsbDeactivate(0x1C8);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceKernelExitGame();
}

int exit_callback(int arg1, int arg2, void *common) {
    cleanup_and_exit();
    return 0;
}

int callback_thread(SceSize args, void *argp) {
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

int setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) {
        sceKernelStartThread(thid, 0, 0);
    }
    return thid;
}

static void play_boot_splash(void) {
    sound_play(SFX_LEVELUP);

    for (int step = 0; step <= 45; step++) {
        gfx_clear(COL_BLACK);

        gfx_round_rect_outline(16, 16, SCREEN_WIDTH - 32, SCREEN_HEIGHT - 32, COL_ORANGE);
        gfx_round_rect_outline(20, 20, SCREEN_WIDTH - 40, SCREEN_HEIGHT - 40, COL_ORANGE);

        gfx_draw_dolphin_sprite(204, 48, step / 8, 3);

        gfx_text(112, 114, "PSP-FLIPPER OS", COL_ORANGE, 0, 2);
        gfx_text(132, 142, "v1.0 | PSP-1001 EDITION", COL_ORANGE, 0, 1);

        int bar_x = 90;
        int bar_y = 175;
        int bar_w = 300;
        gfx_round_rect_outline(bar_x, bar_y, bar_w, 18, COL_ORANGE);
        int fill = ((bar_w - 4) * step) / 45;
        if (fill > 0) {
            gfx_rect(bar_x + 2, bar_y + 2, fill, 14, COL_ORANGE);
        }

        const char* boot_msg = (step < 15) ? "Init IrDA & RNG..." :
                               (step < 30) ? "Mount ms0:/PSP/GAME/05_PSPFlipper_32MB..." :
                                             "Ready to Hack!";
        gfx_text(165, 204, boot_msg, COL_ORANGE, 0, 1);

        gfx_swap_buffers();
    }
    sceKernelDelayThread(250000);
}

static void draw_pixel_menu(int selected) {
    int panel_x = 12;
    int panel_y = 30;
    int item_h  = 27;

    for (int i = 0; i < MENU_COUNT; i++) {
        int y = panel_y + i * (item_h + 3);

        if (i == selected) {
            gfx_round_rect(panel_x, y, 236, item_h, COL_ORANGE);
            gfx_draw_icon(panel_x + 10, y + 2, i, COL_BLACK);
            gfx_text(panel_x + 42, y + 10, menu_labels[i], COL_BLACK, 0, 1);
        } else {
            gfx_round_rect_outline(panel_x, y, 236, item_h, COL_ORANGE);
            gfx_draw_icon(panel_x + 10, y + 2, i, COL_ORANGE);
            gfx_text(panel_x + 42, y + 10, menu_labels[i], COL_ORANGE, 0, 1);
        }
    }
}

static void draw_dolphin_card(int tick) {
    int bx = 262;
    int by = 30;
    int bw = 206;
    int bh = 208;

    gfx_round_rect_outline(bx, by, bw, bh, COL_ORANGE);
    gfx_round_rect_outline(bx + 2, by + 2, bw - 4, bh - 4, COL_ORANGE);

    gfx_round_rect_outline(bx + 14, by + 14, bw - 28, 30, COL_ORANGE);
    const char* quotes[4] = {
        "Eco-Mode: 111 MHz!",
        "Hack the Planet!",
        "PSP-1001 Power!",
        "Druecke [Dreieck] LCD!"
    };
    gfx_text(bx + 22, by + 25, quotes[(tick / 180) % 4], COL_ORANGE, 0, 1);

    int level = ui_get_level();
    int bounce = ((tick / 30) % 2 == 0) ? 0 : -3;
    gfx_draw_dolphin_sprite(bx + 66, by + 72 + bounce, tick / 30, level);

    int xp = ui_get_xp();
    int next_xp = (level == 1) ? 50 : (level == 2) ? 150 : 300;
    int progress = (xp >= 300) ? 100 : ((xp * 100) / next_xp);

    char xp_str[32];
    snprintf(xp_str, sizeof(xp_str), "XP: %d / %d", xp, next_xp);
    gfx_text(bx + 16, by + 156, xp_str, COL_ORANGE, 0, 1);

    gfx_round_rect_outline(bx + 16, by + 170, bw - 32, 16, COL_ORANGE);
    int bar_fill = ((bw - 36) * progress) / 100;
    if (bar_fill > 0) {
        gfx_rect(bx + 18, by + 172, bar_fill, 12, COL_ORANGE);
    }
}

static void draw_footer(void) {
    gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
    gfx_text(6, 257, "[X] Start  [Dreieck] LCD  [L] Grid  [SELECT] Ton  [HOME] Exit", COL_ORANGE, 0, 1);
}

int main(void) {
    setup_callbacks();
    sound_init();
    ui_init();
    sceUtilityLoadModule(PSP_MODULE_IRDA);
    kuKernelLoadModule("flash0:/kd/irda.prx", 0, NULL);
    gfx_init();

    play_boot_splash();

    // Nach dem Booten in den Akku-Sparmodus (111 MHz CPU / 55 MHz Bus) wechseln
    scePowerSetClockFrequency(111, 111, 55);

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    int selected = 0;
    int tick = 0;

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~old_pad.Buttons;

        if (pressed & PSP_CTRL_DOWN) {
            selected = (selected + 1) % MENU_COUNT;
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_UP) {
            selected = (selected - 1 + MENU_COUNT) % MENU_COUNT;
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_SELECT) {
            sound_toggle_mute();
        }
        if (pressed & PSP_CTRL_TRIANGLE) {
            gfx_toggle_theme();
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_LTRIGGER) {
            gfx_toggle_grid();
            sound_play(SFX_CLICK);
        }

        if (pressed & PSP_CTRL_CROSS) {
            if (selected == MENU_EXIT) {
                cleanup_and_exit();
            } else {
                sound_play(SFX_SELECT);
                ui_add_xp(10);

                // Für aktive Module auf 222 MHz hochtakten
                scePowerSetClockFrequency(222, 222, 111);

                if (selected == MENU_INFRARED) {
                    ir_module_run();
                } else if (selected == MENU_BADUSB) {
                    usb_module_run();
                } else if (selected == MENU_WIFI) {
                    wifi_module_run();
                } else if (selected == MENU_AUDIO) {
                    audio_module_run();
                } else if (selected == MENU_GEN) {
                    gen_module_run();
                } else if (selected == MENU_SYSINFO) {
                    sys_module_run();
                }

                // Zurück im Hauptmenü wieder Akku sparen (111 MHz)
                scePowerSetClockFrequency(111, 111, 55);
            }
        }

        old_pad = pad;

        gfx_clear(COL_BLACK);
        ui_draw_header();
        draw_pixel_menu(selected);
        draw_dolphin_card(tick);
        draw_footer();
        gfx_swap_buffers();

        tick++;
    }

    return 0;
}
