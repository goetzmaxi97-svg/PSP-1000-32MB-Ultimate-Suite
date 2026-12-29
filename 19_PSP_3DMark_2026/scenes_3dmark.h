#ifndef SCENES_3DMARK_H
#define SCENES_3DMARK_H

#include <pspkernel.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

#define TEX_SZ 128

typedef struct {
    float u, v;
    unsigned int color;
    float x, y, z;
} TexVtx3D;

static unsigned int __attribute__((aligned(16))) tex_magma[TEX_SZ * TEX_SZ];
static unsigned int __attribute__((aligned(16))) tex_scifi[TEX_SZ * TEX_SZ];

static inline unsigned int mk_abgr(int r, int g, int b, int a) {
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    if (a < 0) a = 0; if (a > 255) a = 255;
    return ((unsigned int)a << 24) | ((unsigned int)b << 16) | ((unsigned int)g << 8) | (unsigned int)r;
}

/* Erzeugt beim Start prozedurale 128x128 Magma/Schmiede- & Sci-Fi-Holo-Texturen im RAM */
static inline void generate_3dmark_textures(void) {
    for (int y = 0; y < TEX_SZ; ++y) {
        for (int x = 0; x < TEX_SZ; ++x) {
            float fx = (float)x / 16.0f;
            float fy = (float)y / 16.0f;

            /* 1. Fire Strike Magma- & Schmiede-Textur */
            float wave = sinf(fx) + cosf(fy) + sinf((fx + fy) * 0.7f);
            float heat = 0.5f + 0.25f * wave;
            int mr = (int)(160.0f + 95.0f * heat);
            int mg = (int)(35.0f  + 145.0f * heat * heat);
            int mb = (int)(10.0f  + 35.0f * heat * heat * heat);
            if (((x % 32) == 0 || (y % 32) == 0) && heat < 0.55f) {
                mr = 45; mg = 32; mb = 28; /* Dunkle Schmiedeeisen-Fugen */
            }
            tex_magma[y * TEX_SZ + x] = mk_abgr(mr, mg, mb, 255);

            /* 2. Time Spy Sci-Fi-Museum & Laser-Grid-Textur */
            int grid = ((x % 16) == 0 || (y % 16) == 0) ? 1 : 0;
            int sub  = ((x % 64) == 1 || (y % 64) == 1) ? 1 : 0;
            float pulse = 0.5f + 0.5f * sinf(fx * 0.5f) * cosf(fy * 0.5f);
            if (sub) {
                tex_scifi[y * TEX_SZ + x] = mk_abgr(120, 240, 255, 255);
            } else if (grid) {
                tex_scifi[y * TEX_SZ + x] = mk_abgr(35, 145, 210, 235);
            } else {
                tex_scifi[y * TEX_SZ + x] = mk_abgr((int)(10 + 18 * pulse), (int)(26 + 38 * pulse), (int)(52 + 65 * pulse), 210);
            }
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

/* Zeichnet eine 3D-Saeule / Architektur-Block mit Textur-Mapping */
static inline void draw_textured_pillar(float cx, float cy, float cz, float sx, float sy, float sz, unsigned int tint) {
    float x0 = cx - sx, x1 = cx + sx;
    float y0 = cy - sy, y1 = cy + sy;
    float z0 = cz - sz, z1 = cz + sz;

    TexVtx3D *v = (TexVtx3D *)sceGuGetMemory(24 * sizeof(TexVtx3D));
    if (!v) return;

    /* Vorderseite */
    v[0]  = (TexVtx3D){ 0.0f, 0.0f, tint, x0, y1, z1 }; v[1]  = (TexVtx3D){ 0.0f, 2.0f, tint, x0, y0, z1 }; v[2]  = (TexVtx3D){ 1.0f, 2.0f, tint, x1, y0, z1 };
    v[3]  = (TexVtx3D){ 0.0f, 0.0f, tint, x0, y1, z1 }; v[4]  = (TexVtx3D){ 1.0f, 2.0f, tint, x1, y0, z1 }; v[5]  = (TexVtx3D){ 1.0f, 0.0f, tint, x1, y1, z1 };
    /* Rueckseite */
    v[6]  = (TexVtx3D){ 0.0f, 0.0f, tint, x1, y1, z0 }; v[7]  = (TexVtx3D){ 0.0f, 2.0f, tint, x1, y0, z0 }; v[8]  = (TexVtx3D){ 1.0f, 2.0f, tint, x0, y0, z0 };
    v[9]  = (TexVtx3D){ 0.0f, 0.0f, tint, x1, y1, z0 }; v[10] = (TexVtx3D){ 1.0f, 2.0f, tint, x0, y0, z0 }; v[11] = (TexVtx3D){ 1.0f, 0.0f, tint, x0, y1, z0 };
    /* Links */
    v[12] = (TexVtx3D){ 0.0f, 0.0f, tint, x0, y1, z0 }; v[13] = (TexVtx3D){ 0.0f, 2.0f, tint, x0, y0, z0 }; v[14] = (TexVtx3D){ 1.0f, 2.0f, tint, x0, y0, z1 };
    v[15] = (TexVtx3D){ 0.0f, 0.0f, tint, x0, y1, z0 }; v[16] = (TexVtx3D){ 1.0f, 2.0f, tint, x0, y0, z1 }; v[17] = (TexVtx3D){ 1.0f, 0.0f, tint, x0, y1, z1 };
    /* Rechts */
    v[18] = (TexVtx3D){ 0.0f, 0.0f, tint, x1, y1, z1 }; v[19] = (TexVtx3D){ 0.0f, 2.0f, tint, x1, y0, z1 }; v[20] = (TexVtx3D){ 1.0f, 2.0f, tint, x1, y0, z0 };
    v[21] = (TexVtx3D){ 0.0f, 0.0f, tint, x1, y1, z1 }; v[22] = (TexVtx3D){ 1.0f, 2.0f, tint, x1, y0, z0 }; v[23] = (TexVtx3D){ 1.0f, 0.0f, tint, x1, y1, z0 };

    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 24, 0, v);
}

/* Zeichnet den Hallenboden (Magma-Boden in Fire Strike / Reflexions-Boden in Time Spy) */
static inline void draw_hall_floor(float y, float half_w, float z_near, float z_far, unsigned int tint) {
    TexVtx3D *v = (TexVtx3D *)sceGuGetMemory(6 * sizeof(TexVtx3D));
    if (!v) return;
    v[0] = (TexVtx3D){ 0.0f, 0.0f, tint, -half_w, y, z_far  };
    v[1] = (TexVtx3D){ 0.0f, 6.0f, tint, -half_w, y, z_near };
    v[2] = (TexVtx3D){ 4.0f, 6.0f, tint,  half_w, y, z_near };
    v[3] = (TexVtx3D){ 0.0f, 0.0f, tint, -half_w, y, z_far  };
    v[4] = (TexVtx3D){ 4.0f, 6.0f, tint,  half_w, y, z_near };
    v[5] = (TexVtx3D){ 4.0f, 0.0f, tint,  half_w, y, z_far  };
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
}

#endif
