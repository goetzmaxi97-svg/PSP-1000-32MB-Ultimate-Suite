#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "ui.h"
#include "sound.h"
#include "ir_parser.h"
#include "ir_module.h"

static void draw_ir_arc(int cx, int cy, int radius, unsigned int color) {
    for (int y = 0; y <= radius; y++) {
        for (int x = 0; x <= radius; x++) {
            int d2 = x * x + y * y;
            if (d2 >= (radius - 2) * (radius - 2) && d2 <= radius * radius) {
                gfx_pixel(cx + x, cy + y, color);
            }
        }
    }
}

static void animate_ir_blast(const char* label) {
    sound_play(SFX_IR_CHIRP);
    for (int frame = 0; frame < 14; frame++) {
        gfx_clear(COL_BLACK);
        ui_draw_header();

        gfx_rect(10, 26, 10, 10, COL_ORANGE);
        draw_ir_arc(12, 28, 16 + ((frame * 6) % 48), COL_ORANGE);
        draw_ir_arc(12, 28, 16 + (((frame + 5) * 6) % 48), COL_ORANGE);
        draw_ir_arc(12, 28, 16 + (((frame + 10) * 6) % 48), COL_ORANGE);

        gfx_rect_outline(90, 95, 300, 74, COL_ORANGE);
        gfx_rect(92, 97, 296, 22, COL_ORANGE);
        gfx_text(135, 104, ">>> SENDE IR-SIGNAL >>>", COL_BLACK, 0, 1);
        gfx_text(110, 136, label, COL_ORANGE, 0, 1);

        gfx_swap_buffers();
    }
}

static int send_ir_signal(const IRProfile* profile) {
    animate_ir_blast(profile->name);

    SceUID fd = sceIoOpen("irda0:", PSP_O_WRONLY, 0);
    if (fd < 0) {
        sound_play(SFX_ERROR);
        return -1;
    }

    for (int i = 0; i < 3; i++) {
        sceIoWrite(fd, profile->payload, profile->length);
        sceKernelDelayThread(35000);
    }
    sceIoClose(fd);
    ui_add_xp(5);
    return 0;
}

static int learn_ir_signal(char* out_status) {
    if (ir_profile_count >= MAX_PROFILES) {
        sound_play(SFX_ERROR);
        strcpy(out_status, "Speicher voll (max. 32 Profile)!");
        return -1;
    }

    SceUID fd = sceIoOpen("irda0:", PSP_O_RDONLY | PSP_O_NBLOCK, 0);
    if (fd < 0) {
        sound_play(SFX_ERROR);
        strcpy(out_status, "FEHLER: irda0: fehlt (Emulator?)");
        return -1;
    }

    unsigned char rx_buf[64];
    int total_bytes = 0;
    int timeout_ticks = 250;
    SceCtrlData pad;

    for (int t = 0; t < timeout_ticks; t++) {
        sceCtrlReadBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_CIRCLE) {
            sceIoClose(fd);
            strcpy(out_status, "Lernmodus abgebrochen.");
            return -1;
        }

        int bytes = sceIoRead(fd, rx_buf + total_bytes, sizeof(rx_buf) - total_bytes);
        if (bytes > 0) {
            total_bytes += bytes;
            sceKernelDelayThread(50000);
            int more = sceIoRead(fd, rx_buf + total_bytes, sizeof(rx_buf) - total_bytes);
            if (more > 0) total_bytes += more;
            break;
        }

        if (t % 5 == 0) {
            gfx_clear(COL_BLACK);
            ui_draw_header();
            gfx_rect_outline(70, 85, 340, 95, COL_ORANGE);
            gfx_rect(72, 87, 336, 22, COL_ORANGE);
            gfx_text(135, 94, "[IR-EMPFANGSMODUS AKTIV]", COL_BLACK, 0, 1);
            gfx_text(88, 122, "Fernbedienung vor PSP-Port halten...", COL_ORANGE, 0, 1);

            char timer_txt[64];
            snprintf(timer_txt, sizeof(timer_txt), "Zeit: %d Sek. ([O] Abbruch)", (timeout_ticks - t) / 50 + 1);
            gfx_text(88, 146, timer_txt, COL_ORANGE, 0, 1);
            gfx_swap_buffers();
        }
        sceKernelDelayThread(20000);
    }

    sceIoClose(fd);

    if (total_bytes <= 0) {
        sound_play(SFX_ERROR);
        strcpy(out_status, "Timeout: Kein IR-Signal empfangen.");
        return -1;
    }

    IRProfile new_prof;
    memset(&new_prof, 0, sizeof(IRProfile));
    snprintf(new_prof.name, sizeof(new_prof.name), "Gelernt #%d (%dB)", ir_profile_count - 4, total_bytes);
    strcpy(new_prof.protocol, "RAW-IrDA");
    memcpy(new_prof.payload, rx_buf, total_bytes);
    new_prof.length = total_bytes;

    ir_profiles[ir_profile_count++] = new_prof;
    sound_play(SFX_SELECT);
    ui_add_xp(20);

    if (ir_storage_save_learned(&new_prof) == 0) {
        snprintf(out_status, 64, "Gespeichert! (%d Bytes empfangen)", total_bytes);
    } else {
        snprintf(out_status, 64, "Empfangen (%dB), SD-Fehler.", total_bytes);
    }
    return 0;
}

void ir_module_run(void) {
    ir_storage_load_all(0);

    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    int ir_selected = 0;
    int scroll_offset = 0;
    const int visible_rows = 8;
    char status_msg[64] = "Bereit. IR-Port oben links ausrichten.";

    while (1) {
        int total_items = ir_profile_count + 3;

        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~old_pad.Buttons;

        if (pressed & PSP_CTRL_DOWN) {
            ir_selected = (ir_selected + 1) % total_items;
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_UP) {
            ir_selected = (ir_selected - 1 + total_items) % total_items;
            sound_play(SFX_CLICK);
        }
        if (pressed & PSP_CTRL_CIRCLE) {
            sound_play(SFX_CLICK);
            sceKernelDelayThread(120000);
            break;
        }

        if ((pressed & PSP_CTRL_CROSS) || ((pad.Buttons & PSP_CTRL_RTRIGGER) && ir_selected >= 3)) {
            if (ir_selected == 0) {
                int ok = 1, sent_cnt = 0;
                for (int i = 0; i < ir_profile_count; i++) {
                    SceCtrlData cp; sceCtrlPeekBufferPositive(&cp, 1);
                    if (cp.Buttons & PSP_CTRL_CIRCLE) break;
                    gfx_rect_outline(12, 224, 456, 20, COL_DARK_ORG);
                    gfx_rect(14, 226, 452, 16, COL_BLACK);
                    char prog[64];
                    snprintf(prog, sizeof(prog), "TV-B-Gone [%d/%d]: %s", i + 1, ir_profile_count, ir_profiles[i].name);
                    gfx_text(18, 230, prog, COL_ORANGE, 0, 1);
                    gfx_swap_buffers();
                    if (send_ir_signal(&ir_profiles[i]) < 0) { ok = 0; break; }
                    sent_cnt++;
                    sceKernelDelayThread(120000);
                }
                if (ok) snprintf(status_msg, 64, "TV-B-Gone fertig: %d Signale gesendet!", sent_cnt);
                else    strcpy(status_msg, "FEHLER: irda0: nicht gefunden (IR-Treiber?)");
            } else if (ir_selected == 1) {
                learn_ir_signal(status_msg);
            } else if (ir_selected == 2) {
                sound_play(SFX_SELECT);
                ir_storage_load_all(1);
                snprintf(status_msg, 64, "Ordner gescannt: %d Profile aktiv.", ir_profile_count);
            } else {
                const IRProfile* p = &ir_profiles[ir_selected - 3];
                if (send_ir_signal(p) == 0) {
                    strcpy(status_msg, "Signal erfolgreich gesendet!");
                } else {
                    strcpy(status_msg, "FEHLER: irda0: nicht gefunden (Emulator?)");
                }
            }
        }

        old_pad = pad;

        if (ir_selected >= 3) {
            int prof_idx = ir_selected - 3;
            if (prof_idx < scroll_offset) scroll_offset = prof_idx;
            if (prof_idx >= scroll_offset + visible_rows) scroll_offset = prof_idx - visible_rows + 1;
        } else {
            scroll_offset = 0;
        }

        gfx_clear(COL_BLACK);
        ui_draw_header();

        const char* top_btns[3] = { "TV-B-GONE", "IR-LERNEN", "RELOAD .IR" };
        for (int a = 0; a < 3; a++) {
            int bx = 12 + a * 154;
            if (ir_selected == a) {
                gfx_rect(bx, 30, 148, 24, COL_ORANGE);
                gfx_text(bx + 18, 38, top_btns[a], COL_BLACK, 0, 1);
            } else {
                gfx_rect_outline(bx, 30, 148, 24, COL_ORANGE);
                gfx_text(bx + 18, 38, top_btns[a], COL_ORANGE, 0, 1);
            }
        }

        gfx_rect_outline(12, 60, 456, 158, COL_ORANGE);

        for (int r = 0; r < visible_rows; r++) {
            int idx = scroll_offset + r;
            if (idx >= ir_profile_count) break;

            int ry = 65 + r * 19;
            char line_txt[64];
            snprintf(line_txt, sizeof(line_txt), "%-30.30s [%s]", ir_profiles[idx].name, ir_profiles[idx].protocol);

            if (ir_selected == idx + 3) {
                gfx_rect(16, ry - 2, 448, 17, COL_ORANGE);
                gfx_text(22, ry + 2, line_txt, COL_BLACK, 0, 1);
            } else {
                gfx_text(22, ry + 2, line_txt, COL_ORANGE, 0, 1);
            }
        }

        gfx_rect_outline(12, 224, 456, 20, COL_DARK_ORG);
        gfx_text(18, 230, status_msg, COL_ORANGE, 0, 1);

        gfx_rect(0, 250, SCREEN_WIDTH, 22, COL_DARK_ORG);
        gfx_text(12, 257, "[Hoch/Runter] Waehlen   [X] Senden  [R] Dauerfeuer  [O] Zurueck", COL_ORANGE, 0, 1);

        gfx_swap_buffers();
    }
}
