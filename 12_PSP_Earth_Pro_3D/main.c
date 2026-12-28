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
                float lit = (ndotl > 0.0f) ? (0.34f + 0.66f * ndotl) : 0.28f;
                uint8_t lv = (uint8_t)(lit * 255.0f);
                q[k].color = 0xFF000000u | ((uint32_t)lv << 16) | ((uint32_t)lv << 8) | (uint32_t)lv;
            }
            g_sphere_verts[g_sphere_vcount++] = q[0]; g_sphere_verts[g_sphere_vcount++] = q[2]; g_sphere_verts[g_sphere_vcount++] = q[1];
            g_sphere_verts[g_sphere_vcount++] = q[1]; g_sphere_verts[g_sphere_vcount++] = q[2]; g_sphere_verts[g_sphere_vcount++] = q[3];
        }
    }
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

static uint32_t *g_hud_fb = (uint32_t *)0x44000000;
static void hud_rect(int x, int y, int w, int h, uint32_t col) {
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x; if (y + h > 272) h = 272 - y;
    for (int py = y; py < y + h; ++py) {
        uint32_t *row = g_hud_fb + py * 512 + x;
        for (int px = 0; px < w; ++px) row[px] = col;
    }
}
static void hud_line(int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int st = 0; st < 500; ++st) {
        if (x0 >= 6 && x0 < 342 && y0 >= 30 && y0 < 248) g_hud_fb[y0 * 512 + x0] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void hud_text(int x, int y, const char *s, uint32_t col) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const uint8_t *g = F8[c - 32];
        for (int r = 0; r < 8; ++r) {
            int py = y + r; if (py < 0 || py >= 272) continue;
            uint8_t bits = g[r];
            for (int ci = 0; ci < 8; ++ci)
                if ((bits >> ci) & 1) { int px = x + ci; if (px >= 0 && px < 480) g_hud_fb[py * 512 + px] = col; }
        }
        x += 7;
    }
}
static float haversine_km(float lon1, float lat1, float lon2, float lat2) {
    float r = M_PI / 180.0f, dlat = (lat2 - lat1) * r, dlon = (lon2 - lon1) * r;
    float a = sinf(dlat*0.5f)*sinf(dlat*0.5f) + cosf(lat1*r)*cosf(lat2*r)*sinf(dlon*0.5f)*sinf(dlon*0.5f);
    return 6371.0f * 2.0f * atan2f(sqrtf(a), sqrtf(1.0f - a));
}

int main(void) {
    scePowerSetClockFrequency(333, 333, 166);
    int thid = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);

    float sun_deg = 25.0f;
    ScePspDateTime dt;
    if (sceRtcGetCurrentClockLocalTime(&dt) >= 0) sun_deg = (12.0f - ((float)dt.hour + (float)dt.minutes / 60.0f)) * 15.0f;

    build_satellite_texture();
    build_globe_mesh(sun_deg);
    xml_scan_folder();
    xml_load_file(0);

    sceGuInit();
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0x0, 512);
    sceGuDispBuffer(480, 272, (void *)0x88000, 512);
    sceGuDepthBuffer((void *)0x110000, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CCW);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    float cam_lon = 12.78f, cam_lat = 48.20f, cam_dist = 2.65f, tilt_deg = 0.0f;
    int view_2d = 0, ruler_on = 0, auto_spin = 0, pm_jump = 0;
    float ruler_lon = 12.78f, ruler_lat = 48.20f;
    void *fbp0 = (void *)0x0;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        float spd = (cam_dist - 1.05f) * 0.9f; if (spd < 0.05f) spd = 0.05f;
        int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;

        if (pad.Buttons & PSP_CTRL_LTRIGGER) {
            if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.2f; if (tilt_deg > 52.0f) tilt_deg = 52.0f; }
            if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.2f; if (tilt_deg < 0.0f) tilt_deg = 0.0f; }
            if (pad.Buttons & PSP_CTRL_LEFT)  { sun_deg -= 3.0f; build_globe_mesh(sun_deg); }
            if (pad.Buttons & PSP_CTRL_RIGHT) { sun_deg += 3.0f; build_globe_mesh(sun_deg); }
            if (pr & PSP_CTRL_TRIANGLE) auto_spin ^= 1;
        } else {
            if (abs(ax) > 28) cam_lon += ((float)ax / 128.0f) * spd * 1.6f;
            if (abs(ay) > 28) cam_lat -= ((float)ay / 128.0f) * spd * 1.6f;
            if (pad.Buttons & PSP_CTRL_LEFT)  cam_lon -= spd;
            if (pad.Buttons & PSP_CTRL_RIGHT) cam_lon += spd;
            if (pad.Buttons & PSP_CTRL_UP)    cam_lat += spd;
            if (pad.Buttons & PSP_CTRL_DOWN)  cam_lat -= spd;
            if (pr & PSP_CTRL_TRIANGLE) view_2d ^= 1;
        }
        if (auto_spin) cam_lon += 0.35f;
        if (cam_lat > 85.0f) cam_lat = 85.0f; if (cam_lat < -85.0f) cam_lat = -85.0f;
        if (cam_lon > 180.0f) cam_lon -= 360.0f; if (cam_lon < -180.0f) cam_lon += 360.0f;

        if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.025f * (cam_dist - 1.05f); if (cam_dist < 1.12f) cam_dist = 1.12f; }
        if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.025f * (cam_dist - 1.05f); if (cam_dist > 4.20f) cam_dist = 4.20f; }
        if (pr & PSP_CTRL_SQUARE) xml_load_file(g_xml_doc.cur_file + 1);
        if (pr & PSP_CTRL_RTRIGGER && g_xml_doc.pm_count > 0) {
            pm_jump = (pm_jump + 1) % g_xml_doc.pm_count;
            cam_lon = g_xml_doc.pms[pm_jump].lon; cam_lat = g_xml_doc.pms[pm_jump].lat;
        }
        if (pr & PSP_CTRL_SELECT) { ruler_on ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }

        sceGuStart(GU_DIRECT, g_gu_list);
        sceGuClearColor(0xFF0A0604); sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        if (!view_2d) {
            sceGuViewport(2048 - 68, 2048 + 4, 340, 224);
            sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
            sceGumPerspective(46.0f, 340.0f / 224.0f, 0.05f, 25.0f);
            sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
            ScePspFVector3 eye = { 0.0f, 0.0f, cam_dist }, at = { 0.0f, 0.0f, 0.0f }, up = { 0.0f, 1.0f, 0.0f };
            sceGumLookAt(&eye, &at, &up);
            sceGumRotateX(-tilt_deg * (M_PI / 180.0f));
            sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
            sceGumRotateX(cam_lat * (M_PI / 180.0f));
            sceGumRotateY(-cam_lon * (M_PI / 180.0f));

            if (g_earth_tex) {
                sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_8888, 0, 0, 0);
                sceGuTexImage(0, 512, 256, 512, g_earth_tex);
                sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_sphere_verts);
                sceGuDisable(GU_TEXTURE_2D);
            }

            ColorVertex *iss_orb = (ColorVertex *)sceGuGetMemory(73 * sizeof(ColorVertex));
            float iss_t = (float)(sceKernelGetSystemTimeLow() / 1000000U) * 0.065f;
            for (int k = 0; k <= 72; ++k) {
                float a = ((float)k / 72.0f) * 2.0f * M_PI;
                iss_orb[k].color = 0xFF00D8FF;
                lonlat_to_xyz((a * 180.0f / M_PI) - 180.0f, 51.6f * sinf(a + iss_t), 1.064f, &iss_orb[k].x, &iss_orb[k].y, &iss_orb[k].z);
            }
            sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 73, 0, iss_orb);

            for (int s = 0; s < g_xml_doc.shape_count; ++s) {
                XmlShape *sh = &g_xml_doc.shapes[s];
                ColorVertex *lv = (ColorVertex *)sceGuGetMemory(sh->num_pts * sizeof(ColorVertex));
                for (int i = 0; i < sh->num_pts; ++i) {
                    lv[i].color = sh->color;
                    lonlat_to_xyz(sh->pts[i].x, sh->pts[i].y, 1.006f + (sh->pts[i].z / 150000.0f), &lv[i].x, &lv[i].y, &lv[i].z);
                }
                sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, sh->num_pts, 0, lv);
            }
            for (int p = 0; p < g_xml_doc.pm_count; ++p) {
                ColorVertex *pv = (ColorVertex *)sceGuGetMemory(2 * sizeof(ColorVertex));
                pv[0].color = 0xFF3333FF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.002f, &pv[0].x, &pv[0].y, &pv[0].z);
                pv[1].color = 0xFF55FFFF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.035f, &pv[1].x, &pv[1].y, &pv[1].z);
                sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, pv);
            }
        }
        sceGuFinish(); sceGuSync(0, 0);

        g_hud_fb = (uint32_t *)(0x44000000u + (uint32_t)fbp0);
        if (view_2d) {
            hud_rect(4, 28, 340, 224, 0xFF140D0A);
            for (int s = 0; s < g_xml_doc.shape_count; ++s) {
                XmlShape *sh = &g_xml_doc.shapes[s];
                for (int i = 1; i < sh->num_pts; ++i)
                    hud_line(170 + (int)(sh->pts[i-1].x * 2), 140 - (int)(sh->pts[i-1].y * 2), 170 + (int)(sh->pts[i].x * 2), 140 - (int)(sh->pts[i].y * 2), sh->color);
            }
            hud_text(12, 34, "2D-XML / SVG VEKTOR-ANSICHT", 0xFFF2C840);
        }

        hud_rect(0, 0, 480, 24, 0xFF281A12);
        hud_text(8, 8, "PSP EARTH PRO 3D v4.0 [VFPU+ISS+RTC]", 0xFFF2C840);
        char cstr[36]; snprintf(cstr, sizeof(cstr), "%.2fN %.2fE | T:%.0f", cam_lat, cam_lon, tilt_deg);
        hud_text(312, 8, cstr, 0xFF55FF55);
        hud_rect(170, 140, 9, 1, 0xAAFFFFFF); hud_rect(174, 136, 1, 9, 0xAAFFFFFF);
        if (ruler_on) { char ds[32]; snprintf(ds, sizeof(ds), "RULER: %.1f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat)); hud_text(12, 32, ds, 0xFF00FFFF); }

        hud_rect(348, 28, 128, 224, 0xFF221610);
        hud_text(354, 34, "PLACES (ms0:/EARTH)", 0xFFF2C840);
        for (int f = 0; f < g_xml_doc.file_count && f < 5; ++f) {
            int fy = 48 + f * 13; if (f == g_xml_doc.cur_file) hud_rect(351, fy - 1, 122, 11, 0xFF4E3422);
            char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 16); fn_s[16] = 0;
            hud_text(354, fy, fn_s, (f == g_xml_doc.cur_file) ? 0xFF55FF55 : 0xFFCCCCCC);
        }
        hud_text(354, 120, "3D TELEMETRIE", 0xFFF2C840);
        char st1[28]; snprintf(st1, sizeof(st1), "Formen: %d | Pins: %d", g_xml_doc.shape_count, g_xml_doc.pm_count); hud_text(354, 133, st1, 0xFFFFFFFF);
        char st2[28]; snprintf(st2, sizeof(st2), "Hoehe:  %.0f km", (cam_dist - 1.0f) * 6371.0f); hud_text(354, 146, st2, 0xFF88E8FF);
        hud_text(354, 175, "[L+O/U] 3D-Tilt", 0xFFCCCCCC);
        hud_text(354, 188, "[L+L/R] Sonne/Tag", 0xFFCCCCCC);
        hud_text(354, 201, "[R] Pin-Sprung", 0xFFCCCCCC);
        hud_text(354, 214, "[[] Naechste XML", 0xFFCCCCCC);
        hud_rect(0, 255, 480, 17, 0xFF281A12);
        hud_text(6, 260, "[X/O]Zoom [L+O/U]Tilt [R]Pin [[]XML [/\\]2D [SEL]Lineal", 0xFFDDDDDD);

        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
    }
    sceGuTerm(); sceKernelExitGame(); return 0;
}
