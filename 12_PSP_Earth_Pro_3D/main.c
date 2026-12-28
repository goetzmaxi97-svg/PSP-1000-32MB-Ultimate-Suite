#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <psprtc.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputility.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 21, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];

/* 240x120 Hardware-Texture-Atlas + Mipmaps (direkt im schnellen RAM/EDRAM) */
static uint16_t *g_tex_m0 = NULL; /* 512x256 RGB565 Swizzled */
static uint16_t *g_tex_m1 = NULL; /* 256x128 RGB565 Swizzled */
static uint16_t *g_tex_m2 = NULL; /* 128x64  RGB565 Swizzled */
static uint16_t *g_bayern_m0 = NULL; /* 512x512 RGB565 Swizzled Oberbayern/Haiming */
static int g_has_hd_world = 0, g_has_bayern = 0;

typedef struct { float u, v; uint32_t color; float x, y, z; } EarthVertex;
typedef struct { uint32_t color; float x, y, z; } LineVertex;

/* 96x48 Sphere = 9.216 Dreiecke -> 60 FPS konstant auf PSP-1001! */
#define S_COLS 96
#define S_ROWS 48
#define S_VCOUNT (S_ROWS * S_COLS * 6)
static EarthVertex __attribute__((aligned(16))) g_globe_verts[S_VCOUNT];
static EarthVertex __attribute__((aligned(16))) g_bayern_verts[8 * 8 * 6];

/* Umfangreiche Grafik- & Darstellungs-Einstellungen */
static int g_cfg_preset    = 1; /* 0=Performance 60FPS, 1=Photoreal HD, 2=Vivid Pro */
static int g_cfg_sun       = 1; /* Echtzeit-Sonne & Tag/Nacht */
static int g_cfg_rtc       = 1; /* PSP-Uhr (RTC) vs. Manuell */
static int g_cfg_relief    = 1; /* 3D-Gebirgs-Relief (Alpen/Himalaya) */
static int g_cfg_atmo      = 1; /* Blauer Rayleigh-Atmosphaeren-Halo */
static int g_cfg_labels    = 1; /* 3D-Ortsnamen & Gipfel */
static int g_cfg_borders   = 1; /* Gelbe Laendergrenzen & Gradnetz */
static int g_cfg_grid      = 0; /* Breiten-/Laengengradnetz */
static int g_cfg_dms       = 1; /* Grad/Minuten/Sekunden vs. Dezimal */
static int g_cfg_sidebar   = 0; /* Seitenleiste standardmaessig eingeklappt fuer max. Sicht */
static int g_flight_sim    = 0; /* Flugsimulator + Cockpit-HUD */

static const float B_DE[][2]   = { {6.1f,51.8f},{8.6f,54.8f},{14.2f,53.9f},{14.8f,51.0f},{12.1f,50.3f},{13.8f,48.5f},{10.2f,47.5f},{7.6f,47.6f},{6.1f,49.5f},{6.1f,51.8f} };
static const float B_ALPS[][2] = { {6.0f,46.2f},{9.5f,47.5f},{13.8f,48.5f},{16.8f,48.0f},{13.6f,46.5f},{7.0f,45.8f} };

typedef struct { const char *name; float lat; float lon; float dist; } FlyTarget;
static const FlyTarget G_PLACES[] = {
    { "Haiming am Inn (Home)", 48.214f, 12.825f, 1.08f },
    { "Burg zu Burghausen",    48.157f, 12.831f, 1.07f },
    { "Chiemsee / Fraueninsel",47.868f, 12.426f, 1.12f },
    { "Watzmann (2713 m)",     47.554f, 12.922f, 1.10f },
    { "Muenchen Zentrum",      48.138f, 11.573f, 1.14f },
    { "Zugspitze (2962 m)",    47.421f, 10.985f, 1.10f },
    { "Europa Gesamtansicht",  48.500f, 11.000f, 1.85f },
    { "Mount Everest (8848 m)",27.988f, 86.925f, 1.16f },
    { "Tokio / Fuji, Japan",   35.676f, 139.650f,1.25f },
    { "New York / Manhattan",  40.713f,-74.006f, 1.25f }
};
#define PLACE_COUNT 10

static void swizzle_16(uint16_t *dst, const uint16_t *src, int w, int h) {
    int rb = (w * 2) / 16;
    for (int y = 0; y != h; ++y)
        for (int x = 0; x != w; ++x)
            dst[(((y / 8) * rb + (x * 2) / 16) * 128 + (y % 8) * 16 + ((x * 2) % 16)) / 2] = src[y * w + x];
}

static uint16_t pack565(int r, int g, int b) {
    if (r - 255 > 0) r = 255;
    if (g - 255 > 0) g = 255;
    if (b - 255 > 0) b = 255;
    return (uint16_t)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));
}

static void load_maps_fast(void) {
    uint16_t *lin0 = (uint16_t *)memalign(16, 512 * 256 * 2);
    uint16_t *lin1 = (uint16_t *)memalign(16, 256 * 128 * 2);
    uint16_t *lin2 = (uint16_t *)memalign(16, 128 * 64 * 2);
    g_tex_m0 = (uint16_t *)memalign(16, 512 * 256 * 2);
    g_tex_m1 = (uint16_t *)memalign(16, 256 * 128 * 2);
    g_tex_m2 = (uint16_t *)memalign(16, 128 * 64 * 2);
    if (!lin0 || !lin1 || !lin2 || !g_tex_m0 || !g_tex_m1 || !g_tex_m2) return;

    /* 1. Pruefe ob 4096x2048 hd_globe.bin vorhanden ist -> skaliere sauber auf 512x256 Atlas */
    SceUID fd = sceIoOpen("ms0:/EARTH/hd_globe.bin", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        uint16_t *t512 = (uint16_t *)memalign(16, 512 * 512 * 2);
        if (t512) {
            for (int ty = 0; ty != 4; ++ty) {
                for (int tx = 0; tx != 8; ++tx) {
                    if (sceIoRead(fd, t512, 512 * 512 * 2) == 512 * 512 * 2) {
                        for (int y = 0; y != 64; ++y)
                            for (int x = 0; x != 64; ++x)
                                lin0[(ty * 64 + y) * 512 + (tx * 64 + x)] = t512[(y * 8) * 512 + (x * 8)];
                    }
                }
            }
            free(t512);
            g_has_hd_world = 1;
        }
        sceIoClose(fd);
    }

    /* 2. Fallback: eingebaute detaillierte Weltkarte falls noch keine Datei kopiert wurde */
    if (!g_has_hd_world) {
        for (int y = 0; y != 256; ++y) {
            float lat = 90.0f - ((float)y / 255.0f) * 180.0f;
            for (int x = 0; x != 512; ++x) {
                float lon = -180.0f + ((float)x / 511.0f) * 360.0f;
                float n = sinf(lon * 0.08f) * cosf(lat * 0.09f) + 0.5f * cosf((lon - 20.0f) * 0.16f) * sinf(lat * 0.14f);
                if (fabsf(lat) - 72.0f > 0.0f) lin0[y * 512 + x] = pack565(235, 242, 248);
                else if (n - 0.18f > 0.0f) lin0[y * 512 + x] = pack565(56, 118, 54);
                else lin0[y * 512 + x] = pack565(18, 58, 128);
            }
        }
    }

    /* Hardware-Mipmaps erzeugen (512x256 -> 256x128 -> 128x64) */
    for (int y = 0; y != 128; ++y)
        for (int x = 0; x != 256; ++x)
            lin1[y * 256 + x] = lin0[(y * 2) * 512 + (x * 2)];
    for (int y = 0; y != 64; ++y)
        for (int x = 0; x != 128; ++x)
            lin2[y * 128 + x] = lin1[(y * 2) * 256 + (x * 2)];

    swizzle_16(g_tex_m0, lin0, 512, 256);
    swizzle_16(g_tex_m1, lin1, 256, 128);
    swizzle_16(g_tex_m2, lin2, 128, 64);
    free(lin0); free(lin1); free(lin2);

    /* 3. Regionales Oberbayern/Haiming HD-Luftbild (512x512) laden */
    g_bayern_m0 = (uint16_t *)memalign(16, 512 * 512 * 2);
    uint16_t *blin = (uint16_t *)memalign(16, 512 * 512 * 2);
    SceUID bfd = sceIoOpen("ms0:/EARTH/bayern_hd.raw", PSP_O_RDONLY, 0);
    if (bfd >= 0 && g_bayern_m0 && blin) {
        if (sceIoRead(bfd, blin, 512 * 512 * 2) == 512 * 512 * 2) {
            swizzle_16(g_bayern_m0, blin, 512, 512);
            g_has_bayern = 1;
        }
        sceIoClose(bfd);
    }
    if (blin) free(blin);
    sceKernelDcacheWritebackInvalidateAll();
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f), rlat = lat * (M_PI / 180.0f);
    *ox = r * cosf(rlat) * sinf(rlon);
    *oy = r * sinf(rlat);
    *oz = r * cosf(rlat) * cosf(rlon);
}

static float get_relief_r(float lon, float lat) {
    if (!g_cfg_relief) return 1.0f;
    float alps = expf(-((lon - 11.2f)*(lon - 11.2f)/22.0f + (lat - 46.6f)*(lat - 46.6f)/4.2f)) * 0.012f;
    float hima = expf(-((lon - 86.5f)*(lon - 86.5f)/130.0f + (lat - 32.5f)*(lat - 32.5f)/20.0f)) * 0.018f;
    float andes= expf(-((lon + 69.5f)*(lon + 69.5f)/28.0f + (lat + 21.0f)*(lat + 21.0f)/240.0f)) * 0.011f;
    return 1.0f + alps + hima + andes;
}

/* Wird NUR bei Aenderung des Sonnenstands oder Reliefs aufgerufen -> 0 CPU-Last beim Drehen/Zoomen! */
static void rebuild_globe_mesh(float sun_deg) {
    float srad = sun_deg * (M_PI / 180.0f);
    float sx = sinf(srad), sy = 0.22f, sz = cosf(srad);
    float slen = sqrtf(sx*sx + sy*sy + sz*sz);
    sx /= slen; sy /= slen; sz /= slen;
    float boost = (g_cfg_preset == 2) ? 1.15f : ((g_cfg_preset == 1) ? 1.05f : 1.0f);

    int idx = 0;
    for (int r = 0; r != S_ROWS; ++r) {
        float lat0 = 90.0f - (float)r * (180.0f / S_ROWS);
        float lat1 = 90.0f - (float)(r + 1) * (180.0f / S_ROWS);
        float v0 = (float)r / S_ROWS, v1 = (float)(r + 1) / S_ROWS;
        for (int c = 0; c != S_COLS; ++c) {
            float lon0 = -180.0f + (float)c * (360.0f / S_COLS);
            float lon1 = -180.0f + (float)(c + 1) * (360.0f / S_COLS);
            float u0 = (float)c / S_COLS, u1 = (float)(c + 1) / S_COLS;
            float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
            float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
            EarthVertex q[4];
            for (int k = 0; k != 4; ++k) {
                float nx, ny, nz, rad = get_relief_r(lons[k], lats[k]);
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                q[k].u = us[k]; q[k].v = vs[k];
                if (!g_cfg_sun) {
                    int b = (int)(242.0f * boost); if (b - 255 > 0) b = 255;
                    q[k].color = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)b << 8) | (uint32_t)b;
                } else {
                    float ndotl = nx * sx + ny * sy + nz * sz;
                    if (ndotl - 0.06f > 0.0f) {
                        float lit = (0.78f + 0.22f * ndotl) * boost; if (lit - 1.0f > 0.0f) lit = 1.0f;
                        uint8_t lv = (uint8_t)(lit * 255.0f);
                        q[k].color = 0xFF000000u | ((uint32_t)lv << 16) | ((uint32_t)lv << 8) | (uint32_t)lv;
                    } else if (ndotl + 0.15f > 0.0f) {
                        float t = (ndotl + 0.15f) / 0.21f;
                        uint8_t cr = (uint8_t)((118.0f + t * 110.0f) * boost);
                        uint8_t cg = (uint8_t)((105.0f + t * 105.0f) * boost);
                        uint8_t cb = (uint8_t)((115.0f + t * 95.0f) * boost);
                        q[k].color = 0xFF000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
                    } else {
                        q[k].color = 0xFF7A685Eu;
                    }
                }
            }
            g_globe_verts[idx]=q[0]; g_globe_verts[idx+1]=q[2]; g_globe_verts[idx+2]=q[1];
            g_globe_verts[idx+3]=q[1]; g_globe_verts[idx+4]=q[2]; g_globe_verts[idx+5]=q[3];
            idx += 6;
        }
    }

    float blon0 = 11.9531f, blon1 = 13.3594f, blat0 = 48.6909f, blat1 = 47.7541f;
    int bi = 0;
    for (int r = 0; r != 8; ++r) {
        float lat0 = blat0 + ((float)r / 8.0f) * (blat1 - blat0), lat1 = blat0 + ((float)(r + 1) / 8.0f) * (blat1 - blat0);
        float v0 = (float)r / 8.0f, v1 = (float)(r + 1) / 8.0f;
        for (int c = 0; c != 8; ++c) {
            float lon0 = blon0 + ((float)c / 8.0f) * (blon1 - blon0), lon1 = blon0 + ((float)(c + 1) / 8.0f) * (blon1 - blon0);
            float u0 = (float)c / 8.0f, u1 = (float)(c + 1) / 8.0f;
            float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
            float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
            EarthVertex q[4];
            for (int k = 0; k != 4; ++k) {
                float nx, ny, nz, rad = get_relief_r(lons[k], lats[k]) + 0.001f;
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                q[k].u = us[k]; q[k].v = vs[k]; q[k].color = g_cfg_sun ? 0xFFE8E4E0u : 0xFFFFFFFFu;
            }
            g_bayern_verts[bi]=q[0]; g_bayern_verts[bi+1]=q[2]; g_bayern_verts[bi+2]=q[1];
            g_bayern_verts[bi+3]=q[1]; g_bayern_verts[bi+4]=q[2]; g_bayern_verts[bi+5]=q[3];
            bi += 6;
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

static const uint8_t F8[96][8] = {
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

static uint16_t *g_fb16 = (uint16_t *)0x44000000;
static uint16_t rgb32_to_565(uint32_t c) {
    uint32_t r = c & 0xFF, g = (c >> 8) & 0xFF, b = (c >> 16) & 0xFF;
    return (uint16_t)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));
}
static void ui_rect(int x, int y, int w, int h, uint32_t col) {
    uint16_t c16 = rgb32_to_565(col);
    if (x + w - 480 > 0) w = 480 - x;
    if (y + h - 272 > 0) h = 272 - y;
    for (int py = y; py != y + h; ++py) {
        if (py >= 0) {
            uint16_t *row = g_fb16 + py * 512 + x;
            for (int px = 0; px != w; ++px) if (x + px >= 0) row[px] = c16;
        }
    }
}
static void ui_panel(int x, int y, int w, int h, uint32_t bg, uint32_t border) {
    ui_rect(x, y, w, h, border);
    ui_rect(x + 1, y + 1, w - 2, h - 2, bg);
}
static void ui_line(int x0, int y0, int x1, int y1, uint32_t col) {
    uint16_t c16 = rgb32_to_565(col);
    int dx = abs(x1 - x0), sx = (x1 - x0 > 0) ? 1 : -1, dy = -abs(y1 - y0), sy = (y1 - y0 > 0) ? 1 : -1, err = dx + dy;
    for (int st = 0; st != 500; ++st) {
        if (x0 >= 0 && 480 - x0 > 0 && y0 >= 0 && 272 - y0 > 0) g_fb16[y0 * 512 + x0] = c16;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 - dy >= 0) { err += dy; x0 += sx; }
        if (dx - e2 >= 0) { err += dx; y0 += sy; }
    }
}
static void ui_text(int x, int y, const char *s, uint32_t col) {
    uint16_t c16 = rgb32_to_565(col);
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c - 32 != 0 && !(c & 0xE0)) c = '?';
        const uint8_t *g = F8[c - 32];
        for (int r = 0; r != 8; ++r) {
            int py = y + r;
            if (py >= 0 && 272 - py > 0) {
                uint8_t bits = g[r];
                for (int ci = 0; ci != 8; ++ci) if ((bits >> ci) & 1) { int px = x + ci; if (px >= 0 && 480 - px > 0) g_fb16[py * 512 + px] = c16; }
            }
        }
        x += 7;
    }
}
static void draw_poly_3d(const float (*p)[2], int n, uint32_t col) {
    LineVertex *lv = (LineVertex *)sceGuGetMemory((size_t)n * sizeof(LineVertex));
    for (int i = 0; i != n; ++i) {
        lv[i].color = col;
        lonlat_to_xyz(p[i][0], p[i][1], 1.003f, &lv[i].x, &lv[i].y, &lv[i].z);
    }
    sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n, 0, lv);
}
static float calc_rtc_sun_deg(void) {
    ScePspDateTime t;
    if (sceRtcGetCurrentClock(&t, 0) == 0) {
        float h = (float)t.hour + ((float)t.minute / 60.0f);
        return (12.0f - h) * 15.0f;
    }
    return -22.0f;
}

int main(void) {
    scePowerSetClockFrequency(333, 333, 166);
    int thid = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);

    float sun_deg = calc_rtc_sun_deg();
    load_maps_fast();
    rebuild_globe_mesh(sun_deg);
    xml_scan_folder();
    xml_load_file(0);

    sceGuInit();
    sceGuStart(GU_DIRECT, g_gu_list);
    /* GU_PSM_5650 (16-Bit Color + 16-Bit Z) = halbierte EDRAM-Bandbreite -> 60 FPS fluessig! */
    sceGuDrawBuffer(GU_PSM_5650, (void *)0x0, 512);
    sceGuDispBuffer(480, 272, (void *)0x44000, 512);
    sceGuDepthBuffer((void *)0x88000, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    ScePspIMatrix4 dither = { { -4, 0, -3, 1 }, { 2, -2, 3, -1 }, { -3, 1, -4, 0 }, { 3, -1, 2, -2 } };
    sceGuSetDither(&dither);
    sceGuEnable(GU_DITHER);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CCW);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish(); sceGuSync(0, 0);
    sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);

    float cam_lon = 12.825f, cam_lat = 48.214f, cam_dist = 2.45f, tilt_deg = 0.0f;
    float tgt_lon = 12.825f, tgt_lat = 48.214f, tgt_dist = 2.45f;
    int fly_active = 0;

    /* Menue-Zustand: 0=Aus, 1=Kopfmenue-Leiste, 2=Grafik-Einstellungen, 3=Orte-FlyTo */
    int ui_mode = 0, top_tab = 0, sub_cur = 0, opt_cur = 0, place_cur = 0;
    void *fbp0 = (void *)0x0;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;

        /* Sanfte Fly-To-Animation */
        if (fly_active) {
            cam_lon  += (tgt_lon  - cam_lon)  * 0.14f;
            cam_lat  += (tgt_lat  - cam_lat)  * 0.14f;
            cam_dist += (tgt_dist - cam_dist) * 0.12f;
            if (fabsf(tgt_lon - cam_lon) + fabsf(tgt_lat - cam_lat) + fabsf(tgt_dist - cam_dist) - 0.004f < 0.0f) {
                cam_lon = tgt_lon; cam_lat = tgt_lat; cam_dist = tgt_dist; fly_active = 0;
            }
        }

        /* [SELECT] oeffnet/schliesst die Kopfmenueleiste oben */
        if (pr & PSP_CTRL_SELECT) { ui_mode = (ui_mode == 1) ? 0 : 1; sub_cur = 0; }
        /* [START] oeffnet direkt das grosse Grafik- & Darstellungs-Menue */
        if (pr & PSP_CTRL_START)  { ui_mode = (ui_mode == 2) ? 0 : 2; opt_cur = 0; }

        int tx_pos[5] = { 6, 52, 114, 156, 204 };
        if (ui_mode == 1) {
            if (pr & PSP_CTRL_LEFT)  { top_tab = (top_tab + 4) % 5; sub_cur = 0; }
            if (pr & PSP_CTRL_RIGHT) { top_tab = (top_tab + 1) % 5; sub_cur = 0; }
            if (pr & PSP_CTRL_UP)    sub_cur = (sub_cur + 3) % 4;
            if (pr & PSP_CTRL_DOWN)  sub_cur = (sub_cur + 1) % 4;
            if (pr & PSP_CTRL_CIRCLE) ui_mode = 0;
            if (pr & PSP_CTRL_CROSS) {
                if (top_tab == 0) {
                    if (sub_cur == 0) { tgt_lon = 12.825f; tgt_lat = 48.214f; tgt_dist = 1.08f; fly_active = 1; }
                    else if (sub_cur == 1) { tgt_lon = 11.0f; tgt_lat = 48.5f; tgt_dist = 2.45f; fly_active = 1; }
                    else if (sub_cur == 2) xml_load_file(g_xml_doc.cur_file + 1);
                    else if (sub_cur == 3) g_exit = 1;
                    ui_mode = 0;
                } else if (top_tab == 1) {
                    if (sub_cur == 0) g_cfg_sidebar ^= 1;
                    else if (sub_cur == 1) g_cfg_labels ^= 1;
                    else if (sub_cur == 2) g_cfg_borders ^= 1;
                    else if (sub_cur == 3) g_cfg_grid ^= 1;
                } else if (top_tab == 2) {
                    ui_mode = 3; place_cur = 0;
                } else if (top_tab == 3) {
                    if (sub_cur == 0) { g_flight_sim ^= 1; if (g_flight_sim) { tilt_deg = 48.0f; cam_dist = 1.09f; } else tilt_deg = 0.0f; }
                    else if (sub_cur == 1) { g_cfg_sun ^= 1; rebuild_globe_mesh(sun_deg); }
                    else if (sub_cur == 2) { g_cfg_relief ^= 1; rebuild_globe_mesh(sun_deg); }
                    else if (sub_cur == 3) { g_cfg_atmo ^= 1; }
                    ui_mode = 0;
                } else if (top_tab == 4) {
                    ui_mode = 2; opt_cur = 0;
                }
            }
        } else if (ui_mode == 2) {
            /* Grosses Grafik- & Darstellungs-Einstellungsmenue (10 Optionen) */
            if (pr & PSP_CTRL_UP)   opt_cur = (opt_cur + 9) % 10;
            if (pr & PSP_CTRL_DOWN) opt_cur = (opt_cur + 1) % 10;
            if (pr & PSP_CTRL_CIRCLE) ui_mode = 0;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (opt_cur == 0)      { g_cfg_preset = (g_cfg_preset + 1) % 3; rebuild_globe_mesh(sun_deg); }
                else if (opt_cur == 1) { g_cfg_sun ^= 1; rebuild_globe_mesh(sun_deg); }
                else if (opt_cur == 2) { g_cfg_rtc ^= 1; if (g_cfg_rtc) { sun_deg = calc_rtc_sun_deg(); rebuild_globe_mesh(sun_deg); } }
                else if (opt_cur == 3) { g_cfg_relief ^= 1; rebuild_globe_mesh(sun_deg); }
                else if (opt_cur == 4) g_cfg_atmo ^= 1;
                else if (opt_cur == 5) g_cfg_labels ^= 1;
                else if (opt_cur == 6) g_cfg_borders ^= 1;
                else if (opt_cur == 7) g_cfg_grid ^= 1;
                else if (opt_cur == 8) g_cfg_dms ^= 1;
                else if (opt_cur == 9) g_cfg_sidebar ^= 1;
            }
        } else if (ui_mode == 3) {
            if (pr & PSP_CTRL_UP)   place_cur = (place_cur + PLACE_COUNT - 1) % PLACE_COUNT;
            if (pr & PSP_CTRL_DOWN) place_cur = (place_cur + 1) % PLACE_COUNT;
            if (pr & PSP_CTRL_CIRCLE) ui_mode = 0;
            if (pr & PSP_CTRL_CROSS) {
                tgt_lat = G_PLACES[place_cur].lat; tgt_lon = G_PLACES[place_cur].lon; tgt_dist = G_PLACES[place_cur].dist;
                fly_active = 1; ui_mode = 0;
            }
        } else {
            /* Fluessige 60-FPS Globus-Steuerung (Analog-Stick + Steuerkreuz + X/O Zoom + L-Tilt/Sonne) */
            float spd = (cam_dist - 1.0002f) * 1.35f;
            if (0.0008f - spd > 0.0f) spd = 0.0008f;
            int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;

            if (g_flight_sim) {
                cam_lat += 0.025f;
                if (abs(ax) - 22 > 0) cam_lon += ((float)ax / 128.0f) * 0.045f;
                if (abs(ay) - 22 > 0) { tilt_deg -= ((float)ay / 128.0f) * 0.8f; if (12.0f - tilt_deg > 0.0f) tilt_deg = 12.0f; if (tilt_deg - 64.0f > 0.0f) tilt_deg = 64.0f; }
            } else if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.4f; if (tilt_deg - 64.0f > 0.0f) tilt_deg = 64.0f; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.4f; if (0.0f - tilt_deg > 0.0f) tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { g_cfg_rtc = 0; sun_deg -= 3.5f; rebuild_globe_mesh(sun_deg); }
                if (pad.Buttons & PSP_CTRL_RIGHT) { g_cfg_rtc = 0; sun_deg += 3.5f; rebuild_globe_mesh(sun_deg); }
            } else {
                if (abs(ax) - 24 > 0) { fly_active = 0; cam_lon += ((float)ax / 128.0f) * spd * 1.8f; }
                if (abs(ay) - 24 > 0) { fly_active = 0; cam_lat -= ((float)ay / 128.0f) * spd * 1.8f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { fly_active = 0; cam_lon -= spd; }
                if (pad.Buttons & PSP_CTRL_RIGHT) { fly_active = 0; cam_lon += spd; }
                if (pad.Buttons & PSP_CTRL_UP)    { fly_active = 0; cam_lat += spd; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { fly_active = 0; cam_lat -= spd; }
            }
            if (cam_lat - 85.0f > 0.0f) cam_lat = 85.0f;
            if (-85.0f - cam_lat > 0.0f) cam_lat = -85.0f;
            if (cam_lon - 180.0f > 0.0f) cam_lon -= 360.0f;
            if (-180.0f - cam_lon > 0.0f) cam_lon += 360.0f;

            if (pad.Buttons & PSP_CTRL_CROSS)  { fly_active = 0; cam_dist -= 0.045f * (cam_dist - 1.0002f); if (1.0006f - cam_dist > 0.0f) cam_dist = 1.0006f; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { fly_active = 0; cam_dist += 0.045f * (cam_dist - 1.0002f); if (cam_dist - 4.20f > 0.0f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_TRIANGLE) { ui_mode = 3; place_cur = 0; }
            if (pr & PSP_CTRL_RTRIGGER) { g_cfg_sidebar ^= 1; }
        }

        sceGuStart(GU_DIRECT, g_gu_list);
        sceGuClearColor(0xFF0A0604); sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        int vp_x = g_cfg_sidebar ? 124 : 0;
        int vp_w = g_cfg_sidebar ? 356 : 480;
        int vp_y = (ui_mode == 1) ? 16 : 0;
        int vp_h = (ui_mode == 1) ? 240 : 256;
        sceGuViewport(2048 - 240 + vp_x + (vp_w / 2), 2048 - 136 + vp_y + (vp_h / 2), vp_w, vp_h);
        sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
        sceGumPerspective(46.0f, (float)vp_w / (float)vp_h, 0.0004f, 25.0f);
        sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
        ScePspFVector3 eye = { 0.0f, 0.0f, cam_dist }, at = { 0.0f, 0.0f, 0.0f }, up = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &at, &up);
        sceGumRotateX(-tilt_deg * (M_PI / 180.0f));
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        sceGumRotateX(cam_lat * (M_PI / 180.0f));
        sceGumRotateY(-cam_lon * (M_PI / 180.0f));

        LineVertex *stars = (LineVertex *)sceGuGetMemory(240 * sizeof(LineVertex));
        for (int st = 0; st != 240; ++st) {
            float slon = (float)((st * 73) % 360) - 180.0f;
            float slat = (float)((st * 41) % 180) - 90.0f;
            stars[st].color = !(st & 1) ? 0xFFAAC4E8 : 0xFFFFFFFF;
            lonlat_to_xyz(slon, slat, 10.5f, &stars[st].x, &stars[st].y, &stars[st].z);
        }
        sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 240, 0, stars);

        if (g_cfg_atmo) {
            sceGuEnable(GU_BLEND);
            sceGumPushMatrix(); sceGumLoadIdentity();
            float rim_r = 1.0f / cosf(asinf(1.0f / cam_dist));
            if (rim_r - 1.04f > 0.0f) rim_r = 1.04f;
            LineVertex *halo = (LineVertex *)sceGuGetMemory(130 * sizeof(LineVertex));
            for (int k = 0; k != 65; ++k) {
                float ang = ((float)k / 64.0f) * 2.0f * M_PI;
                float ca = cosf(ang), sa = sinf(ang);
                halo[k*2].color   = 0xBBFFAE44; halo[k*2].x   = (rim_r * 0.985f) * ca; halo[k*2].y   = (rim_r * 0.985f) * sa; halo[k*2].z   = -0.02f;
                halo[k*2+1].color = 0x00FF5508; halo[k*2+1].x = (rim_r * 1.065f) * ca; halo[k*2+1].y = (rim_r * 1.065f) * sa; halo[k*2+1].z = -0.02f;
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 130, 0, halo);
            sceGumPopMatrix();
            sceGuDisable(GU_BLEND);
        }

        if (g_tex_m0) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_5650, 2, 0, 1);
            sceGuTexImage(0, 512, 256, 512, g_tex_m0);
            sceGuTexImage(1, 256, 128, 256, g_tex_m1);
            sceGuTexImage(2, 128, 64,  128, g_tex_m2);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
            sceGuTexFilter(GU_LINEAR_MIPMAP_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, S_VCOUNT, 0, g_globe_verts);

            if (g_has_bayern && g_bayern_m0 && 1.65f - cam_dist > 0.0f) {
                sceGuDepthMask(GU_TRUE);
                sceGuTexMode(GU_PSM_5650, 0, 0, 1);
                sceGuTexImage(0, 512, 512, 512, g_bayern_m0);
                sceGuTexFilter(GU_LINEAR, GU_LINEAR);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 8 * 8 * 6, 0, g_bayern_verts);
                sceGuDepthMask(GU_FALSE);
            }
            sceGuDisable(GU_TEXTURE_2D);
        }

        if (g_cfg_borders) { draw_poly_3d(B_DE, 10, 0xFF00E5FF); draw_poly_3d(B_ALPS, 6, 0xFF00E5FF); }

        if (g_cfg_grid) {
            for (int gl = -60; gl != 90; gl += 30) {
                LineVertex *gv = (LineVertex *)sceGuGetMemory(37 * sizeof(LineVertex));
                for (int i = 0; i != 37; ++i) {
                    gv[i].color = 0x5588AACC;
                    lonlat_to_xyz(-180.0f + (float)i * 10.0f, (float)gl, 1.003f, &gv[i].x, &gv[i].y, &gv[i].z);
                }
                sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 37, 0, gv);
            }
        }
        sceGuFinish(); sceGuSync(0, 0);

        g_fb16 = (uint16_t *)(0x44000000u + (uint32_t)fbp0);

        if (g_cfg_labels) {
            for (int i = 0; i != PLACE_COUNT; ++i) {
                if (cam_dist - (G_PLACES[i].dist + 0.55f) > 0.0f && i != 0 && i != 6) continue;
                float rlo = (G_PLACES[i].lon - cam_lon) * (M_PI / 180.0f);
                float rla = G_PLACES[i].lat * (M_PI / 180.0f), cla = cam_lat * (M_PI / 180.0f);
                float x1 = cosf(rla) * sinf(rlo);
                float y1 = sinf(rla) * cosf(cla) - cosf(rla) * cosf(rlo) * sinf(cla);
                float z1 = sinf(rla) * sinf(cla) + cosf(rla) * cosf(rlo) * cosf(cla);
                if (z1 - 0.15f > 0.0f) {
                    float tr = tilt_deg * (M_PI / 180.0f);
                    float y2 = y1 * cosf(tr) + z1 * sinf(tr);
                    float z2 = cam_dist - (-y1 * sinf(tr) + z1 * cosf(tr));
                    if (z2 - 0.02f > 0.0f) {
                        float f = 1.0f / tanf(23.0f * (M_PI / 180.0f));
                        float asp = (float)vp_w / (float)vp_h;
                        int sx2 = vp_x + (vp_w / 2) + (int)((x1 * f / (asp * z2)) * (vp_w * 0.5f));
                        int sy2 = vp_y + (vp_h / 2) - (int)((y2 * f / z2) * (vp_h * 0.5f));
                        if (sx2 - vp_x > 0 && 468 - sx2 > 0 && sy2 - (vp_y + 2) > 0 && 248 - sy2 > 0) {
                            ui_rect(sx2 - 1, sy2 - 1, 3, 3, 0xFF00FFFF);
                            ui_text(sx2 + 4, sy2 - 3, G_PLACES[i].name, 0xFFFFFFFF);
                        }
                    }
                }
            }
        }

        if (ui_mode == 1) {
            ui_rect(0, 0, 480, 16, 0xFFE6E6E6);
            const char *tabs[5] = { "Datei", "Ansicht", "Orte", "Tools", "Einstellungen" };
            
            for (int t = 0; t != 5; ++t) {
                if (top_tab == t) ui_rect(tx_pos[t] - 3, 1, (int)strlen(tabs[t]) * 7 + 6, 14, 0xFF3366AA);
                ui_text(tx_pos[t], 4, tabs[t], (top_tab == t) ? 0xFFFFFFFF : 0xFF1A1A1A);
            }
            ui_text(312, 4, "[SEL]Schliessen", 0xFF1B4B8A);
        }

        if (ui_mode == 1) {
            int dx = tx_pos[top_tab] - 3;
            if (dx - 310 > 0) dx = 310;
            ui_panel(dx, 16, 166, 62, 0xFFF8F8F8, 0xFF3366AA);
            const char *items[5][4] = {
                { "Zu Haiming fliegen", "Weltansicht Reset", "Naechste KML/XML", "Beenden" },
                { "Seitenleiste An/Aus", "3D-Ortsnamen An/Aus", "Laendergrenzen An/Aus", "Gradnetz An/Aus" },
                { "Orte-Liste oeffnen...", "Haiming (Home)", "Burg Burghausen", "Alpen / Watzmann" },
                { "Flugsimulator An/Aus", "Tag/Nacht Sonne", "3D-Gebirgs-Relief", "Atmosphaeren-Halo" },
                { "Grafik-Einstellungen..", "Preset wechseln", "RTC-Sonne aktualis.", "Standard herstellen" }
            };
            for (int r = 0; r != 4; ++r) {
                int ry = 20 + r * 14;
                if (r == sub_cur) ui_rect(dx + 2, ry - 1, 162, 12, 0xFFCFE4FF);
                ui_text(dx + 6, ry, items[top_tab][r], (r == sub_cur) ? 0xFF003388 : 0xFF111111);
            }
        }

        if (g_cfg_sidebar) {
            ui_panel(0, vp_y, 124, vp_h, 0xFFF4F4F4, 0xFF999999);
            ui_rect(1, 17, 122, 13, 0xFFD8E4F4); ui_text(5, 20, "Schnellziele [Tri]", 0xFF1B4B8A);
            for (int i = 0; i != 6; ++i) {
                char sn[18]; strncpy(sn, G_PLACES[i].name, 16); sn[16] = 0;
                ui_text(6, 35 + i * 13, sn, 0xFF222222);
            }
            ui_rect(1, 120, 122, 13, 0xFFD8E4F4); ui_text(5, 123, "Steuerung", 0xFF1B4B8A);
            ui_text(5, 138, "[Stick] Drehen", 0xFF333333);
            ui_text(5, 150, "[X / O] Zoom +/-", 0xFF333333);
            ui_text(5, 162, "[L+H/R] 3D-Neigung", 0xFF333333);
            ui_text(5, 174, "[L+L/R] Sonne", 0xFF333333);
            ui_text(5, 186, "[R]     Leiste aus", 0xFF333333);
        }

        if (ui_mode == 2) {
            ui_panel(38, 22, 404, 226, 0xFFF2F4F8, 0xFF3366AA);
            ui_rect(39, 23, 402, 14, 0xFF3366AA);
            ui_text(46, 26, "Google Earth Pro - Grafik & Darstellung (10 Optionen)", 0xFFFFFFFF);
            const char *pnames[3] = { "60 FPS Performance", "Photoreal HD (1.05x)", "Vivid Pro (1.15x)" };
            char o0[58]; snprintf(o0, sizeof(o0), "1. Grafik-Preset:        [ %s ]", pnames[g_cfg_preset]);
            const char *opts[10] = {
                o0,
                g_cfg_sun     ? "2. Tag/Nacht-Sonne:      [ AKTIV (Terminator) ]" : "2. Tag/Nacht-Sonne:      [ AUS ]",
                g_cfg_rtc     ? "3. Sonnenstand-Quelle:   [ PSP-Systemuhr (RTC) ]" : "3. Sonnenstand-Quelle:   [ Manuell (L+Links/Rechts) ]",
                g_cfg_relief  ? "4. 3D-Gebirgs-Relief:    [ AKTIV (Alpen/Himalaya) ]" : "4. 3D-Gebirgs-Relief:    [ AUS ]",
                g_cfg_atmo    ? "5. Atmosphaeren-Halo:    [ AKTIV (Blauer Lichtsaum) ]" : "5. Atmosphaeren-Halo:    [ AUS ]",
                g_cfg_labels  ? "6. 3D-Orts- & Gipfel:    [ AKTIV ]" : "6. 3D-Orts- & Gipfel:    [ AUS ]",
                g_cfg_borders ? "7. Laendergrenzen:       [ AKTIV (Gelb) ]" : "7. Laendergrenzen:       [ AUS ]",
                g_cfg_grid    ? "8. Koordinaten-Gradnetz: [ AKTIV ]" : "8. Koordinaten-Gradnetz: [ AUS ]",
                g_cfg_dms     ? "9. Koordinaten-Format:   [ Grad, Minuten, Sekunden ]" : "9. Koordinaten-Format:   [ Dezimalgrad ]",
                g_cfg_sidebar ? "10. Seitenleiste links:  [ Eingeblendet ]" : "10. Seitenleiste links:  [ Ausgeblendet (Vollbild) ]"
            };
            for (int i = 0; i != 10; ++i) {
                int oy = 42 + i * 18;
                if (i == opt_cur) ui_rect(44, oy - 2, 392, 13, 0xFFCFE4FF);
                ui_text(50, oy, opts[i], (i == opt_cur) ? 0xFF003388 : 0xFF111111);
            }
            ui_text(46, 230, "[Hoch/Runter] Waehlen   [X / Links / Rechts] Aendern   [START/O] Ok", 0xFF444444);
        }

        if (ui_mode == 3) {
            ui_panel(68, 28, 344, 212, 0xFFF4F6FA, 0xFF3366AA);
            ui_rect(69, 29, 342, 14, 0xFF3366AA);
            ui_text(76, 32, "Google Earth - Reiseziel anfliegen (Fly-To)", 0xFFFFFFFF);
            for (int i = 0; i != PLACE_COUNT; ++i) {
                int py = 48 + i * 16;
                if (i == place_cur) ui_rect(74, py - 2, 332, 13, 0xFFCFE4FF);
                char line[56]; snprintf(line, sizeof(line), "%-24s  %.2fN %.2fE", G_PLACES[i].name, G_PLACES[i].lat, G_PLACES[i].lon);
                ui_text(78, py, line, (i == place_cur) ? 0xFF003388 : 0xFF111111);
            }
            ui_text(76, 222, "[Hoch/Runter] Ziel   [X] Hinfliegen   [O] Zurueck", 0xFF444444);
        }

        ui_rect(0, 256, 480, 16, 0xFF14100C);
        float sight_km = (cam_dist - 1.0f) * 6371.0f;
        char sbar[72];
        if (g_cfg_dms) {
            int lad = (int)fabsf(cam_lat), lam = (int)((fabsf(cam_lat) - lad) * 60.0f);
            float las = ((fabsf(cam_lat) - lad) * 60.0f - lam) * 60.0f;
            int lod = (int)fabsf(cam_lon), lom = (int)((fabsf(cam_lon) - lod) * 60.0f);
            float los = ((fabsf(cam_lon) - lod) * 60.0f - lom) * 60.0f;
            snprintf(sbar, sizeof(sbar), "%d deg %02d'%04.1f\"%c %d deg %02d'%04.1f\"%c | Sicht %.1fkm | [Tri]Orte",
                     lad, lam, las, cam_lat >= 0 ? 'N' : 'S', lod, lom, los, cam_lon >= 0 ? 'O' : 'W', sight_km);
        } else {
            snprintf(sbar, sizeof(sbar), "%.4fN %.4fE | Sichthoehe %.1f km | [Tri] Orte [START] Grafik", cam_lat, cam_lon, sight_km);
        }
        ui_text(6, 260, sbar, 0xFFDDDDDD);

        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
    }
    if (g_tex_m0) free(g_tex_m0);
    if (g_tex_m1) free(g_tex_m1);
    if (g_tex_m2) free(g_tex_m2);
    if (g_bayern_m0) free(g_bayern_m0);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
