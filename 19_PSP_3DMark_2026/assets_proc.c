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

    free(tmp);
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
    sceGuTexMode(GU_PSM_8888, 0, 0, 1);
    sceGuTexImage(0, HD_TEX_W, HD_TEX_H, HD_TEX_W, tex);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
}

void assets_bind_lava_veins(void)    { bind_hd(g_tex_lava); }
void assets_bind_scifi_tile(void)    { bind_hd(g_tex_tile); }
void assets_bind_armor_ice(void)     { bind_hd(g_tex_ice); }
void assets_bind_stained_glass(void) { bind_hd(g_tex_glass); }

void assets_enable_envmap(void) {
    sceGuTexMapMode(GU_ENVIRONMENT_MAP, 0, 1);
    sceGuTexProjMapMode(GU_NORMAL);
}

void assets_disable_envmap(void) {
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    sceGuTexProjMapMode(GU_UV);
}
