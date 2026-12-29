#include "assets_proc.h"
#include <pspgu.h>
#include <pspkernel.h>
#include <malloc.h>
#include <math.h>

#define HD_TEX_W 256
#define HD_TEX_H 256

static unsigned int *g_tex_lava  = 0;
static unsigned int *g_tex_tile  = 0;
static unsigned int *g_tex_ice   = 0;
static unsigned int *g_tex_glass = 0;
static unsigned int *g_mip128 = 0;
static unsigned int *g_mip64 = 0;
static unsigned int *g_tex_glow = 0;

static void swizzle_fast_rgba(unsigned int *dst, const unsigned int *src, int width_bytes, int height);
static void build_mip_levels(unsigned int *dst128, unsigned int *dst64, const unsigned int *src256) {
    unsigned int *t128 = (unsigned int *)memalign(16, 128 * 128 * 4);
    unsigned int *t64  = (unsigned int *)memalign(16, 64 * 64 * 4);
    if (!t128 || !t64) { if (t128) free(t128); if (t64) free(t64); return; }
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 128; ++x) {
            unsigned int c0 = src256[(y * 2) * 256 + (x * 2)];
            unsigned int c1 = src256[(y * 2) * 256 + (x * 2 + 1)];
            unsigned int c2 = src256[(y * 2 + 1) * 256 + (x * 2)];
            unsigned int c3 = src256[(y * 2 + 1) * 256 + (x * 2 + 1)];
            unsigned int r = (((c0 & 0xFF) + (c1 & 0xFF) + (c2 & 0xFF) + (c3 & 0xFF)) >> 2);
            unsigned int g = ((((c0 >> 8) & 0xFF) + ((c1 >> 8) & 0xFF) + ((c2 >> 8) & 0xFF) + ((c3 >> 8) & 0xFF)) >> 2);
            unsigned int b = ((((c0 >> 16) & 0xFF) + ((c1 >> 16) & 0xFF) + ((c2 >> 16) & 0xFF) + ((c3 >> 16) & 0xFF)) >> 2);
            t128[y * 128 + x] = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    }
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            t64[y * 64 + x] = t128[(y * 2) * 128 + (x * 2)];
        }
    }
    swizzle_fast_rgba(dst128, t128, 128 * 4, 128);
    swizzle_fast_rgba(dst64,  t64,   64 * 4,  64);
    free(t128); free(t64);
}


static void swizzle_fast_rgba(unsigned int *dst, const unsigned int *src, int width_bytes, int height) {
    int rowblocks = width_bytes / 16;
    for (int j = 0; j < height; ++j) {
        for (int i = 0; i < width_bytes; i += 4) {
            int blockx = i / 16;
            int blocky = j / 8;
            int x = (i - blockx * 16) / 4;
            int y = j - blocky * 8;
            int block_index = blockx + blocky * rowblocks;
            int block_address = block_index * 32;
            dst[block_address + y * 4 + x] = src[(j * (width_bytes / 4)) + (i / 4)];
        }
    }
}

static unsigned int pack_rgba(int r, int g, int b) {
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return 0xFF000000u | ((unsigned int)b << 16) | ((unsigned int)g << 8) | (unsigned int)r;
}

void assets_proc_init(void) {
    if (g_tex_lava) return;
    size_t sz = HD_TEX_W * HD_TEX_H * sizeof(unsigned int);
    unsigned int *tmp = (unsigned int *)memalign(16, sz);
    g_tex_lava  = (unsigned int *)memalign(16, sz);
    g_tex_tile  = (unsigned int *)memalign(16, sz);
    g_tex_ice   = (unsigned int *)memalign(16, sz);
    g_tex_glass = (unsigned int *)memalign(16, sz);
    g_mip128 = (unsigned int *)memalign(16, 128 * 128 * 4);
    g_mip64 = (unsigned int *)memalign(16, 64 * 64 * 4);
    g_tex_glow = (unsigned int *)memalign(16, 64 * 64 * 4);
    if (!tmp || !g_tex_lava || !g_tex_tile || !g_tex_ice || !g_tex_glass) return;

    /* 1. 256x256 HD Magma & Basalt-Risse */
    for (int y = 0; y < HD_TEX_H; ++y) {
        float fy = (float)y * (6.2831853f / 256.0f);
        for (int x = 0; x < HD_TEX_W; ++x) {
            float fx = (float)x * (6.2831853f / 256.0f);
            float n1 = sinf(fx * 3.0f + sinf(fy * 2.0f) * 1.4f);
            float n2 = cosf(fy * 4.0f - cosf(fx * 3.0f) * 1.2f);
            float ridge = 1.0f - fabsf(n1 + n2) * 0.5f;
            float grain = sinf(fx * 19.0f) * cosf(fy * 19.0f) * 18.0f;
            if (ridge > 0.82f) {
                float hot = (ridge - 0.82f) * 5.5f;
                tmp[y * HD_TEX_W + x] = pack_rgba(255, (int)(120 + hot * 135), (int)(20 + hot * 180));
            } else {
                int base = (int)(26 + ridge * 38 + grain);
                tmp[y * HD_TEX_W + x] = pack_rgba(base + 14, base, base + 8);
            }
        }
    }
    swizzle_fast_rgba(g_tex_lava, tmp, HD_TEX_W * 4, HD_TEX_H);

    /* 2. 256x256 HD Stein- & Sci-Fi-Panzerplatten mit Mikro-Kratzern & Bevel-Kanten */
    for (int y = 0; y < HD_TEX_H; ++y) {
        int ty = y & 63;
        for (int x = 0; x < HD_TEX_W; ++x) {
            int tx = x & 63;
            float micro = sinf((float)x * 0.37f) * cosf((float)y * 0.41f) * 14.0f + sinf((float)(x + y) * 0.19f) * 8.0f;
            int c = 148 + (int)micro;
            if (tx < 3 || ty < 3) c += 48;
            else if (tx > 60 || ty > 60) c -= 58;
            if ((tx == 6 || tx == 57) && (ty == 6 || ty == 57)) c += 42;
            tmp[y * HD_TEX_W + x] = pack_rgba(c + 8, c + 4, c);
        }
    }
    swizzle_fast_rgba(g_tex_tile, tmp, HD_TEX_W * 4, HD_TEX_H);

    /* 3. 256x256 HD Gebuersteter Stahl & Frost-Kristall-Panzerung */
    for (int y = 0; y < HD_TEX_H; ++y) {
        float fy = (float)y * 0.08f;
        for (int x = 0; x < HD_TEX_W; ++x) {
            float fx = (float)x * 0.08f;
            float vein = fabsf(sinf(fx * 1.7f + cosf(fy * 1.3f) * 2.0f));
            float brush = sinf((float)y * 0.85f) * 10.0f;
            int b = (int)(175 + vein * 65 + brush);
            tmp[y * HD_TEX_W + x] = pack_rgba(b - 28, b - 6, b + 18);
        }
    }
    swizzle_fast_rgba(g_tex_ice, tmp, HD_TEX_W * 4, HD_TEX_H);

    /* 4. 256x256 HD Kathedralen-Buntglas-Rosettenfenster */
    for (int y = 0; y < HD_TEX_H; ++y) {
        float dy = (float)(y - 128) / 128.0f;
        for (int x = 0; x < HD_TEX_W; ++x) {
            float dx = (float)(x - 128) / 128.0f;
            float r = sqrtf(dx * dx + dy * dy);
            float a = atan2f(dy, dx);
            float spoke = fabsf(sinf(a * 8.0f));
            float ring = fabsf(sinf(r * 18.0f));
            if (spoke < 0.12f || ring < 0.12f) {
                tmp[y * HD_TEX_W + x] = pack_rgba(24, 18, 34);
            } else {
                int seg = ((int)((a + 3.14159f) * 2.546f) + (int)(r * 4.0f)) % 3;
                if (seg == 0) tmp[y * HD_TEX_W + x] = pack_rgba(120, 225, 255);
                else if (seg == 1) tmp[y * HD_TEX_W + x] = pack_rgba(235, 130, 255);
                else tmp[y * HD_TEX_W + x] = pack_rgba(255, 220, 110);
            }
        }
    }
    swizzle_fast_rgba(g_tex_glass, tmp, HD_TEX_W * 4, HD_TEX_H);
    if (g_mip128 && g_mip64) build_mip_levels(g_mip128, g_mip64, tmp);

    free(tmp);
    if (g_tex_glow) {
        unsigned int *tg = (unsigned int *)memalign(16, 64 * 64 * 4);
        if (tg) {
            for (int y = 0; y < 64; ++y) {
                float dy = (float)(y - 32) / 31.0f;
                for (int x = 0; x < 64; ++x) {
                    float dx = (float)(x - 32) / 31.0f;
                    float d = sqrtf(dx * dx + dy * dy);
                    float a = (d < 1.0f) ? powf(1.0f - d, 2.2f) : 0.0f;
                    int v = (int)(a * 255.0f);
                    tg[y * 64 + x] = ((unsigned int)v << 24) | 0x00FFFFFFu;
                }
            }
            swizzle_fast_rgba(g_tex_glow, tg, 64 * 4, 64);
            free(tg);
        }
    }
    sceKernelDcacheWritebackAll();
}

void assets_proc_free(void) {
    if (g_tex_lava)  { free(g_tex_lava);  g_tex_lava = 0; }
    if (g_tex_tile)  { free(g_tex_tile);  g_tex_tile = 0; }
    if (g_tex_ice)   { free(g_tex_ice);   g_tex_ice = 0; }
    if (g_tex_glass) { free(g_tex_glass); g_tex_glass = 0; }
}

static void bind_hd(const unsigned int *tex) {
    if (!tex) return;
    sceGuEnable(GU_TEXTURE_2D);
    if (g_mip128 && g_mip64) {
        sceGuTexMode(GU_PSM_8888, 2, 0, 1);
        sceGuTexImage(0, 256, 256, 256, tex);
        sceGuTexImage(1, 128, 128, 128, g_mip128);
        sceGuTexImage(2,  64,  64,  64, g_mip64);
        sceGuTexFilter(GU_LINEAR_MIPMAP_LINEAR, GU_LINEAR);
        sceGuTexSlope(1.0f);
    } else {
        sceGuTexMode(GU_PSM_8888, 0, 0, 1);
        sceGuTexImage(0, 256, 256, 256, tex);
        sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    }
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
}

void assets_bind_lava_veins(void)    { bind_hd(g_tex_lava); }
void assets_bind_scifi_tile(void)    { bind_hd(g_tex_tile); }
void assets_bind_armor_ice(void)     { bind_hd(g_tex_ice); }
void assets_bind_stained_glass(void) { bind_hd(g_tex_glass); }

void assets_enable_envmap(void) {
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    sceGuTexProjMapMode(GU_UV);
}

void assets_disable_envmap(void) {
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    sceGuTexProjMapMode(GU_UV);
}

void assets_bind_glow_sprite(void) {
    if (!g_tex_glow) return;
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 1);
    sceGuTexImage(0, 64, 64, 64, g_tex_glow);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
}
