#ifndef UI_2026_H
#define UI_2026_H

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <stdint.h>
#include <string.h>

static unsigned int __attribute__((aligned(16))) g_gu_list[1024];
static uint32_t *g_draw_ptr = (uint32_t *)0x44000000u;
static int g_buf_idx = 0;

static const uint8_t g_f5x7[96][5] = {
    {0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},{36,42,127,42,18},
    {35,19,8,100,98},{54,73,85,34,80},{0,5,3,0,0},{0,28,34,65,0},{0,65,34,28,0},
    {20,8,62,8,20},{8,8,62,8,8},{0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},
    {32,16,8,4,2},{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
    {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},
    {6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},{8,20,34,65,0},{20,20,20,20,20},
    {0,65,34,20,8},{2,1,81,9,6},{50,73,121,65,62},{126,17,17,17,126},{127,73,73,73,54},
    {62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},
    {127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},
    {127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},
    {63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},{0,127,65,65,0},
    {2,4,8,16,32},{0,65,65,127,0},{4,2,1,2,4},{64,64,64,64,64},{0,1,2,4,0},
    {32,84,84,84,120},{127,72,68,68,56},{56,68,68,68,32},{56,68,68,72,127},{56,84,84,84,24},
    {8,126,9,1,2},{12,82,82,82,62},{127,8,4,4,120},{0,68,125,64,0},{32,64,68,61,0},
    {127,16,40,68,0},{0,65,127,64,0},{124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},
    {124,20,20,20,8},{8,20,20,24,124},{124,8,4,4,8},{72,84,84,84,32},{4,63,68,64,32},
    {60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},{68,40,16,40,68},{12,80,80,80,60},
    {68,100,84,76,68},{0,8,54,65,0},{0,0,127,0,0},{0,65,54,8,0},{8,4,8,16,8},{0,0,0,0,0}
};

static void ui_init_2026(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, 512);
    sceGuDispBuffer(480, 272, (void *)0x88000, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
    g_buf_idx = 0;
    g_draw_ptr = (uint32_t *)0x44000000u;
}

static inline uint32_t *ui_backbuf(void) { return g_draw_ptr; }

static void ui_present_2026(void) {
    sceDisplayWaitVblankStart();
    void *fb_now = sceGuSwapBuffers();
    g_buf_idx ^= 1;
    g_draw_ptr = (uint32_t *)(0x44000000u + (uint32_t)(uintptr_t)fb_now);
}

static void ui_fill(int x0, int y0, int w, int h, uint32_t col) {
    if (x0 < 0) { w += x0; x0 = 0; }
    if (y0 < 0) { h += y0; y0 = 0; }
    if (x0 + w > 480) w = 480 - x0;
    if (y0 + h > 272) h = 272 - y0;
    uint32_t *fb = ui_backbuf();
    for (int y = y0; y < y0 + h; ++y) {
        uint32_t *row = fb + y * 512 + x0;
        for (int x = 0; x < w; ++x) row[x] = col;
    }
}

static void ui_card(int x, int y, int w, int h, uint32_t fill, uint32_t border) {
    ui_fill(x, y, w, h, fill);
    ui_fill(x, y, w, 1, border);
    ui_fill(x, y + h - 1, w, 1, border);
    ui_fill(x, y, 1, h, border);
    ui_fill(x + w - 1, y, 1, h, border);
}

static void ui_bar(int x, int y, int w, int h, int pct, uint32_t fg) {
    if (pct < 0) pct = 0; if (pct > 100) pct = 100;
    ui_card(x, y, w, h, 0xFF0E1420u, 0xFF2B384Eu);
    int fw = ((w - 2) * pct) / 100;
    if (fw > 0) ui_fill(x + 1, y + 1, fw, h - 2, fg);
}

static void ui_txt(int x, int y, const char *s, uint32_t col) {
    uint32_t *fb = ui_backbuf();
    while (*s && x < 474) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const uint8_t *g = g_f5x7[c - 32];
        for (int ci = 0; ci < 5; ++ci) {
            uint8_t b = g[ci];
            for (int ri = 0; ri < 7; ++ri)
                if (b & (1 << ri)) fb[(y + ri) * 512 + (x + ci)] = col;
        }
        x += 6;
    }
}
#endif
