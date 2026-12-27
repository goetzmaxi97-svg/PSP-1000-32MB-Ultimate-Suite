#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "ui.h"
#include "sound.h"
#include "audio_module.h"

typedef struct {
    char key;
    int low_freq;
    int high_freq;
} DtmfKey;

static const DtmfKey dtmf_pad[12] = {
    {'1', 697, 1209}, {'2', 697, 1336}, {'3', 697, 1477},
    {'4', 770, 1209}, {'5', 770, 1336}, {'6', 770, 1477},
    {'7', 852, 1209}, {'8', 852, 1336}, {'9', 852, 1477},
    {'*', 941, 1209}, {'0', 941, 1336}, {'#', 941, 1477}
};

static const char* morse_table[36] = {
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..",      // A-I
    ".---", "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.",    // J-R
    "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--..",           // S-Z
    "-----", ".----", "..---", "...--", "....-",                        // 0-4
    ".....", "-....", "--...", "---..", "----."                         // 5-9
};

static const char* get_morse_code(char c) {
    if (c >= 'A' && c <= 'Z') return morse_table[c - 'A'];
    if (c >= 'a' && c <= 'z') return morse_table[c - 'a'];
    if (c >= '0' && c <= '9') return morse_table[26 + (c - '0')];
    return NULL;
}

static void transmit_morse_message(const char* msg) {
    SceCtrlData pad;
    int len = strlen(msg);

    for (int i = 0; i < len; i++) {
        sceCtrlReadBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_CIRCLE) break;

        char ch = msg[i];
        if (ch == ' ') {
            sceKernelDelayThread(240000);
            continue;
        }

        const char* code = get_morse_code(ch);
        if (!code) continue;

        for (int j = 0; code[j] != '\0'; j++) {
            int is_dash = (code[j] == '-');
            int tone_ms = is_dash ? 210 : 75;

            gfx_clear(COL_BLACK);
            ui_draw_header();
            gfx_rect_outline(60, 68, 360, 136, COL_ORANGE);
            gfx_rect(64, 72, 352, 86, COL_ORANGE);
            gfx_text(165, 108, is_dash ? "[ DAH (-) ]" : "[ DIT (.) ]", COL_BLACK, 0, 2);

            char info[64];
            snprintf(info, sizeof(info), "Sende '%c' (%s)  |  [O] Stopp", ch, code);
            gfx_text(105, 176, info, COL_ORANGE, 0, 1);
            gfx_swap_buffers();

            sound_play_tone(800, tone_ms);

            gfx_clear(COL_BLACK);
            ui_draw_header();
            gfx_rect_outline(60, 68, 360, 136, COL_ORANGE);
            gfx_text(105, 176, info, COL_ORANGE, 0, 1);
            gfx_swap_buffers();

            sceKernelDelayThread(75000);
        }
        sceKernelDelayThread(150000);
    }
    ui_add_xp(10);
}
void audio_module_run(void) {
    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    int tab = 0;
    int dtmf_sel = 0;
    int morse_sel = 0;
    char dialed_history[25] = "";
    char status_msg[64] = "Tastenfeld waehlen & [X] fuer DTMF-Ton.";

    const char* morse_presets[6] = {
        "MORSE: SOS",
        "MORSE: HACK THE PLANET",
        "MORSE: PSP 1001",
        "MORSE: FLIPPER ZERO",
        "TESTTON: 440 HZ (KAMMERTON)",
        "TESTTON: 1000 HZ (1 KHZ)"
    };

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
            strcpy(status_msg, "Morse-Signal oder Testton mit [X] starten.");
        }
        if (pressed & PSP_CTRL_LTRIGGER && tab != 0) {
            tab = 0;
            sound_play(SFX_CLICK);
            strcpy(status_msg, "Tastenfeld waehlen & [X] fuer DTMF-Ton.");
        }

        if (tab == 0) {
            if (pressed & PSP_CTRL_RIGHT) {
                dtmf_sel = (dtmf_sel + 1) % 12;
                sound_play(SFX_CLICK);
            }
            if (pressed & PSP_CTRL_LEFT) {
                dtmf_sel = (dtmf_sel + 11) % 12;
                sound_play(SFX_CLICK);
            }
            if (pressed & PSP_CTRL_DOWN) {
                dtmf_sel = (dtmf_sel + 3) % 12;
                sound_play(SFX_CLICK);
            }
            if (pressed & PSP_CTRL_UP) {
                dtmf_sel = (dtmf_sel + 9) % 12;
                sound_play(SFX_CLICK);
            }

            if (pressed & PSP_CTRL_CROSS) {
                const DtmfKey* k = &dtmf_pad[dtmf_sel];
                int hlen = strlen(dialed_history);
                if (hlen >= 20) {
                    memmove(dialed_history, dialed_history + 1, 20);
                    hlen = 19;
                }
                dialed_history[hlen] = k->key;
                dialed_history[hlen + 1] = '\0';

                snprintf(status_msg, 64, "DTMF '%c': %d Hz + %d Hz", k->key, k->low_freq, k->high_freq);
                sound_play_dtmf(k->low_freq, k->high_freq, 180);
                ui_add_xp(2);
            }

            if (pressed & PSP_CTRL_TRIANGLE) {
                dialed_history[0] = '\0';
                sound_play(SFX_CLICK);
            }
        } else {
            if (pressed & PSP_CTRL_DOWN) {
                morse_sel = (morse_sel + 1) % 6;
                sound_play(SFX_CLICK);
            }
            if (pressed & PSP_CTRL_UP) {
                morse_sel = (morse_sel + 5) % 6;
                sound_play(SFX_CLICK);
            }

            if (pressed & PSP_CTRL_CROSS) {
                if (morse_sel == 0) transmit_morse_message("SOS");
                else if (morse_sel == 1) transmit_morse_message("HACK THE PLANET");
                else if (morse_sel == 2) transmit_morse_message("PSP 1001");
                else if (morse_sel == 3) transmit_morse_message("FLIPPER ZERO");
                else if (morse_sel == 4) {
                    strcpy(status_msg, "Spiele 440 Hz Referenzton...");
                    sound_play_tone(440, 600);
                } else if (morse_sel == 5) {
                    strcpy(status_msg, "Spiele 1000 Hz Referenzton...");
                    sound_play_tone(1000, 600);
                }
            }
        }

        old_pad = pad;

        gfx_clear(COL_BLACK);
        ui_draw_header();

        if (tab == 0) {
            gfx_rect(12, 30, 224, 24, COL_ORANGE);
            gfx_text(52, 38, "[L] DTMF-GENERATOR", COL_BLACK, 0, 1);
            gfx_rect_outline(244, 30, 224, 24, COL_ORANGE);
            gfx_text(276, 38, "[R] MORSE & TESTTON", COL_ORANGE, 0, 1);

            for (int i = 0; i < 12; i++) {
                int col = i % 3;
                int row = i / 3;
                int bx = 24 + col * 68;
                int by = 64 + row * 38;
                char kstr[2] = { dtmf_pad[i].key, '\0' };

                if (i == dtmf_sel) {
                    gfx_rect(bx, by, 60, 32, COL_ORANGE);
                    gfx_text(bx + 22, by + 8, kstr, COL_BLACK, 0, 2);
                } else {
                    gfx_rect_outline(bx, by, 60, 32, COL_ORANGE);
                    gfx_text(bx + 22, by + 8, kstr, COL_ORANGE, 0, 2);
                }
            }

            gfx_rect_outline(240, 64, 228, 146, COL_ORANGE);
            gfx_text(254, 76, "GEWAEHLTE FOLGE:", COL_ORANGE, 0, 1);
            gfx_rect_outline(252, 92, 204, 28, COL_ORANGE);
            gfx_text(260, 102, dialed_history, COL_ORANGE, 0, 1);

            char f_low[32], f_high[32];
            snprintf(f_low, sizeof(f_low), "Low-Freq : %d Hz", dtmf_pad[dtmf_sel].low_freq);
            snprintf(f_high, sizeof(f_high), "High-Freq: %d Hz", dtmf_pad[dtmf_sel].high_freq);
            gfx_text(254, 138, f_low, COL_ORANGE, 0, 1);
            gfx_text(254, 156, f_high, COL_ORANGE, 0, 1);
            gfx_text(254, 184, "[Dreieck] Folge loeschen", COL_ORANGE, 0, 1);
        } else {
            gfx_rect_outline(12, 30, 224, 24, COL_ORANGE);
            gfx_text(52, 38, "[L] DTMF-GENERATOR", COL_ORANGE, 0, 1);
            gfx_rect(244, 30, 224, 24, COL_ORANGE);
            gfx_text(276, 38, "[R] MORSE & TESTTON", COL_BLACK, 0, 1);

            gfx_rect_outline(12, 62, 456, 154, COL_ORANGE);
            for (int i = 0; i < 6; i++) {
                int ry = 70 + i * 23;
                if (i == morse_sel) {
                    gfx_rect(18, ry - 2, 444, 19, COL_ORANGE);
                    gfx_text(26, ry + 3, morse_presets[i], COL_BLACK, 0, 1);
                } else {
                    gfx_text(26, ry + 3, morse_presets[i], COL_ORANGE, 0, 1);
                }
            }
        }

        gfx_rect_outline(12, 224, 456, 20, COL_DARK_ORG);
        gfx_text(18, 230, status_msg, COL_ORANGE, 0, 1);

        gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
        gfx_text(12, 257, "[L/R] Modus   [X] Ton senden   [O] Zurueck", COL_ORANGE, 0, 1);

        gfx_swap_buffers();
    }
}
