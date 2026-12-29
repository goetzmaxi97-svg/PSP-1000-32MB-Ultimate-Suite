#include "psp_ge_ui.h"
#include <pspgu.h>
#include <pspdisplay.h>
#include <pspdebug.h>
#include <psputils.h>

typedef struct {
    unsigned int color;
    short x, y, z;
    short pad;
} __attribute__((aligned(4))) GeVertex;

static unsigned int __attribute__((aligned(16))) ge_list[1024];
static int ge_ready = 0;

void psp_ge_init(void) {
    if (ge_ready) return;
    sceGuInit();
    sceGuStart(GU_DIRECT, ge_list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, 512);
    sceGuDispBuffer(480, 272, (void *)0, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuEnable(GU_DITHER);
    sceGuSendCommandi(0x42, 0x8);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuDisplay(GU_TRUE);
    sceDisplaySetFrameBuf((void *)0x44000000, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    pspDebugScreenSetOffset(0);
    ge_ready = 1;
}

void psp_ge_fill_rect(int x, int y, int w, int h, u32 abgr) {
    if (!ge_ready) psp_ge_init();
    if (w <= 0 || h <= 0) return;

    sceGuStart(GU_DIRECT, ge_list);
    sceGuDisable(GU_BLEND);
    GeVertex *v = (GeVertex *)sceGuGetMemory(2 * sizeof(GeVertex));
    v[0].color = abgr; v[0].x = (short)x;       v[0].y = (short)y;       v[0].z = 0;
    v[1].color = abgr; v[1].x = (short)(x + w); v[1].y = (short)(y + h); v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    sceGuFinish();
    sceGuSync(0, 0);
}

void psp_ge_grad_rect(int x, int y, int w, int h, u32 col_top, u32 col_bot) {
    if (!ge_ready) psp_ge_init();
    if (w <= 0 || h <= 0) return;

    sceGuStart(GU_DIRECT, ge_list);
    sceGuDisable(GU_BLEND);
    GeVertex *v = (GeVertex *)sceGuGetMemory(4 * sizeof(GeVertex));
    v[0].color = col_top; v[0].x = (short)x;       v[0].y = (short)y;       v[0].z = 0;
    v[1].color = col_top; v[1].x = (short)(x + w); v[1].y = (short)y;       v[1].z = 0;
    v[2].color = col_bot; v[2].x = (short)x;       v[2].y = (short)(y + h); v[2].z = 0;
    v[3].color = col_bot; v[3].x = (short)(x + w); v[3].y = (short)(y + h); v[3].z = 0;
    sceGuDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 4, 0, v);
    sceGuFinish();
    sceGuSync(0, 0);
}

void psp_ge_gemini_glow(int cx, int cy, int rx, int ry, u32 col_center, u32 col_edge) {
    if (!ge_ready) psp_ge_init();
    sceGuStart(GU_DIRECT, ge_list);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    static const int cos16[17] = { 256, 236, 181, 98, 0, -98, -181, -236, -256, -236, -181, -98, 0, 98, 181, 236, 256 };
    static const int sin16[17] = { 0, 98, 181, 236, 256, 236, 181, 98, 0, -98, -181, -236, -256, -236, -181, -98, 0 };

    GeVertex *v = (GeVertex *)sceGuGetMemory(18 * sizeof(GeVertex));
    v[0].color = col_center;
    v[0].x = (short)cx;
    v[0].y = (short)cy;
    v[0].z = 0;

    for (int i = 0; i <= 16; ++i) {
        v[i + 1].color = col_edge;
        v[i + 1].x = (short)(cx + (rx * cos16[i]) / 256);
        v[i + 1].y = (short)(cy + (ry * sin16[i]) / 256);
        v[i + 1].z = 0;
    }
    sceGuDrawArray(GU_TRIANGLE_FAN, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 18, 0, v);
    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
}
