#ifndef PSP_M3_APPS_H
#define PSP_M3_APPS_H

#include <stdint.h>
#include <string.h>

/* Einheitliche 2026 Material-3 Farbpalette (ABGR8888 fuer PSP VRAM) */
#define M3_BG_OBSIDIAN   0xFF140F0Cu
#define M3_CARD_SURFACE  0xFF1E1714u
#define M3_CARD_ELEVATED 0xFF281F1Bu
#define M3_BORDER_SUBTLE 0xFF42332Bu
#define M3_ACCENT_PEACH  0xFFF8B48Au
#define M3_ACCENT_CYAN   0xFF38BDF8u
#define M3_PILL_OK_BG    0xFF133829u
#define M3_PILL_OK_FG    0xFF86EFACu
#define M3_PILL_ERR_BG   0xFF3A1C24u
#define M3_PILL_ERR_FG   0xFFFCA5A5u
#define M3_TEXT_PRIMARY  0xFFF8FAFCu
#define M3_TEXT_MUTED    0xFFA89890u

static inline void m3_fill_rect(uint32_t *fb, int bw, int x0, int y0, int w, int h, uint32_t col) {
    if (!fb || bw <= 0) return;
    if (x0 < 0) { w += x0; x0 = 0; }
    if (y0 < 0) { h += y0; y0 = 0; }
    if (x0 + w > 480) w = 480 - x0;
    if (y0 + h > 272) h = 272 - y0;
    for (int y = y0; y < y0 + h; ++y) {
        uint32_t *row = fb + y * bw + x0;
        for (int x = 0; x < w; ++x) row[x] = col;
    }
}

static inline void m3_round_box(uint32_t *fb, int bw, int x, int y, int w, int h, uint32_t col) {
    if (w < 4 || h < 4) { m3_fill_rect(fb, bw, x, y, w, h, col); return; }
    m3_fill_rect(fb, bw, x + 2, y, w - 4, 1, col);
    m3_fill_rect(fb, bw, x + 1, y + 1, w - 2, 1, col);
    m3_fill_rect(fb, bw, x, y + 2, w, h - 4, col);
    m3_fill_rect(fb, bw, x + 1, y + h - 2, w - 2, 1, col);
    m3_fill_rect(fb, bw, x + 2, y + h - 1, w - 4, 1, col);
}

static inline void m3_glass_card(uint32_t *fb, int bw, int x, int y, int w, int h, uint32_t fill, uint32_t border) {
    m3_round_box(fb, bw, x + 2, y + 2, w, h, 0xFF080605u);
    m3_round_box(fb, bw, x, y, w, h, border);
    m3_round_box(fb, bw, x + 1, y + 1, w - 2, h - 2, fill);
}

static inline void m3_progress_bar(uint32_t *fb, int bw, int x, int y, int w, int h, int pct, uint32_t fg) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    m3_round_box(fb, bw, x, y, w, h, M3_BORDER_SUBTLE);
    m3_round_box(fb, bw, x + 1, y + 1, w - 2, h - 2, 0xFF0E0B09u);
    int fw = ((w - 4) * pct) / 100;
    if (fw > 3) {
        m3_round_box(fb, bw, x + 2, y + 2, fw, h - 4, fg);
        m3_fill_rect(fb, bw, x + 3, y + 3, fw - 2, 2, 0x66FFFFFFu | (fg & 0x00FFFFFFu));
    }
}

#endif
