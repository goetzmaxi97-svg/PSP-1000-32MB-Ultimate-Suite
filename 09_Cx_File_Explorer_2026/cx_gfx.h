#ifndef CX_GFX_H
#define CX_GFX_H
static int g_buf_idx = 1;
static u32 *g_draw_buf = (u32 *)0x44088000;
static inline void cx_flip(void) {
    sceKernelDcacheWritebackInvalidateAll();
    sceDisplayWaitVblankStart();
    sceDisplaySetFrameBuf((void *)g_draw_buf, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    g_buf_idx ^= 1;
    g_draw_buf = (u32 *)(g_buf_idx ? 0x44088000 : 0x44000000);
}


#include <pspkernel.h>
#include <pspdisplay.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#define VRAM_BASE ((u32 *)g_draw_buf)
#define CX_TEAL   0xFFF8BD38u /* 2026 PlayStation-Cyan */  /* ABGR: #1EB8E8 Cx File Explorer Tuerkis */
#define CX_TEAL_D 0xFFC78402u
#define CX_WHITE  0xFFFFFFFF
static int g_cx_dark = 1;
#define CX_BG     (g_cx_dark ? 0xFF140F0Cu : 0xFFF5F5F5u)
#define CX_CARD   (g_cx_dark ? 0xFF1E1714u : 0xFFFFFFFFu)
#define CX_LINE   (g_cx_dark ? 0xFF42332Bu : 0xFFE0E0E0u)
#define CX_TEXT   (g_cx_dark ? 0xFFF2F2F2 : 0xFF282828)
#define CX_MUTED  (g_cx_dark ? 0xFFA8A09A : 0xFF787878)
#define CX_BLUE   0xFFE5881E
#define CX_ORANGE 0xFF0098FF
#define CX_GREEN  0xFF4CAF50
#define CX_PURPLE 0xFFB0279C
#define CX_RED    0xFF3643F4

static const u8 FONT8[96][8] = {
    {0,0,0,0,0,0,0,0},{0x18,0x18,0x18,0x18,0x18,0,0x18,0},{0x36,0x36,0,0,0,0,0,0},{0x36,0x7F,0x36,0x36,0x7F,0x36,0,0},
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0},{0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0},{0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0},{0x06,0x06,0x03,0,0,0,0,0},
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0},{0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0},{0x00,0x66,0x3C,0xFF,0x3C,0x66,0,0},{0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0,0},
    {0,0,0,0,0,0x0C,0x0C,0x06},{0,0,0,0x3F,0,0,0,0},{0,0,0,0,0,0x0C,0x0C,0},{0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0},
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0},{0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0},{0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0},{0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0},
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0},{0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0},{0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0},{0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0},
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0},{0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0x06},
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0},{0,0,0x3F,0,0,0x3F,0,0},{0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0},{0x1E,0x33,0x30,0x18,0x0C,0,0x0C,0},
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0},{0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0},{0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0},{0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0},
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0},{0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0},{0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0},{0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0},
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0},{0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0},{0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0},
    {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0},{0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0},{0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0},{0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0},
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0},{0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0},{0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0},{0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0},
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0},{0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0},{0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0},
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0},{0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0},{0x7F,0x61,0x31,0x18,0x0C,0x46,0x7F,0},{0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0},
    {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0},{0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0},{0x08,0x1C,0x36,0x63,0,0,0,0},{0,0,0,0,0,0,0,0xFF},
    {0x0C,0x0C,0x18,0,0,0,0,0},{0,0,0x1E,0x30,0x3E,0x33,0x6E,0},{0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0},{0,0,0x1E,0x33,0x03,0x33,0x1E,0},
    {0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0},{0,0,0x1E,0x33,0x3F,0x03,0x1E,0},{0x1C,0x36,0x06,0x0F,0x06,0x06,0x0F,0},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x1F},
    {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0},{0x0C,0,0x0E,0x0C,0x0C,0x0C,0x1E,0},{0x30,0,0x30,0x30,0x30,0x33,0x33,0x1E},{0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0},
    {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0,0,0x33,0x7F,0x7F,0x6B,0x63,0},{0,0,0x1F,0x33,0x33,0x33,0x33,0},{0,0,0x1E,0x33,0x33,0x33,0x1E,0},
    {0,0,0x3B,0x66,0x66,0x3E,0x06,0x0F},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x78},{0,0,0x3B,0x6E,0x66,0x06,0x0F,0},{0,0,0x3E,0x03,0x1E,0x30,0x1F,0},
    {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0},{0,0,0x33,0x33,0x33,0x33,0x6E,0},{0,0,0,0x33,0x33,0x1E,0x0C,0},{0,0,0x63,0x6B,0x7F,0x7F,0x36,0},
    {0,0,0x63,0x36,0x1C,0x36,0x63,0},{0,0,0x33,0x33,0x33,0x3E,0x30,0x1F},{0,0,0x3F,0x19,0x0C,0x26,0x3F,0},{0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0},
    {0x18,0x18,0x18,0,0x18,0x18,0x18,0},{0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0},{0x6E,0x3B,0,0,0,0,0,0},{0,0,0,0,0,0,0,0}
};

static void gfx_rect(int x, int y, int w, int h, u32 col) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x;
    if (y + h > 272) h = 272 - y;
    for (int py = y; py < y + h; ++py) {
        u32 *row = VRAM_BASE + py * 512 + x;
        for (int px = 0; px < w; ++px) row[px] = col;
    }
}

static void gfx_circle(int cx, int cy, int r, u32 col) {
    int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
        int py = cy + dy;
        if (py < 0 || py >= 272) continue;
        for (int dx = -r; dx <= r; ++dx) {
            int px = cx + dx;
            if (px >= 0 && px < 480 && dx * dx + dy * dy <= r2)
                VRAM_BASE[py * 512 + px] = col;
        }
    }
}

static void gfx_ring(int cx, int cy, int r_out, int r_in, int pct, u32 fg, u32 bg) {
    int ro2 = r_out * r_out, ri2 = r_in * r_in;
    for (int dy = -r_out; dy <= r_out; ++dy) {
        int py = cy + dy;
        if (py < 0 || py >= 272) continue;
        for (int dx = -r_out; dx <= r_out; ++dx) {
            int px = cx + dx;
            int d2 = dx * dx + dy * dy;
            if (px >= 0 && px < 480 && d2 <= ro2 && d2 >= ri2) {
                double ang = atan2((double)dx, (double)(-dy));
                if (ang < 0) ang += 6.2831853;
                int p = (int)((ang / 6.2831853) * 100.0);
                VRAM_BASE[py * 512 + px] = (p <= pct) ? fg : bg;
            }
        }
    }
}

static void gfx_text(int x, int y, const char *s, u32 col) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const u8 *g = FONT8[c - 32];
        for (int r = 0; r < 8; ++r) {
            int py = y + r;
            if (py < 0 || py >= 272) continue;
            u8 bits = g[r];
            for (int col_i = 0; col_i < 8; ++col_i) {
                if ((bits >> col_i) & 1) {
                    int px = x + col_i;
                    if (px >= 0 && px < 480) VRAM_BASE[py * 512 + px] = col;
                }
            }
        }
        x += 7;
    }
}

static void format_size(u64 bytes, char *out, int out_sz) {
    if (bytes >= 1024ULL * 1024ULL * 1024ULL)
        snprintf(out, out_sz, "%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    else if (bytes >= 1024ULL * 1024ULL)
        snprintf(out, out_sz, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    else if (bytes >= 1024ULL)
        snprintf(out, out_sz, "%llu KB", (unsigned long long)(bytes / 1024ULL));
    else
        snprintf(out, out_sz, "%llu B", (unsigned long long)bytes);
}


static inline u32 cx_blend(u32 bg, u32 fg, int alpha) {
    if (alpha <= 0) return bg;
    if (alpha >= 255) return fg;
    int inv = 255 - alpha;
    u32 r = (((fg & 0xFF) * alpha) + ((bg & 0xFF) * inv)) >> 8;
    u32 g = ((((fg >> 8) & 0xFF) * alpha) + (((bg >> 8) & 0xFF) * inv)) >> 8;
    u32 b = ((((fg >> 16) & 0xFF) * alpha) + (((bg >> 16) & 0xFF) * inv)) >> 8;
    return 0xFF000000 | (b << 16) | (g << 8) | r;
}

static void gfx_grad_v(int x, int y, int w, int h, u32 top_col, u32 bot_col) {
    if (h <= 0) return;
    for (int row = 0; row < h; ++row) {
        int t = (row * 255) / (h > 1 ? h - 1 : 1);
        u32 c = cx_blend(top_col, bot_col, t);
        gfx_rect(x, y + row, w, 1, c);
    }
}

static void gfx_circle_aa(int cx, int cy, int r, u32 col) {
    u32 *fb = VRAM_BASE;
    for (int dy = -r - 1; dy <= r + 1; ++dy) {
        int py = cy + dy;
        if (py < 0 || py >= 272) continue;
        for (int dx = -r - 1; dx <= r + 1; ++dx) {
            int px = cx + dx;
            if (px < 0 || px >= 480) continue;
            float dist = sqrtf((float)(dx * dx + dy * dy));
            float cov = (float)r + 0.5f - dist;
            if (cov > 0.0f) {
                int a = (cov >= 1.0f) ? 255 : (int)(cov * 255.0f);
                fb[py * 512 + px] = cx_blend(fb[py * 512 + px], col, a);
            }
        }
    }
}

static void gfx_ring_aa(int cx, int cy, int r_out, int r_in, int pct, u32 fg, u32 bg_ring) {
    u32 *fb = VRAM_BASE;
    float max_ang = (pct / 100.0f) * 6.2831853f;
    for (int dy = -r_out - 1; dy <= r_out + 1; ++dy) {
        int py = cy + dy;
        if (py < 0 || py >= 272) continue;
        for (int dx = -r_out - 1; dx <= r_out + 1; ++dx) {
            int px = cx + dx;
            if (px < 0 || px >= 480) continue;
            float d = sqrtf((float)(dx * dx + dy * dy));
            float a_out = (float)r_out + 0.5f - d;
            float a_in  = d - ((float)r_in - 0.5f);
            float cov = (a_out < a_in) ? a_out : a_in;
            if (cov > 0.0f) {
                int alpha = (cov >= 1.0f) ? 255 : (int)(cov * 255.0f);
                float ang = atan2f((float)dx, (float)(-dy));
                if (ang < 0.0f) ang += 6.2831853f;
                u32 c = (ang <= max_ang) ? fg : bg_ring;
                fb[py * 512 + px] = cx_blend(fb[py * 512 + px], c, alpha);
            }
        }
    }
}

static void gfx_tile_icon(int cx, int cy, int tab, int idx) {
    u32 w = 0xFFFFFFFF;
    if (tab == 0 && idx == 0) { /* SD-Karte */
        gfx_rect(cx - 8, cy - 10, 16, 20, w);
        gfx_rect(cx - 5, cy - 8, 2, 5, 0xFF0098FF);
        gfx_rect(cx - 1, cy - 8, 2, 5, 0xFF0098FF);
        gfx_rect(cx + 3, cy - 8, 2, 5, 0xFF0098FF);
    } else if (tab == 0 && idx == 1) { /* Download-Pfeil */
        gfx_rect(cx - 2, cy - 10, 4, 11, w);
        for (int i = 0; i < 7; ++i) gfx_rect(cx - (6 - i), cy + i, (6 - i) * 2 + 1, 1, w);
        gfx_rect(cx - 8, cy + 9, 17, 2, w);
    } else if (tab == 0 && idx == 2) { /* Ordner / Apps */
        gfx_rect(cx - 10, cy - 8, 9, 3, w);
        gfx_rect(cx - 10, cy - 5, 20, 14, w);
    } else if (tab == 0 && idx == 3) { /* Papierkorb */
        gfx_rect(cx - 8, cy - 8, 16, 2, w);
        gfx_rect(cx - 3, cy - 10, 6, 2, w);
        gfx_rect(cx - 6, cy - 5, 12, 14, w);
    } else if (tab == 1 && idx == 0) { /* Bild / Berge */
        gfx_rect(cx - 10, cy - 8, 20, 16, w);
        gfx_circle_aa(cx - 4, cy - 3, 2, 0xFFB0279C);
        for (int i = 0; i < 7; ++i) gfx_rect(cx - 1 + i, cy + 6 - i, 10 - i, 1, 0xFFB0279C);
    } else if (tab == 1 && idx == 1) { /* Musiknote */
        gfx_circle_aa(cx - 4, cy + 5, 4, w);
        gfx_circle_aa(cx + 5, cy + 3, 4, w);
        gfx_rect(cx - 1, cy - 8, 2, 13, w);
        gfx_rect(cx + 7, cy - 10, 2, 13, w);
        gfx_rect(cx - 1, cy - 10, 10, 3, w);
    } else if (tab == 1 && idx == 2) { /* Gamepad / ISO */
        gfx_circle_aa(cx - 5, cy + 1, 6, w);
        gfx_circle_aa(cx + 5, cy + 1, 6, w);
        gfx_rect(cx - 5, cy - 4, 11, 8, w);
    } else if (tab == 1 && idx == 3) { /* Dokument */
        gfx_rect(cx - 8, cy - 10, 16, 20, w);
        gfx_rect(cx - 5, cy - 5, 10, 2, 0xFFE5881E);
        gfx_rect(cx - 5, cy - 1, 10, 2, 0xFFE5881E);
        gfx_rect(cx - 5, cy + 3, 7, 2, 0xFFE5881E);
    } else if (tab == 2 && idx == 0) { /* WLAN / FTP */
        gfx_circle_aa(cx, cy + 6, 3, w);
        gfx_ring_aa(cx, cy + 6, 8, 6, 100, w, w);
        gfx_ring_aa(cx, cy + 6, 13, 11, 100, w, w);
    } else if (tab == 2 && idx == 1) { /* DLNA / Screen */
        gfx_rect(cx - 10, cy - 8, 20, 13, w);
        gfx_rect(cx - 8, cy - 6, 16, 9, 0xFFC29010);
        gfx_rect(cx - 4, cy + 7, 8, 2, w);
    } else if (tab == 2 && idx == 2) { /* SMB / Server */
        gfx_rect(cx - 9, cy - 9, 18, 7, w);
        gfx_rect(cx - 9, cy + 1, 18, 7, w);
        gfx_rect(cx - 6, cy - 6, 2, 2, 0xFFE5881E);
        gfx_rect(cx - 6, cy + 4, 2, 2, 0xFFE5881E);
    } else { /* Analyse / Tortendiagramm */
        gfx_ring_aa(cx, cy, 10, 4, 72, w, 0x88FFFFFF);
    }
}


static void gfx_round_card(int x, int y, int w, int h, int r, u32 col, int shadow) {
    if (shadow) {
        u32 sh = g_cx_dark ? 0xFF0C0A09 : 0xFFD8DCE0;
        gfx_rect(x + r, y + 2, w - 2 * r, h, sh);
        gfx_rect(x, y + r + 2, w, h - 2 * r, sh);
        gfx_circle_aa(x + r, y + r + 2, r, sh);
        gfx_circle_aa(x + w - r - 1, y + r + 2, r, sh);
        gfx_circle_aa(x + r, y + h - r + 1, r, sh);
        gfx_circle_aa(x + w - r - 1, y + h - r + 1, r, sh);
    }
    gfx_rect(x + r, y, w - 2 * r, h, col);
    gfx_rect(x, y + r, w, h - 2 * r, col);
    gfx_circle_aa(x + r, y + r, r, col);
    gfx_circle_aa(x + w - r - 1, y + r, r, col);
    gfx_circle_aa(x + r, y + h - r - 1, r, col);
    gfx_circle_aa(x + w - r - 1, y + h - r - 1, r, col);
}

static void gfx_doc_icon(int x, int y, int is_dir, u32 col) {
    if (is_dir) {
        gfx_rect(x, y + 1, 8, 3, col);
        gfx_round_card(x, y + 3, 18, 13, 2, col, 0);
        gfx_rect(x + 2, y + 6, 14, 1, 0x66FFFFFF);
    } else {
        gfx_round_card(x + 2, y, 14, 17, 2, col, 0);
        /* Eselsohr oben rechts */
        gfx_rect(x + 11, y, 5, 5, CX_CARD);
        gfx_rect(x + 11, y + 4, 5, 1, 0x55000000);
        gfx_rect(x + 11, y, 1, 5, 0x55000000);
        /* Textlinien */
        gfx_rect(x + 4, y + 7, 9, 1, 0xDDFFFFFF);
        gfx_rect(x + 4, y + 10, 9, 1, 0xDDFFFFFF);
        gfx_rect(x + 4, y + 13, 6, 1, 0xDDFFFFFF);
    }
}

#endif
