#include <malloc.h>
#include "assets_proc.h"
#include "gu_core.h"
#include <math.h>
#include <stdlib.h>

/* VRAM-Adressen im TEX_POOL_VRAM (ab Offset 0x0D8400) */
#define VRAM_TEX_MAGMA    (TEX_POOL_VRAM + 0x00000) /* 256x256 T8 = 64 KB */
#define VRAM_TEX_SCIFI    (TEX_POOL_VRAM + 0x10000) /* 256x256 T8 = 64 KB */
#define VRAM_TEX_LIGHTMAP (TEX_POOL_VRAM + 0x20000) /* 256x256 T8 = 64 KB */
#define VRAM_TEX_ENV      (TEX_POOL_VRAM + 0x30000) /* 128x128 5650 = 32 KB */

static unsigned int __attribute__((aligned(16))) g_clut_magma[256];
static unsigned int __attribute__((aligned(16))) g_clut_scifi[256];
static unsigned int __attribute__((aligned(16))) g_clut_light[256];
static u8 __attribute__((aligned(16))) g_tmp_tex[256 * 256];

static void swizzle_texture(u8 *out, const u8 *in, unsigned int width_bytes, unsigned int height) {
    unsigned int width_blocks = width_bytes / 16;
    unsigned int height_blocks = height / 8;
    unsigned int src_pitch = (width_bytes - 16) / 4;
    unsigned int src_row = width_bytes * 8;
    const u8 *ysrc = in;
    u32 *dst = (u32 *)out;

    for (unsigned int by = 0; by < height_blocks; ++by) {
        const u8 *xsrc = ysrc;
        for (unsigned int bx = 0; bx < width_blocks; ++bx) {
            const u32 *src = (const u32 *)xsrc;
            for (unsigned int j = 0; j < 8; ++j) {
                *dst++ = *src++; *dst++ = *src++; *dst++ = *src++; *dst++ = *src++;
                src += src_pitch;
            }
            xsrc += 16;
        }
        ysrc += src_row;
    }
}

static unsigned short pack_bgr565(int r, int g, int b) {
    if (r < 0) r = 0;
    if (r > 255) r = 255;
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    if (b < 0) b = 0;
    if (b > 255) b = 255;
    return (unsigned short)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));
}

void assets_proc_init(void) {
    srand(1337);

    for (int i = 0; i < 256; ++i) {
        float t = (float)i / 255.0f;
        /* Fire Strike Magma/Basalt Palette */
        int mr = (int)(36.0f + 219.0f * t);
        int mg = (int)(12.0f + 195.0f * t * t);
        int mb = (int)(8.0f  + 75.0f  * t * t * t);
        g_clut_magma[i] = 0xFF000000u | ((unsigned int)mb << 16) | ((unsigned int)mg << 8) | (unsigned int)mr;

        /* Time Spy Sci-Fi Base Palette */
        int sr = (int)(10.0f + 70.0f * t * t);
        int sg = (int)(24.0f + 165.0f * t);
        int sb = (int)(52.0f + 203.0f * (t > 0.0001f ? sqrtf(t) : 0.0f));
        g_clut_scifi[i] = 0xFF000000u | ((unsigned int)sb << 16) | ((unsigned int)sg << 8) | (unsigned int)sr;

        /* Additive Neon Lightmap Palette */
        int lr = (int)(20.0f + 220.0f * t * t);
        int lg = (int)(40.0f + 215.0f * t);
        int lb = (int)(80.0f + 175.0f * t);
        g_clut_light[i] = 0xFF000000u | ((unsigned int)lb << 16) | ((unsigned int)lg << 8) | (unsigned int)lr;
    }

    /* 1. Fire Strike Magma & Basalt Texture (256x256 T8 geswizzelt ins VRAM) */
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            float n = 0.5f + 0.25f * (sinf((float)x * 0.075f) + cosf((float)y * 0.075f));
            n += ((float)(rand() & 31) / 31.0f) * 0.12f;
            if ((x % 32) == 0 || (y % 32) == 0) n *= 0.22f;
            if (n > 1.0f) n = 1.0f;
            g_tmp_tex[y * 256 + x] = (u8)(n * 255.0f);
        }
    }
    swizzle_texture((u8 *)(0x44000000u + VRAM_TEX_MAGMA), g_tmp_tex, 256, 256);

    /* 2. Time Spy Sci-Fi Panel Texture (256x256 T8 geswizzelt ins VRAM) */
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            float v = ((x % 32) == 0 || (y % 32) == 0) ? 0.88f : (0.16f + 0.12f * sinf((float)(x + y) * 0.05f));
            if (((x % 64) == 4 && (y % 64) < 24)) v = 0.95f;
            g_tmp_tex[y * 256 + x] = (u8)(v * 255.0f);
        }
    }
    swizzle_texture((u8 *)(0x44000000u + VRAM_TEX_SCIFI), g_tmp_tex, 256, 256);

    /* 3. Additive Neon-Lightmap (256x256 T8 geswizzelt ins VRAM) */
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            float glow = 0.0f;
            if ((y % 64) >= 28 && (y % 64) <= 35) glow = 0.85f;
            if ((x % 128) >= 60 && (x % 128) <= 67) glow = 0.95f;
            g_tmp_tex[y * 256 + x] = (u8)(glow * 255.0f);
        }
    }
    swizzle_texture((u8 *)(0x44000000u + VRAM_TEX_LIGHTMAP), g_tmp_tex, 256, 256);

    /* 4. 128x128 Sphaerische Chrom-Environment-Map (GU_PSM_5650) */
    unsigned short *env = (unsigned short *)(0x44000000u + VRAM_TEX_ENV);
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 128; ++x) {
            float dx = ((float)x - 64.0f) / 64.0f;
            float dy = ((float)y - 64.0f) / 64.0f;
            float r = sqrtf(dx * dx + dy * dy);
            float spec = (r < 1.0f) ? (1.0f - r) : 0.0f;
            int cr = (int)(35.0f + 195.0f * spec * spec);
            int cg = (int)(120.0f + 135.0f * spec);
            int cb = (int)(195.0f + 60.0f * (spec > 0.0001f ? sqrtf(spec) : 0.0f));
            env[y * 128 + x] = pack_bgr565(cr, cg, cb);
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

void assets_bind_magma(void) {
    sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
    sceGuClutLoad(32, g_clut_magma);
    sceGuTexMode(GU_PSM_T8, 0, 0, GU_TRUE);
    sceGuTexImage(0, 256, 256, 256, (void *)(0x04000000u + VRAM_TEX_MAGMA));
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
}

void assets_bind_scifi(void) {
    sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
    sceGuClutLoad(32, g_clut_scifi);
    sceGuTexMode(GU_PSM_T8, 0, 0, GU_TRUE);
    sceGuTexImage(0, 256, 256, 256, (void *)(0x04000000u + VRAM_TEX_SCIFI));
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
}

void assets_bind_lightmap(void) {
    sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
    sceGuClutLoad(32, g_clut_light);
    sceGuTexMode(GU_PSM_T8, 0, 0, GU_TRUE);
    sceGuTexImage(0, 256, 256, 256, (void *)(0x04000000u + VRAM_TEX_LIGHTMAP));
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
}

void *assets_get_env_vram(void) {
    return (void *)(0x04000000u + VRAM_TEX_ENV);
}

static unsigned short *g_tex_chrome = NULL;
static unsigned short *g_tex_veins  = NULL;

void assets_bind_chrome(void) {
    if (!g_tex_chrome) {
        g_tex_chrome = (unsigned short *)memalign(16, 64 * 64 * 2);
        for (int y = 0; y != 64; ++y) {
            for (int x = 0; x != 64; ++x) {
                float nx = ((float)x - 31.5f) / 31.5f;
                float ny = ((float)y - 31.5f) / 31.5f;
                float r2 = nx * nx + ny * ny;
                int spec = (r2 < 0.12f) ? 255 : (int)(180.0f * expf(-r2 * 2.2f) + 55.0f);
                int b = spec + 25; if (b > 255) b = 255;
                g_tex_chrome[y * 64 + x] = pack_bgr565(spec, spec + 10 > 255 ? 255 : spec + 10, b);
            }
        }
        sceKernelDcacheWritebackRange(g_tex_chrome, 64 * 64 * 2);
    }
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_5650, 0, 0, 0);
    sceGuTexImage(0, 64, 64, 64, g_tex_chrome);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexMapMode(GU_ENVIRONMENT_MAP, 0, 1);
}

void assets_bind_lava_veins(void) {
    if (!g_tex_veins) {
        g_tex_veins = (unsigned short *)memalign(16, 64 * 64 * 2);
        for (int y = 0; y != 64; ++y) {
            for (int x = 0; x != 64; ++x) {
                float v = sinf((float)x * 0.28f + sinf((float)y * 0.22f) * 2.2f);
                float crack = fabsf(v);
                if (crack < 0.18f) {
                    g_tex_veins[y * 64 + x] = pack_bgr565(255, 190, 40);
                } else if (crack < 0.32f) {
                    g_tex_veins[y * 64 + x] = pack_bgr565(220, 65, 10);
                } else {
                    g_tex_veins[y * 64 + x] = pack_bgr565(34, 28, 38);
                }
            }
        }
        sceKernelDcacheWritebackRange(g_tex_veins, 64 * 64 * 2);
    }
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    sceGuTexMode(GU_PSM_5650, 0, 0, 0);
    sceGuTexImage(0, 64, 64, 64, g_tex_veins);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
}

static unsigned short __attribute__((aligned(64))) g_tex_tile[64 * 64];
static int g_tile_ready = 0;
void assets_bind_scifi_tile(void) {
    if (!g_tile_ready) {
        for (int y = 0; y != 64; ++y) {
            for (int x = 0; x != 64; ++x) {
                int edge = (x == 0 || x == 63 || y == 0 || y == 63 || x == 32 || y == 32);
                int vein = ((x * 3 + y * 5) & 31) < 3;
                int r = edge ? 110 : (vein ? 68 : 42 + ((x ^ y) & 15));
                int g = edge ? 130 : (vein ? 78 : 48 + ((x + y) & 15));
                int b = edge ? 165 : (vein ? 96 : 62 + ((x * 2) & 15));
                g_tex_tile[y * 64 + x] = (unsigned short)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));
            }
        }
        sceKernelDcacheWritebackInvalidateAll();
        g_tile_ready = 1;
    }
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_5650, 0, 0, GU_FALSE);
    sceGuTexImage(0, 64, 64, 64, g_tex_tile);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
}
