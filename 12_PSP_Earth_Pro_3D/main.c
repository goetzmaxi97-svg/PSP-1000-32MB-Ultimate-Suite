#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <psprtc.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputility.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 4, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
static uint32_t *g_earth_tex = NULL;

typedef struct { float u, v; uint32_t color; float x, y, z; } TexLitVertex;
typedef struct { uint32_t color; float x, y, z; } ColorVertex;

#define SPHERE_COLS 48
#define SPHERE_ROWS 24
static TexLitVertex __attribute__((aligned(16))) g_sphere_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static int g_sphere_vcount = 0;

#define STAR_COUNT 260
static ColorVertex __attribute__((aligned(16))) g_stars[STAR_COUNT];

static void init_stars(void) {
    srand(2026);
    for (int i = 0; i < STAR_COUNT; ++i) {
        float th = ((float)(rand() & 1023) / 1024.0f) * 2.0f * M_PI;
        float ph = (((float)(rand() & 1023) / 1024.0f) - 0.5f) * M_PI;
        float r = 9.5f;
        uint8_t b = (uint8_t)(130 + (rand() & 125));
        g_stars[i].color = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)b << 8) | (uint32_t)b;
        g_stars[i].x = r * cosf(ph) * sinf(th);
        g_stars[i].y = r * sinf(ph);
        g_stars[i].z = r * cosf(ph) * cosf(th);
    }
}

static int pt_in_poly(float lon, float lat, const float (*p)[2], int n) {
    int inside = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        if (((p[i][1] > lat) != (p[j][1] > lat)) &&
            (lon < (p[j][0] - p[i][0]) * (lat - p[i][1]) / (p[j][1] - p[i][1] + 1e-6f) + p[i][0]))
            inside = !inside;
    }
    return inside;
}

static const float P_EU[][2] = { {-9,36},{-9,43},{-4,48},{2,51},{9,54},{10,58},{18,60},{28,70},{42,66},{45,45},{29,41},{24,38},{15,38},{12,44},{5,43} };
static const float P_AF[][2] = { {-17,15},{-5,35},{10,37},{32,31},{43,12},{51,12},{40,-10},{35,-25},{20,-35},{12,-18},{9,4},{-8,5} };
static const float P_NA[][2] = { {-168,65},{-130,55},{-124,40},{-110,23},{-85,10},{-80,25},{-75,40},{-55,50},{-80,68},{-140,70} };
static const float P_SA[][2] = { {-80,10},{-60,5},{-35,-8},{-40,-23},{-58,-38},{-68,-55},{-75,-45},{-71,-18},{-81,-4} };
static const float P_AS[][2] = { {28,42},{45,45},{60,68},{105,75},{170,66},{142,50},{130,35},{120,23},{105,10},{98,16},{80,8},{72,21},{55,25},{35,32} };
static const float P_AU[][2] = { {114,-22},{130,-12},{145,-15},{153,-28},{146,-38},{130,-32},{115,-34} };

static void build_satellite_texture(void) {
    if (!g_earth_tex) g_earth_tex = (uint32_t *)memalign(16, 512 * 256 * 4);
    if (!g_earth_tex) return;
    for (int y = 0; y < 256; ++y) {
        float lat = 90.0f - ((float)y / 255.0f) * 180.0f;
        for (int x = 0; x < 512; ++x) {
            float lon = -180.0f + ((float)x / 511.0f) * 360.0f;
            int land = pt_in_poly(lon, lat, P_EU, 15) || pt_in_poly(lon, lat, P_AF, 12) ||
                       pt_in_poly(lon, lat, P_NA, 10) || pt_in_poly(lon, lat, P_SA, 9)  ||
                       pt_in_poly(lon, lat, P_AS, 14) || pt_in_poly(lon, lat, P_AU, 7);
            float elev = sinf(lon * 0.18f) * cosf(lat * 0.22f) + sinf(lon * 0.55f + lat * 0.45f) * 0.5f;
            uint8_t r, g, b;
            if (fabsf(lat) > 74.0f) { r = 235; g = 242; b = 250; }
            else if (land) {
                if (fabsf(lat) < 26.0f && lon > -15.0f && lon < 55.0f) {
                    r = (uint8_t)(195 + elev * 20); g = (uint8_t)(158 + elev * 16); b = (uint8_t)(95 + elev * 12);
                } else if (elev > 0.75f) { r = 215; g = 215; b = 220; }
                else { r = (uint8_t)(48 + elev * 24); g = (uint8_t)(118 + elev * 34); b = (uint8_t)(46 + elev * 16); }
            } else {
                float shelf = (elev > 0.35f) ? 35.0f : 0.0f;
                r = (uint8_t)(14 + shelf * 0.5f); g = (uint8_t)(52 + shelf + elev * 12); b = (uint8_t)(128 + shelf + elev * 22);
            }
            if ((x % 42 == 0) || (y % 42 == 0)) { r = (r * 3 + 90) / 4; g = (g * 3 + 120) / 4; b = (b * 3 + 150) / 4; }
            g_earth_tex[y * 512 + x] = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f), rlat = lat * (M_PI / 180.0f);
    *ox = r * cosf(rlat) * sinf(rlon);
    *oy = r * sinf(rlat);
    *oz = r * cosf(rlat) * cosf(rlon);
}

static void build_globe_mesh(float sun_angle_deg) {
    g_sphere_vcount = 0;
    float srad = sun_angle_deg * (M_PI / 180.0f);
    float sx = sinf(srad), sy = 0.25f, sz = cosf(srad);
    float slen = sqrtf(sx*sx + sy*sy + sz*sz);
    sx /= slen; sy /= slen; sz /= slen;

    for (int r = 0; r < SPHERE_ROWS; ++r) {
        float lat0 = 90.0f - (float)r * (180.0f / SPHERE_ROWS);
        float lat1 = 90.0f - (float)(r + 1) * (180.0f / SPHERE_ROWS);
        float v0 = (float)r / SPHERE_ROWS, v1 = (float)(r + 1) / SPHERE_ROWS;
        for (int c = 0; c < SPHERE_COLS; ++c) {
            float lon0 = -180.0f + (float)c * (360.0f / SPHERE_COLS);
            float lon1 = -180.0f + (float)(c + 1) * (360.0f / SPHERE_COLS);
            float u0 = (float)c / SPHERE_COLS, u1 = (float)(c + 1) / SPHERE_COLS;
            float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
            float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
            TexLitVertex q[4];
            for (int k = 0; k < 4; ++k) {
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &q[k].x, &q[k].y, &q[k].z);
                q[k].u = us[k]; q[k].v = vs[k];
                float ndotl = q[k].x * sx + q[k].y * sy + q[k].z * sz;
                float lit = (ndotl > 0.0f) ? (0.32f + 0.68f * ndotl) : 0.26f;
                uint8_t lv = (uint8_t)(lit * 255.0f);
                q[k].color = 0xFF000000u | ((uint32_t)lv << 16) | ((uint32_t)lv << 8) | (uint32_t)lv;
            }
            g_sphere_verts[g_sphere_vcount++] = q[0]; g_sphere_verts[g_sphere_vcount++] = q[2]; g_sphere_verts[g_sphere_vcount++] = q[1];
            g_sphere_verts[g_sphere_vcount++] = q[1]; g_sphere_verts[g_sphere_vcount++] = q[2]; g_sphere_verts[g_sphere_vcount++] = q[3];
        }
    }
}
