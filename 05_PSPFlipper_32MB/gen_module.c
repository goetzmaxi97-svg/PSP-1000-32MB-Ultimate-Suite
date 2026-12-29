#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psputils.h>
#include <pspiofilemgr.h>
#include <psprtc.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "ui.h"
#include "sound.h"
#include "gen_module.h"

#define GEN_SAVE_FILE "ms0:/PSP/GAME/05_PSPFlipper_32MB/generated_keys.txt"

static SceKernelUtilsMt19937Context rng_ctx;
static int rng_seeded = 0;

static void ensure_rng_seeded(void) {
    if (rng_seeded) return;
    rng_seeded = 1;

    u64 tick = 0;
    sceRtcGetCurrentTick(&tick);
    sceKernelUtilsMt19937Init(&rng_ctx, (u32)(tick ^ sceKernelGetSystemTimeLow()));
}

static unsigned int next_rand(unsigned int max) {
    ensure_rng_seeded();
    if (max == 0) return 0;
    return sceKernelUtilsMt19937UInt(&rng_ctx) % max;
}

static void generate_value(int mode, char* out_buf, int buf_size) {
    if (mode == 0) {
        // 16-stelliges starkes Passwort
        const char* charset = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%&*?";
        int clen = strlen(charset);
        for (int i = 0; i < 16 && i < buf_size - 1; i++) {
            out_buf[i] = charset[next_rand(clen)];
        }
        out_buf[16] = '\0';
    } else if (mode == 1) {
        // 6-stellige numerische PIN
        for (int i = 0; i < 6 && i < buf_size - 1; i++) {
            out_buf[i] = '0' + next_rand(10);
        }
        out_buf[6] = '\0';
    } else if (mode == 2) {
        // Zufällige LAA-MAC-Adresse (Locally Administered Address)
        unsigned char b[6];
        for (int i = 0; i < 6; i++) b[i] = (unsigned char)next_rand(256);
        b[0] = (b[0] & 0xFE) | 0x02; // Unicast + Lokal administriert setzen
        snprintf(out_buf, buf_size, "%02X:%02X:%02X:%02X:%02X:%02X",
                 b[0], b[1], b[2], b[3], b[4], b[5]);
    } else {
        // Zufällige UUID v4
        unsigned char u[16];
        for (int i = 0; i < 16; i++) u[i] = (unsigned char)next_rand(256);
        u[6] = (u[6] & 0x0F) | 0x40; // Version 4
        u[8] = (u[8] & 0x3F) | 0x80; // Variant 1
        snprintf(out_buf, buf_size,
                 "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                 u[0], u[1], u[2], u[3], u[4], u[5], u[6], u[7],
                 u[8], u[9], u[10], u[11], u[12], u[13], u[14], u[15]);
    }
}

static int save_generated_to_sd(const char* type_label, const char* value) {
    sceIoMkdir("ms0:/PSP/GAME/05_PSPFlipper_32MB", 0777);
    SceUID fd = sceIoOpen(GEN_SAVE_FILE, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd < 0) return -1;

    char line[128];
    int len = snprintf(line, sizeof(line), "[%s] %s\r\n", type_label, value);
    int written = sceIoWrite(fd, line, len);
    sceIoClose(fd);
    return (written == len) ? 0 : -1;
}
void gen_module_run(void) {
    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    const char* modes[4] = {
        "PASSWORT (16 ZEICHEN)",
        "SICHERHEITS-PIN (6-STELLIG)",
        "ZUFALLS MAC-ADRESSE (LAA)",
        "UUID VERSION 4"
    };
    const char* short_tags[4] = { "PASS", "PIN", "MAC", "UUID" };

    int mode = 0;
    char current_val[64] = "";
    char status_msg[64] = "[X] Neu generieren   [Dreieck] Auf SD speichern";

    generate_value(mode, current_val, sizeof(current_val));

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~old_pad.Buttons;

        if (pressed & PSP_CTRL_CIRCLE) {
            sound_play(SFX_CLICK);
            sceKernelDelayThread(120000);
            break;
        }

        if (pressed & PSP_CTRL_DOWN || pressed & PSP_CTRL_RTRIGGER) {
            mode = (mode + 1) % 4;
            generate_value(mode, current_val, sizeof(current_val));
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_UP || pressed & PSP_CTRL_LTRIGGER) {
            mode = (mode + 3) % 4;
            generate_value(mode, current_val, sizeof(current_val));
            sound_play(SFX_CLICK);
        }

        if (pressed & PSP_CTRL_CROSS) {
            generate_value(mode, current_val, sizeof(current_val));
            sound_play(SFX_SELECT);
            ui_add_xp(2);
            strcpy(status_msg, "Neuer Zufallswert per Hardware-RNG erzeugt!");
        }

        if (pressed & PSP_CTRL_TRIANGLE) {
            if (save_generated_to_sd(short_tags[mode], current_val) == 0) {
                sound_play(SFX_SELECT);
                ui_add_xp(5);
                strcpy(status_msg, "Gespeichert in generated_keys.txt!");
            } else {
                sound_play(SFX_ERROR);
                strcpy(status_msg, "FEHLER: Konnte nicht auf MS schreiben.");
            }
        }

        old_pad = pad;

        gfx_clear(COL_BLACK);
        ui_draw_header();

        // Modus-Auswahl oben
        gfx_rect_outline(12, 30, 456, 98, COL_ORANGE);
        for (int i = 0; i < 4; i++) {
            int ry = 36 + i * 22;
            if (i == mode) {
                gfx_rect(18, ry - 2, 444, 18, COL_ORANGE);
                gfx_text(26, ry + 3, modes[i], COL_BLACK, 0, 1);
            } else {
                gfx_text(26, ry + 3, modes[i], COL_ORANGE, 0, 1);
            }
        }

        // Ergebnis-Box in der Mitte
        gfx_rect_outline(12, 136, 456, 80, COL_ORANGE);
        gfx_rect(14, 138, 452, 20, COL_DARK_ORG);
        gfx_text(22, 144, "GENERIERTER WERT:", COL_ORANGE, 0, 1);

        // UUID ist 36 Zeichen lang -> Scale 1, alles andere passt in großem Scale 2!
        int text_scale = (strlen(current_val) > 22) ? 1 : 2;
        int text_y = (text_scale == 2) ? 174 : 180;
        gfx_text(26, text_y, current_val, COL_ORANGE, 0, text_scale);

        // Statusleiste & Footer
        gfx_rect_outline(12, 224, 456, 20, COL_DARK_ORG);
        gfx_text(18, 230, status_msg, COL_ORANGE, 0, 1);

        gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
        gfx_text(10, 257, "[X] Neu   [Dreieck] Speichern   [Hoch/Runter] Typ   [O] Back", COL_ORANGE, 0, 1);

        gfx_swap_buffers();
    }
}
