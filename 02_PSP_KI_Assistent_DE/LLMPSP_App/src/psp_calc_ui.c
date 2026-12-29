#include "psp_calc_ui.h"
#include "psp_ge_ui.h"
#include <pspdebug.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int modal_mode = 0;
static int calc_r = 0, calc_c = 0;
static char calc_expr[32] = "";
static char calc_res[32]  = "0";

static char hist_lines[10][64];
static int hist_count = 0;
static int hist_scroll = 0;

static const char *calc_keys[4][4] = {
    { "7", "8", "9", "/" },
    { "4", "5", "6", "*" },
    { "1", "2", "3", "-" },
    { "C", "0", "=", "+" }
};

static void m_str(int x, int y, const char *s, u32 fg, u32 bg) {
    pspDebugScreenSetBackColor(bg);
    for (int i = 0; s[i]; ++i) pspDebugScreenPutChar(x + i * 7, y, fg, (unsigned char)s[i]);
}

void psp_calc_open(void) {
    modal_mode = 1;
    calc_r = 0; calc_c = 0;
    calc_expr[0] = '\0';
    snprintf(calc_res, sizeof(calc_res), "0");
}

void psp_history_viewer_open(void) {
    modal_mode = 2;
    hist_count = 0;
    hist_scroll = 0;
    FILE *f = fopen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/chat_history.txt", "rb");
    if (!f) f = fopen("chat_history.txt", "rb");
    if (!f) {
        snprintf(hist_lines[0], 64, "Noch kein gespeicherter Chat-Verlauf vorhanden.");
        hist_count = 1;
        return;
    }
    char line[128];
    while (fgets(line, sizeof(line), f) && hist_count < 10) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = '\0';
        snprintf(hist_lines[hist_count++], 64, "%.60s", line);
    }
    fclose(f);
    if (hist_count == 0) {
        snprintf(hist_lines[0], 64, "chat_history.txt ist aktuell leer.");
        hist_count = 1;
    }
}

int psp_tool_modal_is_open(void) { return modal_mode != 0; }
void psp_tool_modal_close(void) { modal_mode = 0; }

void psp_tool_modal_move(int dx, int dy) {
    if (modal_mode == 1) {
        if (dx != 0) calc_c = (calc_c + dx + 4) % 4;
        if (dy != 0) calc_r = (calc_r + dy + 4) % 4;
    } else if (modal_mode == 2 && dy != 0) {
        hist_scroll += dy;
        if (hist_scroll < 0) hist_scroll = 0;
        if (hist_scroll >= hist_count) hist_scroll = hist_count - 1;
    }
}

static void eval_simple_expr(void) {
    double a = 0.0, b = 0.0;
    char op = 0;
    if (sscanf(calc_expr, "%lf%c%lf", &a, &op, &b) == 3) {
        double r = 0.0;
        if (op == '+') r = a + b;
        else if (op == '-') r = a - b;
        else if (op == '*') r = a * b;
        else if (op == '/') r = (b != 0.0) ? (a / b) : 0.0;
        snprintf(calc_res, sizeof(calc_res), "%.4g", r);
    } else {
        snprintf(calc_res, sizeof(calc_res), "%s", calc_expr[0] ? calc_expr : "0");
    }
}

int psp_tool_modal_press_x(char *speak_out, int max_len) {
    if (modal_mode == 2) { modal_mode = 0; return 0; }
    if (modal_mode != 1) return 0;

    const char *k = calc_keys[calc_r][calc_c];
    if (k[0] == 'C') {
        calc_expr[0] = '\0';
        snprintf(calc_res, sizeof(calc_res), "0");
    } else if (k[0] == '=') {
        eval_simple_expr();
        if (speak_out && max_len > 0) {
            snprintf(speak_out, max_len, "Das Ergebnis ist %s", calc_res);
            return 1;
        }
    } else {
        size_t l = strlen(calc_expr);
        if (l + 2 < sizeof(calc_expr)) {
            calc_expr[l] = k[0];
            calc_expr[l + 1] = '\0';
        }
    }
    return 0;
}

void psp_tool_modal_render(void) {
    if (modal_mode == 0) return;

    psp_ge_fill_rect(78, 26, 324, 216, 0xFFF48542u);
    psp_ge_fill_rect(80, 28, 320, 212, 0xFF1C1A18u);
    psp_ge_fill_rect(80, 28, 320, 18,  0xFFF48542u);

    if (modal_mode == 1) {
        m_str(90, 33, "PSP-KI TASCHENRECHNER   [O] Schliessen", 0xFFFFFFFFu, 0xFFF48542u);
        psp_ge_fill_rect(92, 52, 296, 34, 0xFF121418u);
        m_str(100, 56, calc_expr[0] ? calc_expr : "Eingabe...", 0xFF9AA0A6u, 0xFF121418u);
        m_str(100, 71, calc_res, 0xFF88FFAAu, 0xFF121418u);

        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                int bx = 92 + c * 75;
                int by = 94 + r * 34;
                int sel = (r == calc_r && c == calc_c);
                u32 bg = sel ? 0xFFF48542u : (c == 3 ? 0xFF2C3440u : 0xFF2A2724u);
                psp_ge_fill_rect(bx, by, 70, 29, bg);
                m_str(bx + 31, by + 11, calc_keys[r][c], sel ? 0xFF101010u : 0xFFFFFFFFu, bg);
            }
        }
    } else if (modal_mode == 2) {
        m_str(90, 33, "GESPEICHERTER CHAT-VERLAUF  [O] Zurueck", 0xFFFFFFFFu, 0xFFF48542u);
        for (int i = 0; i < 8; ++i) {
            int idx = hist_scroll + i;
            if (idx >= hist_count) break;
            psp_ge_fill_rect(90, 52 + i * 22, 300, 19, 0xFF25221Fu);
            m_str(96, 57 + i * 22, hist_lines[idx], 0xFFEAECEFu, 0xFF25221Fu);
        }
    }
}
