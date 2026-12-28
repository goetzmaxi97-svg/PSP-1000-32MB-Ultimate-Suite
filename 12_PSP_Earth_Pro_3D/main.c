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

PSP_MODULE_INFO("PSPEarthPro", 0, 20, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];

typedef struct { uint16_t *m0; uint16_t *m1; uint16_t *m2; } MipTile565;
static MipTile565 g_globe_tiles[32];
static MipTile565 g_bayern_2k[16];
static uint32_t  *g_night_tile  = NULL;
static uint32_t  *g_cloud_tex   = NULL;
static uint32_t  *g_detail_tex  = NULL; /* 128x128 Mikro-Terrain-Detailtextur */
static int g_hd_loaded = 0, g_2k_loaded = 0, g_night_loaded = 0;

typedef struct { float u, v; uint32_t color; float x, y, z; } EarthVertex;
typedef struct { uint32_t color; float x, y, z; } LineVertex;

#define SEC_COLS 16
#define SEC_ROWS 16
#define VERTS_PER_SEC (SEC_ROWS * SEC_COLS * 6)
static EarthVertex __attribute__((aligned(16))) g_sec_verts[32][VERTS_PER_SEC];
static EarthVertex __attribute__((aligned(16))) g_2k_verts[16][6 * 6 * 6];
static EarthVertex __attribute__((aligned(16))) g_cloud_verts[64 * 128 * 6];
static EarthVertex __attribute__((aligned(16))) g_night_verts[64 * 128 * 6];

static int g_opt_rtc_sun  = 1;
static int g_opt_sun_on   = 1;
static int g_opt_relief   = 1;
static int g_opt_clouds   = 1;
static int g_opt_bloom    = 1;
static int g_opt_labels   = 1;
static int g_opt_3dbld    = 1;
static int g_opt_iss      = 1;
static int g_show_sidebar = 1;
static int g_flight_sim   = 0;
static char g_status_msg[48] = "v20.0 Absolute Hardware Limit aktiv";

/* Orbit-Fly-To Kamera-Physik */
static int   g_fly_active = 0;
static float g_fly_t = 0.0f;
static float g_fly_lon0, g_fly_lat0, g_fly_dist0;
static float g_fly_lon1, g_fly_lat1, g_fly_dist1;

typedef struct { const char *name; float lat, lon, min_dist; int kind; } GeoLabel;
static const GeoLabel G_LABELS[] = {
    { "Haiming (Inn)",       48.2130f,  12.8210f, 1.38f, 0 },
    { "Burghausen (Burg)",   48.1650f,  12.8320f, 1.35f, 0 },
    { "Altoetting",          48.2260f,  12.6780f, 1.32f, 0 },
    { "Muenchen",            48.1370f,  11.5750f, 1.85f, 0 },
    { "Salzburg",            47.8090f,  13.0550f, 1.65f, 0 },
    { "Passau",              48.5660f,  13.4310f, 1.55f, 0 },
    { "Chiemsee (518m)",     47.8800f,  12.4500f, 1.45f, 1 },
    { "Inn-Fluss",           48.2400f,  12.9000f, 1.25f, 1 },
    { "Watzmann (2713m)",    47.5540f,  12.9220f, 1.55f, 2 },
    { "Zugspitze (2962m)",   47.4210f,  10.9850f, 1.65f, 2 },
    { "Grossglockner 3798m", 47.0740f,  12.6940f, 1.65f, 2 },
    { "Wien",                48.2080f,  16.3730f, 2.20f, 0 },
    { "Berlin",              52.5200f,  13.4050f, 2.40f, 0 },
    { "Zuerich",             47.3760f,   8.5410f, 2.10f, 0 },
    { "Mailand",             45.4640f,   9.1900f, 2.20f, 0 },
    { "Paris",               48.8560f,   2.3520f, 2.60f, 0 },
    { "London",              51.5070f,  -0.1270f, 2.60f, 0 },
    { "Rom",                 41.9020f,  12.4960f, 2.40f, 0 },
    { "New York",            40.7120f, -74.0060f, 3.20f, 0 },
    { "Tokio",               35.6760f, 139.6500f, 3.20f, 0 },
    { "Mount Everest 8848m", 27.9880f,  86.9250f, 2.40f, 2 }
};
#define G_LABEL_COUNT ((int)(sizeof(G_LABELS)/sizeof(G_LABELS[0])))

static const float B_DE[][2]   = { {6.1f,51.8f},{8.6f,54.8f},{14.2f,53.9f},{14.8f,51.0f},{12.1f,50.3f},{13.8f,48.5f},{10.2f,47.5f},{7.6f,47.6f},{6.1f,49.5f},{6.1f,51.8f} };
static const float B_ALPS[][2] = { {6.0f,46.2f},{9.5f,47.5f},{13.8f,48.5f},{16.8f,48.0f},{13.6f,46.5f},{7.0f,45.8f} };

static void swizzle_16(uint16_t *dst, const uint16_t *src, int w, int h) {
    int rb = (w * 2) / 16;
    for (int y = 0; y != h; ++y)
        for (int x = 0; x != w; ++x)
            dst[(((y / 8) * rb + (x * 2) / 16) * 128 + (y % 8) * 16 + ((x * 2) % 16)) / 2] = src[y * w + x];
}

static void swizzle_32(uint32_t *dst, const uint32_t *src, int w, int h) {
    int rb = (w * 4) / 16;
    for (int y = 0; y != h; ++y)
        for (int x = 0; x != w; ++x)
            dst[(((y / 8) * rb + (x * 4) / 16) * 128 + (y % 8) * 16 + ((x * 4) % 16)) / 4] = src[y * w + x];
}

static inline float vfpu_dot3(float ax, float ay, float az, float bx, float by, float bz) {
    float res;
    __asm__ volatile (
        "mtv %1, S000\n\t" "mtv %2, S001\n\t" "mtv %3, S002\n\t"
        "mtv %4, S010\n\t" "mtv %5, S011\n\t" "mtv %6, S012\n\t"
        "vdot.t S020, C000, C010\n\t"
        "mfv %0, S020\n\t"
        : "=r"(res) : "r"(ax), "r"(ay), "r"(az), "r"(bx), "r"(by), "r"(bz)
    );
    return res;
}

static void build_mip_tile_565(MipTile565 *mt, const uint16_t *lin512, uint16_t *tmp256, uint16_t *tmp128) {
    mt->m0 = (uint16_t *)memalign(16, 512 * 512 * 2);
    mt->m1 = (uint16_t *)memalign(16, 256 * 256 * 2);
    mt->m2 = (uint16_t *)memalign(16, 128 * 128 * 2);
    if (!mt->m0 || !mt->m1 || !mt->m2) return;
    swizzle_16(mt->m0, lin512, 512, 512);
    for (int y = 0; y != 256; ++y)
        for (int x = 0; x != 256; ++x) {
            uint16_t a = lin512[(y*2)*512 + x*2], b = lin512[(y*2+1)*512 + x*2 + 1];
            uint16_t r = (((a&31)+(b&31))>>1), g = ((((a>>5)&63)+((b>>5)&63))>>1), bl = ((((a>>11)&31)+((b>>11)&31))>>1);
            tmp256[y*256 + x] = (bl << 11) | (g << 5) | r;
        }
    swizzle_16(mt->m1, tmp256, 256, 256);
    for (int y = 0; y != 128; ++y)
        for (int x = 0; x != 128; ++x) {
            uint16_t a = tmp256[(y*2)*256 + x*2], b = tmp256[(y*2+1)*256 + x*2 + 1];
            uint16_t r = (((a&31)+(b&31))>>1), g = ((((a>>5)&63)+((b>>5)&63))>>1), bl = ((((a>>11)&31)+((b>>11)&31))>>1);
            tmp128[y*128 + x] = (bl << 11) | (g << 5) | r;
        }
    swizzle_16(mt->m2, tmp128, 128, 128);
}

static void load_all_v20_assets(void) {
    size_t tsz = 512 * 512 * 2;
    uint16_t *t512 = (uint16_t *)memalign(16, tsz);
    uint16_t *t256 = (uint16_t *)memalign(16, 256 * 256 * 2);
    uint16_t *t128 = (uint16_t *)memalign(16, 128 * 128 * 2);

    SceUID fd = sceIoOpen("ms0:/EARTH/hd_globe.bin", PSP_O_RDONLY, 0);
    if (fd >= 0 && t512 && t256 && t128) {
        int ok = 0;
        for (int i = 0; i != 32; ++i)
            if (sceIoRead(fd, t512, tsz) == (int)tsz) { build_mip_tile_565(&g_globe_tiles[i], t512, t256, t128); ok++; }
        sceIoClose(fd);
        if (ok == 32) g_hd_loaded = 1;
    }

    SceUID mfd = sceIoOpen("ms0:/EARTH/oberbayern_2k.bin", PSP_O_RDONLY, 0);
    if (mfd >= 0 && t512 && t256 && t128) {
        int ok = 0;
        for (int i = 0; i != 16; ++i)
            if (sceIoRead(mfd, t512, tsz) == (int)tsz) { build_mip_tile_565(&g_bayern_2k[i], t512, t256, t128); ok++; }
        sceIoClose(mfd);
        if (ok == 16) g_2k_loaded = 1;
    }
    if (t512) free(t512);
    if (t256) free(t256);
    if (t128) free(t128);

    uint32_t *nlin = (uint32_t *)memalign(16, 512 * 256 * 4);
    g_night_tile   = (uint32_t *)memalign(16, 512 * 256 * 4);
    SceUID nfd = sceIoOpen("ms0:/EARTH/black_marble.raw", PSP_O_RDONLY, 0);
    if (nfd >= 0 && nlin && g_night_tile) {
        if (sceIoRead(nfd, nlin, 512 * 256 * 4) == 512 * 256 * 4) { swizzle_32(g_night_tile, nlin, 512, 256); g_night_loaded = 1; }
        sceIoClose(nfd);
    }
    if (nlin) free(nlin);

    uint32_t *clin = (uint32_t *)memalign(16, 512 * 256 * 4);
    g_cloud_tex    = (uint32_t *)memalign(16, 512 * 256 * 4);
    if (clin && g_cloud_tex) {
        for (int y = 0; y != 256; ++y) {
            float lat = 90.0f - ((float)y / 255.0f) * 180.0f;
            for (int x = 0; x != 512; ++x) {
                float lon = -180.0f + ((float)x / 511.0f) * 360.0f;
                float w = sinf(lon * 0.18f + sinf(lat * 0.14f) * 2.2f) * cosf(lat * 0.24f) + sinf(lon * 0.62f - lat * 0.55f) * 0.42f;
                int a = (w - 0.42f > 0.0f) ? (int)((w - 0.42f) * 135.0f) : 0;
                if (a - 115 > 0) a = 115;
                clin[y * 512 + x] = ((uint32_t)a << 24) | 0x00FFFFFFu;
            }
        }
        swizzle_32(g_cloud_tex, clin, 512, 256);
    }
    if (clin) free(clin);

    /* Prozedurale 128x128 Mikro-Terrain-Detailtextur fuer Tiefflug (< 25 km Sichthoehe) */
    uint32_t *dlin = (uint32_t *)memalign(16, 128 * 128 * 4);
    g_detail_tex   = (uint32_t *)memalign(16, 128 * 128 * 4);
    if (dlin && g_detail_tex) {
        for (int y = 0; y != 128; ++y) {
            for (int x = 0; x != 128; ++x) {
                float fx = (float)x * (2.0f * M_PI / 128.0f), fy = (float)y * (2.0f * M_PI / 128.0f);
                float g = sinf(fx * 6.0f) * cosf(fy * 6.0f) * 0.5f + sinf((fx + fy) * 14.0f) * 0.3f + cosf((fx - fy) * 22.0f) * 0.2f;
                int v = 232 + (int)(g * 22.0f);
                if (v - 255 > 0) v = 255;
                if (200 - v > 0) v = 200;
                dlin[y * 128 + x] = 0xFF000000u | ((uint32_t)v << 16) | ((uint32_t)v << 8) | (uint32_t)v;
            }
        }
        swizzle_32(g_detail_tex, dlin, 128, 128);
    }
    if (dlin) free(dlin);
    sceKernelDcacheWritebackInvalidateAll();
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f), rlat = lat * (M_PI / 180.0f);
    *ox = r * cosf(rlat) * sinf(rlon);
    *oy = r * sinf(rlat);
    *oz = r * cosf(rlat) * cosf(rlon);
}

static float eval_3d_relief_radius(float lon, float lat) {
    if (!g_opt_relief) return 1.0f;
    float alps    = expf(-((lon - 11.2f)*(lon - 11.2f)/22.0f + (lat - 46.6f)*(lat - 46.6f)/4.2f)) * 0.011f;
    float hima    = expf(-((lon - 86.5f)*(lon - 86.5f)/130.0f + (lat - 32.5f)*(lat - 32.5f)/20.0f)) * 0.016f;
    float andes   = expf(-((lon + 69.5f)*(lon + 69.5f)/28.0f + (lat + 21.0f)*(lat + 21.0f)/240.0f)) * 0.010f;
    float rockies = expf(-((lon + 112.0f)*(lon + 112.0f)/60.0f + (lat - 44.0f)*(lat - 44.0f)/130.0f)) * 0.009f;
    return 1.0f + alps + hima + andes + rockies;
}

static float compute_rtc_sun_lon(char *tbuf, size_t maxlen) {
    ScePspDateTime t, loc;
    if (sceRtcGetCurrentClock(&t, 0) == 0) {
        float utc_h = (float)t.hour + ((float)t.minute / 60.0f) + ((float)t.second / 3600.0f);
        if (sceRtcGetCurrentClockLocalTime(&loc) == 0)
            snprintf(tbuf, maxlen, "%02d:%02d:%02d", loc.hour, loc.minute, loc.second);
        else
            snprintf(tbuf, maxlen, "%02d:%02d UTC", t.hour, t.minute);
        float slon = (12.0f - utc_h) * 15.0f;
        while (slon - 180.0f > 0.0f) slon -= 360.0f;
        while (-180.0f - slon > 0.0f) slon += 360.0f;
        return slon;
    }
    snprintf(tbuf, maxlen, "RTC-SIM");
    return -22.0f;
}

static uint32_t eval_vfpu_surface_color(float nx, float ny, float nz, float sx, float sy, float sz, float vx, float vy, float vz) {
    if (!g_opt_sun_on) return 0xFFF4F4F4u;
    float ndotl = vfpu_dot3(nx, ny, nz, sx, sy, sz);
    float ndotv = vfpu_dot3(nx, ny, nz, vx, vy, vz);
    float fresnel = (ndotv > 0.0f && 0.45f - ndotv > 0.0f) ? powf(1.0f - (ndotv / 0.45f), 2.0f) * 0.28f : 0.0f;

    if (ndotl - 0.06f > 0.0f) {
        float hx = sx + vx, hy = sy + vy, hz = sz + vz;
        float hlen = sqrtf(hx*hx + hy*hy + hz*hz) + 1e-5f;
        float ndoth = vfpu_dot3(nx, ny, nz, hx / hlen, hy / hlen, hz / hlen);
        float glint = (ndoth - 0.88f > 0.0f) ? powf((ndoth - 0.88f) / 0.12f, 2.2f) * 0.30f : 0.0f;
        float lit = 0.42f + 0.58f * ndotl + glint;
        if (lit - 1.0f > 0.0f) lit = 1.0f;
        int cr = (int)(lit * 245.0f), cg = (int)(lit * 248.0f + fresnel * 90.0f), cb = (int)(lit * 255.0f + fresnel * 180.0f);
        if (cr - 255 > 0) cr = 255;
        if (cg - 255 > 0) cg = 255;
        if (cb - 255 > 0) cb = 255;
        return 0xFF000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
    } else if (ndotl + 0.15f > 0.0f) {
        float t = (ndotl + 0.15f) / 0.21f;
        uint8_t cr = (uint8_t)(34.0f + t * 150.0f);
        uint8_t cg = (uint8_t)(26.0f + t * 90.0f);
        uint8_t cb = (uint8_t)(40.0f + t * 65.0f);
        return 0xFF000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
    }
    return 0xFF241812u;
}

static void update_v20_globe(float sun_deg, float cam_lon, float cam_lat, float cam_dist) {
    float srad = sun_deg * (M_PI / 180.0f);
    float sx = sinf(srad), sy = 0.22f, sz = cosf(srad);
    float slen = sqrtf(sx*sx + sy*sy + sz*sz);
    sx /= slen; sy /= slen; sz /= slen;

    float vx, vy, vz;
    lonlat_to_xyz(cam_lon, cam_lat, 1.0f, &vx, &vy, &vz);

    for (int ty = 0; ty != 4; ++ty) {
        float sec_lat0 = 90.0f - (float)ty * 45.0f, sec_lat1 = 90.0f - (float)(ty + 1) * 45.0f;
        for (int tx = 0; tx != 8; ++tx) {
            int sidx = ty * 8 + tx;
            float sec_lon0 = -180.0f + (float)tx * 45.0f, sec_lon1 = -180.0f + (float)(tx + 1) * 45.0f;
            int v = 0;
            for (int r = 0; r != SEC_ROWS; ++r) {
                float lat0 = sec_lat0 + ((float)r / SEC_ROWS) * (sec_lat1 - sec_lat0);
                float lat1 = sec_lat0 + ((float)(r + 1) / SEC_ROWS) * (sec_lat1 - sec_lat0);
                float v0 = (float)r / SEC_ROWS, v1 = (float)(r + 1) / SEC_ROWS;
                for (int c = 0; c != SEC_COLS; ++c) {
                    float lon0 = sec_lon0 + ((float)c / SEC_COLS) * (sec_lon1 - sec_lon0);
                    float lon1 = sec_lon0 + ((float)(c + 1) / SEC_COLS) * (sec_lon1 - sec_lon0);
                    float u0 = (float)c / SEC_COLS, u1 = (float)(c + 1) / SEC_COLS;
                    float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
                    float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                    EarthVertex q[4];
                    for (int k = 0; k != 4; ++k) {
                        float nx, ny, nz, rad = eval_3d_relief_radius(lons[k], lats[k]);
                        lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                        q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                        q[k].u = us[k]; q[k].v = vs[k];
                        q[k].color = eval_vfpu_surface_color(nx, ny, nz, sx, sy, sz, vx, vy, vz);
                    }
                    g_sec_verts[sidx][v]=q[0]; g_sec_verts[sidx][v+1]=q[2]; g_sec_verts[sidx][v+2]=q[1];
                    g_sec_verts[sidx][v+3]=q[1]; g_sec_verts[sidx][v+4]=q[2]; g_sec_verts[sidx][v+5]=q[3];
                    v += 6;
                }
            }
        }
    }

    float m_lon0 = 12.1289f, m_lon1 = 13.5352f, m_lat0 = 48.4584f, m_lat1 = 47.5172f;
    float uv_mul = (1.035f - cam_dist > 0.0f) ? 8.0f : 1.0f;
    for (int my = 0; my != 4; ++my) {
        float tlat0 = m_lat0 + ((float)my / 4.0f) * (m_lat1 - m_lat0);
        float tlat1 = m_lat0 + ((float)(my + 1) / 4.0f) * (m_lat1 - m_lat0);
        for (int mx = 0; mx != 4; ++mx) {
            int midx = my * 4 + mx;
            float tlon0 = m_lon0 + ((float)mx / 4.0f) * (m_lon1 - m_lon0);
            float tlon1 = m_lon0 + ((float)(mx + 1) / 4.0f) * (m_lon1 - m_lon0);
            int mv = 0;
            for (int r = 0; r != 6; ++r) {
                float lat0 = tlat0 + ((float)r / 6.0f) * (tlat1 - tlat0);
                float lat1 = tlat0 + ((float)(r + 1) / 6.0f) * (tlat1 - tlat0);
                float v0 = ((float)r / 6.0f) * uv_mul, v1 = ((float)(r + 1) / 6.0f) * uv_mul;
                for (int c = 0; c != 6; ++c) {
                    float lon0 = tlon0 + ((float)c / 6.0f) * (tlon1 - tlon0);
                    float lon1 = tlon0 + ((float)(c + 1) / 6.0f) * (tlon1 - tlon0);
                    float u0 = ((float)c / 6.0f) * uv_mul, u1 = ((float)(c + 1) / 6.0f) * uv_mul;
                    float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
                    float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                    EarthVertex q[4];
                    for (int k = 0; k != 4; ++k) {
                        float nx, ny, nz, rad = eval_3d_relief_radius(lons[k], lats[k]) + 0.0012f;
                        lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                        q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                        q[k].u = us[k]; q[k].v = vs[k];
                        q[k].color = eval_vfpu_surface_color(nx, ny, nz, sx, sy, sz, vx, vy, vz);
                    }
                    g_2k_verts[midx][mv]=q[0]; g_2k_verts[midx][mv+1]=q[2]; g_2k_verts[midx][mv+2]=q[1];
                    g_2k_verts[midx][mv+3]=q[1]; g_2k_verts[midx][mv+4]=q[2]; g_2k_verts[midx][mv+5]=q[3];
                    mv += 6;
                }
            }
        }
    }

    int nv = 0;
    for (int r = 0; r != 64; ++r) {
        float lat0 = 90.0f - (float)r * (180.0f / 64.0f), lat1 = 90.0f - (float)(r + 1) * (180.0f / 64.0f);
        float v0 = (float)r / 64.0f, v1 = (float)(r + 1) / 64.0f;
        for (int c = 0; c != 128; ++c) {
            float lon0 = -180.0f + (float)c * (360.0f / 128.0f), lon1 = -180.0f + (float)(c + 1) * (360.0f / 128.0f);
            float u0 = (float)c / 128.0f, u1 = (float)(c + 1) / 128.0f;
            float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
            float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
            EarthVertex qn[4], qc[4];
            for (int k = 0; k != 4; ++k) {
                float nx, ny, nz, rad = eval_3d_relief_radius(lons[k], lats[k]);
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                qn[k].x = nx * (rad + 0.0008f); qn[k].y = ny * (rad + 0.0008f); qn[k].z = nz * (rad + 0.0008f);
                qc[k].x = nx * (rad + 0.0140f); qc[k].y = ny * (rad + 0.0140f); qc[k].z = nz * (rad + 0.0140f);
                qn[k].u = qc[k].u = us[k]; qn[k].v = qc[k].v = vs[k];
                float ndotl = vfpu_dot3(nx, ny, nz, sx, sy, sz);
                int na = (g_opt_sun_on && -0.02f - ndotl > 0.0f) ? (int)((-0.02f - ndotl) * 520.0f) : 0;
                if (na - 255 > 0) na = 255;
                qn[k].color = ((uint32_t)na << 24) | 0x0088D4FFu;
                int ca = (!g_opt_sun_on || ndotl + 0.05f > 0.0f) ? 235 : 45;
                qc[k].color = ((uint32_t)ca << 24) | 0x00FFFFFFu;
            }
            g_night_verts[nv]=qn[0]; g_night_verts[nv+1]=qn[2]; g_night_verts[nv+2]=qn[1];
            g_night_verts[nv+3]=qn[1]; g_night_verts[nv+4]=qn[2]; g_night_verts[nv+5]=qn[3];
            g_cloud_verts[nv]=qc[0]; g_cloud_verts[nv+1]=qc[2]; g_cloud_verts[nv+2]=qc[1];
            g_cloud_verts[nv+3]=qc[1]; g_cloud_verts[nv+4]=qc[2]; g_cloud_verts[nv+5]=qc[3];
            nv += 6;
        }
    }
}

/* Schattiertes 3D-Bauwerk / Wahrzeichen direkt auf dem SRTM-Terrain */
static void draw_3d_landmark_box(float lon, float lat, float dlon, float dlat, float h_rad, uint32_t col_top, uint32_t col_side) {
    float r0 = eval_3d_relief_radius(lon, lat) + 0.0010f;
    float r1 = r0 + h_rad;
    float x[8], y[8], z[8];
    float lons[4] = { lon - dlon, lon + dlon, lon + dlon, lon - dlon };
    float lats[4] = { lat - dlat, lat - dlat, lat + dlat, lat + dlat };
    for (int i = 0; i != 4; ++i) {
        lonlat_to_xyz(lons[i], lats[i], r0, &x[i], &y[i], &z[i]);
        lonlat_to_xyz(lons[i], lats[i], r1, &x[i+4], &y[i+4], &z[i+4]);
    }
    LineVertex *v = (LineVertex *)sceGuGetMemory(30 * sizeof(LineVertex));
    int idx = 0;
    for (int s = 0; s != 4; ++s) {
        int n = (s + 1) & 3;
        v[idx].color = col_side; v[idx].x = x[s];   v[idx].y = y[s];   v[idx].z = z[s];   idx++;
        v[idx].color = col_side; v[idx].x = x[n];   v[idx].y = y[n];   v[idx].z = z[n];   idx++;
        v[idx].color = col_side; v[idx].x = x[s+4]; v[idx].y = y[s+4]; v[idx].z = z[s+4]; idx++;
        v[idx].color = col_side; v[idx].x = x[n];   v[idx].y = y[n];   v[idx].z = z[n];   idx++;
        v[idx].color = col_side; v[idx].x = x[n+4]; v[idx].y = y[n+4]; v[idx].z = z[n+4]; idx++;
        v[idx].color = col_side; v[idx].x = x[s+4]; v[idx].y = y[s+4]; v[idx].z = z[s+4]; idx++;
    }
    int top_i[6] = { 4, 5, 6, 4, 6, 7 };
    for (int t = 0; t != 6; ++t) {
        v[idx].color = col_top; v[idx].x = x[top_i[t]]; v[idx].y = y[top_i[t]]; v[idx].z = z[top_i[t]]; idx++;
    }
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 30, 0, v);
}

static void start_orbit_flyto(float cam_lon, float cam_lat, float cam_dist, float t_lon, float t_lat, float t_dist) {
    g_fly_active = 1;
    g_fly_t = 0.0f;
    g_fly_lon0 = cam_lon; g_fly_lat0 = cam_lat; g_fly_dist0 = cam_dist;
    g_fly_lon1 = t_lon;   g_fly_lat1 = t_lat;   g_fly_dist1 = t_dist;
}

static void osk_flyto_search(float cam_lon, float cam_lat, float cam_dist) {
    unsigned short intext[36] = {0}, outtext[36] = {0}, desc[36] = {0};
    const char *d = "Fly-To Ort (z.B. Haiming, Burghausen, Watzmann):";
    const char *def = "Burghausen";
    for (int i = 0; d[i] && i != 35; ++i) desc[i] = (unsigned char)d[i];
    for (int i = 0; def[i] && i != 35; ++i) intext[i] = (unsigned char)def[i];
    SceUtilityOskData data; memset(&data, 0, sizeof(data));
    data.language = PSP_UTILITY_OSK_LANGUAGE_DEFAULT; data.lines = 1; data.unk_24 = 1;
    data.inputtype = PSP_UTILITY_OSK_INPUTTYPE_ALL;
    data.desc = desc; data.intext = intext; data.outtextlength = 36; data.outtextlimit = 35; data.outtext = outtext;
    SceUtilityOskParams params; memset(&params, 0, sizeof(params));
    params.base.size = sizeof(params); params.base.language = PSP_SYSTEMPARAM_LANGUAGE_GERMAN;
    params.base.buttonSwap = PSP_UTILITY_ACCEPT_CROSS;
    params.base.graphicsThread = 17; params.base.accessThread = 19; params.base.fontThread = 18; params.base.soundThread = 16;
    params.datacount = 1; params.data = &data;
    if (sceUtilityOskInitStart(&params) != 0) return;
    while (1) {
        int st = sceUtilityOskGetStatus();
        if (st == PSP_UTILITY_DIALOG_VISIBLE) sceUtilityOskUpdate(1);
        else if (st == PSP_UTILITY_DIALOG_QUIT) sceUtilityOskShutdownStart();
        else if (st == PSP_UTILITY_DIALOG_NONE) break;
        sceDisplayWaitVblankStart();
    }
    if (data.result == PSP_UTILITY_OSK_RESULT_CHANGED) {
        char buf[36] = {0};
        for (int i = 0; outtext[i] && i != 35; ++i) buf[i] = (char)outtext[i];
        for (int i = 0; i != G_LABEL_COUNT; ++i) {
            if (strncasecmp(G_LABELS[i].name, buf, strlen(buf)) == 0) {
                start_orbit_flyto(cam_lon, cam_lat, cam_dist, G_LABELS[i].lon, G_LABELS[i].lat, 1.045f);
                snprintf(g_status_msg, sizeof(g_status_msg), "Orbit-Flug nach %s...", G_LABELS[i].name);
                return;
            }
        }
        float la = 0, lo = 0;
        if (sscanf(buf, "%f,%f", &la, &lo) == 2) start_orbit_flyto(cam_lon, cam_lat, cam_dist, lo, la, 1.06f);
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
    if (x + w - 480 > 0) w = 480 - x;
    if (y + h - 272 > 0) h = 272 - y;
    for (int py = y; py != y + h; ++py) { if (py >= 0) { uint32_t *row = g_hud_fb + py * 512 + x; for (int px = 0; px != w; ++px) if (x + px >= 0) row[px] = col; } }
}
static void hud_panel(int x, int y, int w, int h, uint32_t bg, uint32_t border) {
    hud_rect(x, y, w, h, border); hud_rect(x + 1, y + 1, w - 2, h - 2, bg);
}
static void hud_line(int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = (x1 - x0 > 0) ? 1 : -1, dy = -abs(y1 - y0), sy = (y1 - y0 > 0) ? 1 : -1, err = dx + dy;
    for (int st = 0; st != 500; ++st) {
        if (x0 >= 0 && 480 - x0 > 0 && y0 >= 0 && 272 - y0 > 0) g_hud_fb[y0 * 512 + x0] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 - dy >= 0) { err += dy; x0 += sx; }
        if (dx - e2 >= 0) { err += dx; y0 += sy; }
    }
}
static void hud_text(int x, int y, const char *s, uint32_t col) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c - 32 != 0 && !(c & 0xE0)) c = '?';
        const uint8_t *g = F8[c - 32];
        for (int r = 0; r != 8; ++r) {
            int py = y + r; if (py >= 0 && 272 - py > 0) {
                uint8_t bits = g[r];
                for (int ci = 0; ci != 8; ++ci) if ((bits >> ci) & 1) { int px = x + ci; if (px >= 0 && 480 - px > 0) g_hud_fb[py * 512 + px] = col; }
            }
        }
        x += 7;
    }
}
static void draw_yellow_poly(const float (*p)[2], int n) {
    LineVertex *lv = (LineVertex *)sceGuGetMemory((size_t)n * sizeof(LineVertex));
    for (int i = 0; i != n; ++i) {
        lv[i].color = 0xFF00E5FF;
        lonlat_to_xyz(p[i][0], p[i][1], 1.003f, &lv[i].x, &lv[i].y, &lv[i].z);
    }
    sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n, 0, lv);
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

    char rtc_str[24] = "22:54:00";
    float sun_deg = compute_rtc_sun_lon(rtc_str, sizeof(rtc_str));
    float cloud_rot = 0.0f, iss_phase = 35.0f;
    float cam_lon = 12.821f, cam_lat = 48.213f, cam_dist = 2.65f, tilt_deg = 0.0f;

    load_all_v20_assets();
    update_v20_globe(sun_deg, cam_lon, cam_lat, cam_dist);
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
    ScePspIMatrix4 dither = { { -4, 0, -3, 1 }, { 2, -2, 3, -1 }, { -3, 1, -4, 0 }, { 3, -1, 2, -2 } };
    sceGuSetDither(&dither);
    sceGuEnable(GU_DITHER);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CCW);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish(); sceGuSync(0, 0);
    sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);

    int ruler_on = 0, pm_jump = 0, show_options = 0, opt_cur = 0, rtc_tick = 0;
    float ruler_lon = 12.821f, ruler_lat = 48.213f, roll_deg = 0.0f;
    void *fbp0 = (void *)0x0;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;

        int need_light = 0;
        if (++rtc_tick == 60) {
            rtc_tick = 0;
            if (g_opt_rtc_sun) { sun_deg = compute_rtc_sun_lon(rtc_str, sizeof(rtc_str)); need_light = 1; }
        }
        iss_phase += 0.04f;
        if (iss_phase - 360.0f > 0.0f) iss_phase -= 360.0f;

        if (g_fly_active) {
            g_fly_t += 0.016f;
            if (g_fly_t - 1.0f >= 0.0f) { g_fly_t = 1.0f; g_fly_active = 0; }
            float sm = g_fly_t * g_fly_t * (3.0f - 2.0f * g_fly_t);
            cam_lon = g_fly_lon0 + (g_fly_lon1 - g_fly_lon0) * sm;
            cam_lat = g_fly_lat0 + (g_fly_lat1 - g_fly_lat0) * sm;
            float arc = sinf(g_fly_t * M_PI) * 0.45f;
            cam_dist = g_fly_dist0 + (g_fly_dist1 - g_fly_dist0) * sm + arc;
            need_light = 1;
        }

        if (pr & PSP_CTRL_START) show_options ^= 1;
        if (pr & PSP_CTRL_SELECT && !show_options) g_show_sidebar ^= 1;

        if (show_options) {
            if (pr & PSP_CTRL_UP) opt_cur = (opt_cur + 5) % 6;
            if (pr & PSP_CTRL_DOWN) opt_cur = (opt_cur + 1) % 6;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (opt_cur == 0) { g_opt_rtc_sun ^= 1; if (g_opt_rtc_sun) sun_deg = compute_rtc_sun_lon(rtc_str, sizeof(rtc_str)); need_light = 1; }
                else if (opt_cur == 1) g_opt_3dbld ^= 1;
                else if (opt_cur == 2) g_opt_labels ^= 1;
                else if (opt_cur == 3) { g_opt_relief ^= 1; need_light = 1; }
                else if (opt_cur == 4) g_opt_clouds ^= 1;
                else if (opt_cur == 5) { g_flight_sim ^= 1; if (g_flight_sim) { tilt_deg = 54.0f; cam_dist = 1.045f; } else { tilt_deg = 0.0f; roll_deg = 0.0f; } }
            }
            if (pr & PSP_CTRL_CIRCLE) show_options = 0;
        } else if (!g_fly_active) {
            float spd = (cam_dist - 1.008f) * 1.15f; if (0.003f - spd > 0.0f) spd = 0.003f;
            int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;
            if (g_flight_sim) {
                cam_lat += 0.012f * cosf(roll_deg * (M_PI / 180.0f));
                cam_lon += 0.012f * sinf(roll_deg * (M_PI / 180.0f));
                need_light = 1;
                if (abs(ax) - 22 > 0) roll_deg += ((float)ax / 128.0f) * 1.4f;
                else roll_deg *= 0.94f;
                if (roll_deg - 45.0f > 0.0f) roll_deg = 45.0f;
                if (-45.0f - roll_deg > 0.0f) roll_deg = -45.0f;
                if (abs(ay) - 22 > 0) { tilt_deg -= ((float)ay / 128.0f) * 0.9f; if (18.0f - tilt_deg > 0.0f) tilt_deg = 18.0f; if (tilt_deg - 66.0f > 0.0f) tilt_deg = 66.0f; }
            } else if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.2f; if (tilt_deg - 64.0f > 0.0f) tilt_deg = 64.0f; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.2f; if (0.0f - tilt_deg > 0.0f) tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { g_opt_rtc_sun = 0; sun_deg -= 3.5f; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_RIGHT) { g_opt_rtc_sun = 0; sun_deg += 3.5f; need_light = 1; }
                if (pr & PSP_CTRL_TRIANGLE) osk_flyto_search(cam_lon, cam_lat, cam_dist);
            } else {
                if (abs(ax) - 28 > 0) { cam_lon += ((float)ax / 128.0f) * spd * 1.6f; need_light = 1; }
                if (abs(ay) - 28 > 0) { cam_lat -= ((float)ay / 128.0f) * spd * 1.6f; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { cam_lon -= spd; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_RIGHT) { cam_lon += spd; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_UP)    { cam_lat += spd; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { cam_lat -= spd; need_light = 1; }
                if (pr & PSP_CTRL_TRIANGLE) { ruler_on ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }
            }
            if (cam_lat - 85.0f > 0.0f) cam_lat = 85.0f;
            if (-85.0f - cam_lat > 0.0f) cam_lat = -85.0f;
            if (cam_lon - 180.0f > 0.0f) cam_lon -= 360.0f;
            if (-180.0f - cam_lon > 0.0f) cam_lon += 360.0f;
            if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.032f * (cam_dist - 1.008f); if (1.014f - cam_dist > 0.0f) cam_dist = 1.014f; need_light = 1; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.032f * (cam_dist - 1.008f); if (cam_dist - 4.20f > 0.0f) cam_dist = 4.20f; need_light = 1; }
            if (pr & PSP_CTRL_SQUARE) xml_load_file(g_xml_doc.cur_file + 1);
            if (pr & PSP_CTRL_RTRIGGER && g_xml_doc.pm_count != 0) {
                pm_jump = (pm_jump + 1) % g_xml_doc.pm_count;
                start_orbit_flyto(cam_lon, cam_lat, cam_dist, g_xml_doc.pms[pm_jump].lon, g_xml_doc.pms[pm_jump].lat, 1.05f);
            }
        }
        if (need_light) update_v20_globe(sun_deg, cam_lon, cam_lat, cam_dist);
        cloud_rot += 0.025f;

        sceGuStart(GU_DIRECT, g_gu_list);

        /* Atmosphärischer Rayleigh-Himmel beim Kippen im Tiefflug */
        float sky_blend = 0.0f;
        if (1.12f - cam_dist > 0.0f && tilt_deg - 12.0f > 0.0f) {
            sky_blend = ((1.12f - cam_dist) / 0.10f) * ((tilt_deg - 12.0f) / 50.0f);
            if (sky_blend - 1.0f > 0.0f) sky_blend = 1.0f;
        }
        uint32_t sky_col = 0xFF0A0604u;
        if (sky_blend > 0.01f) {
            uint8_t sr = (uint8_t)(10.0f + sky_blend * 95.0f);
            uint8_t sg = (uint8_t)(6.0f  + sky_blend * 155.0f);
            uint8_t sb = (uint8_t)(4.0f  + sky_blend * 235.0f);
            sky_col = 0xFF000000u | ((uint32_t)sb << 16) | ((uint32_t)sg << 8) | (uint32_t)sr;
        }
        sceGuClearColor(sky_col); sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        if (sky_blend > 0.05f) {
            sceGuEnable(GU_FOG);
            sceGuFog(0.03f, 0.42f, sky_col);
        } else {
            sceGuDisable(GU_FOG);
        }

        int vp_x = g_show_sidebar ? 132 : 0;
        int vp_w = g_show_sidebar ? 348 : 480;
        sceGuViewport(2048 - 240 + vp_x + (vp_w / 2), 2048 - 136 + 16 + 120, vp_w, 240);
        sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
        sceGumPerspective(46.0f, (float)vp_w / 240.0f, 0.004f, 25.0f);
        sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
        ScePspFVector3 eye = { 0.0f, 0.0f, cam_dist }, at = { 0.0f, 0.0f, 0.0f }, up = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &at, &up);
        sceGumRotateX(-tilt_deg * (M_PI / 180.0f));
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        sceGumRotateX(cam_lat * (M_PI / 180.0f));
        sceGumRotateY(-cam_lon * (M_PI / 180.0f));

        if (0.4f - sky_blend > 0.0f) {
            LineVertex *stars = (LineVertex *)sceGuGetMemory(300 * sizeof(LineVertex));
            for (int st = 0; st != 300; ++st) {
                float slon = (float)((st * 73) % 360) - 180.0f;
                float slat = !(st & 1) ? (slon * 0.35f + (float)((st * 19) % 26) - 13.0f) : ((float)((st * 41) % 180) - 90.0f);
                stars[st].color = !(st & 1) ? 0xFFAAC4E8 : 0xFFFFFFFF;
                lonlat_to_xyz(slon, slat, 10.5f, &stars[st].x, &stars[st].y, &stars[st].z);
            }
            sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 300, 0, stars);
        }

        if (g_hd_loaded) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_5650, 2, 0, 1);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
            sceGuTexFilter(GU_LINEAR_MIPMAP_LINEAR, GU_LINEAR);
            for (int s = 0; s != 32; ++s) {
                if (!g_globe_tiles[s].m0) continue;
                sceGuTexImage(0, 512, 512, 512, g_globe_tiles[s].m0);
                sceGuTexImage(1, 256, 256, 256, g_globe_tiles[s].m1);
                sceGuTexImage(2, 128, 128, 128, g_globe_tiles[s].m2);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, VERTS_PER_SEC, 0, g_sec_verts[s]);
            }
            if (g_2k_loaded && 1.55f - cam_dist > 0.0f) {
                for (int m = 0; m != 16; ++m) {
                    if (!g_bayern_2k[m].m0) continue;
                    sceGuTexImage(0, 512, 512, 512, g_bayern_2k[m].m0);
                    sceGuTexImage(1, 256, 256, 256, g_bayern_2k[m].m1);
                    sceGuTexImage(2, 128, 128, 128, g_bayern_2k[m].m2);
                    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6 * 6 * 6, 0, g_2k_verts[m]);
                }
                /* Mikro-Detail-Terrain-Pass (Wald, Fels & Wasserkräuselung im Tiefflug) */
                if (g_micro_tex && 1.15f - cam_dist > 0.0f) {
                    sceGuEnable(GU_BLEND);
                    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
                    sceGuTexMode(GU_PSM_8888, 0, 0, 1);
                    sceGuTexImage(0, 128, 128, 128, g_micro_tex);
                    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
                    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
                    for (int m = 0; m != 16; ++m) {
                        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6 * 6 * 6, 0, g_2k_verts[m]);
                    }
                    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
                    sceGuDisable(GU_BLEND);
                }
            }
            sceGuDisable(GU_TEXTURE_2D);
        }

        if (g_opt_sun_on && g_night_loaded && g_night_tile) {
            sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0x00FFFFFF);
            sceGuTexMode(GU_PSM_8888, 0, 0, 1); sceGuTexImage(0, 512, 256, 512, g_night_tile);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 64 * 128 * 6, 0, g_night_verts);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
            sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_BLEND);
        }

        /* 3D-Wahrzeichen & Bauten (Burg Burghausen, Haiming Inn-Staustufe, Muenchen, Watzmann, Zugspitze) */
        if (1.35f - cam_dist > 0.0f) {
            const float lm[6][4] = {
                {12.831f, 48.157f, 0.0028f, 0xFF88AACC}, /* Burg zu Burghausen (1051m) */
                {12.825f, 48.214f, 0.0018f, 0xFFCCCCCC}, /* Haiming Inn-Bruecke / Ortskern */
                {11.555f, 48.174f, 0.0042f, 0xFFEEEEEE}, /* Muenchen Olympiaturm */
                {11.573f, 48.138f, 0.0025f, 0xFF5577AA}, /* Muenchen Frauenkirche */
                {12.922f, 47.554f, 0.0038f, 0xFF00D8FF}, /* Watzmann Gipfelkreuz (2713m) */
                {10.985f, 47.421f, 0.0042f, 0xFF00D8FF}  /* Zugspitze Gipfel (2962m) */
            };
            LineVertex *bv = (LineVertex *)sceGuGetMemory(6 * 8 * sizeof(LineVertex));
            int bi = 0;
            for (int k = 0; k != 6; ++k) {
                float r0 = eval_3d_relief_radius(lm[k][0], lm[k][1]);
                float r1 = r0 + lm[k][2];
                float d = 0.008f;
                float c0[4][2] = { {lm[k][0]-d,lm[k][1]-d}, {lm[k][0]+d,lm[k][1]-d}, {lm[k][0]+d,lm[k][1]+d}, {lm[k][0]-d,lm[k][1]+d} };
                for (int e = 0; e != 4; ++e) {
                    bv[bi].color = (uint32_t)lm[k][3]; lonlat_to_xyz(c0[e][0], c0[e][1], r0, &bv[bi].x, &bv[bi].y, &bv[bi].z); bi++;
                    bv[bi].color = 0xFFFFFFFFu;         lonlat_to_xyz(c0[e][0], c0[e][1], r1, &bv[bi].x, &bv[bi].y, &bv[bi].z); bi++;
                }
            }
            sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, bi, 0, bv);
        }

        float iss_lat = 51.6f * sinf(iss_phase * (M_PI / 180.0f));
        float iss_lon = fmodf(iss_phase * 0.92f + 180.0f, 360.0f) - 180.0f;
        if (g_opt_iss) {
            LineVertex *orb = (LineVertex *)sceGuGetMemory(97 * sizeof(LineVertex));
            for (int k = 0; k != 97; ++k) {
                float ph = ((float)k / 96.0f) * 360.0f;
                float ilat = 51.6f * sinf(ph * (M_PI / 180.0f));
                float ilon = iss_lon - (iss_phase - ph) * 0.92f;
                orb[k].color = 0xAA00FFAAu;
                lonlat_to_xyz(ilon, ilat, 1.064f, &orb[k].x, &orb[k].y, &orb[k].z);
            }
            sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 97, 0, orb);
        }

        draw_yellow_poly(B_DE, 10); draw_yellow_poly(B_ALPS, 6);
        sceGuDisable(GU_FOG);
        sceGuFinish(); sceGuSync(0, 0);

        g_hud_fb = (uint32_t *)(0x44000000u + (uint32_t)fbp0);

        if (g_opt_labels) {
            for (int i = 0; i != G_LABEL_COUNT; ++i) {
                if (cam_dist - G_LABELS[i].min_dist > 0.0f) continue;
                float rlo = (G_LABELS[i].lon - cam_lon) * (M_PI / 180.0f);
                float rla = G_LABELS[i].lat * (M_PI / 180.0f), cla = cam_lat * (M_PI / 180.0f);
                float x1 = cosf(rla) * sinf(rlo);
                float y1 = sinf(rla) * cosf(cla) - cosf(rla) * cosf(rlo) * sinf(cla);
                float z1 = sinf(rla) * sinf(cla) + cosf(rla) * cosf(rlo) * cosf(cla);
                if (z1 - 0.15f > 0.0f) {
                    float tr = tilt_deg * (M_PI / 180.0f);
                    float y2 = y1 * cosf(tr) + z1 * sinf(tr);
                    float z2 = cam_dist - (-y1 * sinf(tr) + z1 * cosf(tr));
                    if (z2 - 0.02f > 0.0f) {
                        float f = 1.0f / tanf(23.0f * (M_PI / 180.0f));
                        float asp = (float)vp_w / 240.0f;
                        int sx2 = vp_x + (vp_w / 2) + (int)((x1 * f / (asp * z2)) * (vp_w * 0.5f));
                        int sy2 = 16 + 120 - (int)((y2 * f / z2) * 120.0f);
                        if (sx2 - vp_x > 0 && 470 - sx2 > 0 && sy2 - 18 > 0 && 250 - sy2 > 0) {
                            uint32_t col = (G_LABELS[i].min_dist == 1.25f) ? 0xFFFFCC66u : 0xFFFFFFFFu;
                            hud_rect(sx2 - 1, sy2 - 1, 3, 3, col);
                            hud_text(sx2 + 4, sy2 - 3, G_LABELS[i].name, col);
                        }
                    }
                }
            }
        }

        /* F-16 Cockpit-HUD im Flugsimulator-Modus */
        if (g_flight_sim) {
            int midx = vp_x + (vp_w / 2), midy = 136;
            uint32_t hcol = 0xFF00FF44u;
            hud_line(midx - 36, midy, midx - 10, midy, hcol);
            hud_line(midx + 10, midy, midx + 36, midy, hcol);
            hud_line(midx - 10, midy, midx - 5, midy + 5, hcol);
            hud_line(midx + 10, midy, midx + 5, midy + 5, hcol);
            int p_off = (int)((tilt_deg - 45.0f) * 1.5f);
            hud_line(midx - 24, midy + p_off - 16, midx + 24, midy + p_off - 16, hcol);
            hud_line(midx - 24, midy + p_off + 16, midx + 24, midy + p_off + 16, hcol);
            char alt_s[24], spd_s[24];
            snprintf(alt_s, sizeof(alt_s), "ALT %dm", (int)((cam_dist - 1.0f) * 6371000.0f));
            snprintf(spd_s, sizeof(spd_s), "MACH 1.4");
            hud_text(vp_x + 12, 128, spd_s, hcol);
            hud_text(412, 128, alt_s, hcol);
        }

        hud_rect(0, 0, 480, 16, 0xFFE6E6E6);
        hud_text(6, 4, "Datei  Bearbeiten  Ansicht  Tools  Hinzufuegen  Hilfe", 0xFF1A1A1A);
        hud_text(320, 4, "[ULTIMATE v20.0]", 0xFF147A28);

        if (g_show_sidebar) {
            hud_panel(0, 16, 132, 240, 0xFFF4F4F4, 0xFFAAAAAA);
            hud_rect(1, 17, 130, 13, 0xFFD8E4F4); hud_text(6, 20, "v Suchen [L+Tri]", 0xFF1B4B8A);
            hud_panel(6, 33, 120, 14, 0xFFFFFFFF, 0xFF888888); hud_text(9, 36, "Orbit Fly-To", 0xFF222222);

            hud_rect(1, 52, 130, 13, 0xFFD8E4F4); hud_text(6, 55, "v Orte", 0xFF1B4B8A);
            hud_text(10, 68, "[x] Meine Orte", 0xFF111111);
            for (int f = 0; f != g_xml_doc.file_count && 4 - f > 0; ++f) {
                int fy = 80 + f * 12;
                if (f == g_xml_doc.cur_file) hud_rect(8, fy - 1, 118, 10, 0xFFCFE4FF);
                char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 15); fn_s[15] = 0;
                hud_text(12, fy, fn_s, 0xFF222222);
            }

            hud_rect(1, 132, 130, 13, 0xFFD8E4F4); hud_text(6, 135, "v Ebenen", 0xFF1B4B8A);
            hud_text(10, 148, "[x] Mikro-Terrain", 0xFF147A28);
            hud_text(10, 160, "[x] 3D-Wahrzeichen", 0xFF147A28);
            hud_text(10, 172, "[x] Sky-Dome & Fog", 0xFF111111);
            hud_text(10, 184, g_flight_sim ? "[x] Cockpit-HUD" : "[ ] Flugsimulator", 0xFF111111);

            hud_text(6, 208, "[START] Optionen...", 0xFF1B4B8A);
            hud_text(6, 220, "[L+Tri] Orbit Fly-To", 0xFF1B4B8A);
            hud_text(6, 232, "[SEL] Seitenleiste", 0xFF444444);
        }

        int cx = 460, cy = 34;
        hud_rect(cx - 12, cy - 12, 25, 25, 0xAA222222);
        float crad = -cam_lon * (M_PI / 180.0f);
        int nx = cx + (int)(sinf(crad) * 9.0f), ny = cy - (int)(cosf(crad) * 9.0f);
        hud_line(cx, cy, nx, ny, 0xFF3333FF); hud_text(nx - 3, ny - 4, "N", 0xFFFFFFFF);
        if (ruler_on) { char ds[32]; snprintf(ds, sizeof(ds), "Lineal: %.2f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat)); hud_text(vp_x + 8, 22, ds, 0xFF00FFFF); }

        if (show_options) {
            hud_panel(54, 26, 372, 214, 0xFFF0F0F0, 0xFF3366AA);
            hud_rect(55, 27, 370, 14, 0xFF3366AA);
            hud_text(62, 30, "Google Earth - Ultimate Hardware Limit v20.0", 0xFFFFFFFF);
            const char *opts[6] = {
                g_opt_rtc_sun ? "1. PSP-Systemuhr (RTC): [ AKTIV (Echtzeit-Sonne & ISS) ]" : "1. PSP-Systemuhr (RTC): [ Manuell ([L + Links/Rechts]) ]",
                g_opt_iss     ? "2. ISS Live-Position:   [ AKTIV (408 km Umlaufbahn) ]" : "2. ISS Live-Position:   [ AUS ]",
                g_opt_labels  ? "3. 3D-Orts- & Gipfel:   [ AKTIV (Haiming, Watzmann, Inn) ]" : "3. 3D-Orts- & Gipfel:   [ AUS ]",
                g_opt_relief  ? "4. SRTM 3D-Hoehenmodell:[ AKTIV (Alpen & Welt-Topografie) ]" : "4. SRTM 3D-Hoehenmodell:[ AUS ]",
                g_opt_sun_on  ? "5. Tag/Nacht-Schatten:  [ AKTIV (Black Marble + Glint) ]" : "5. Tag/Nacht-Schatten:  [ AUS ]",
                g_flight_sim  ? "6. Tools->Flugsim:      [ GESTARTET (F-16 Cockpit HUD) ]" : "6. Tools->Flugsim:      [ Aus ]"
            };
            for (int i = 0; i != 6; ++i) {
                int oy = 52 + i * 22;
                if (i == opt_cur) hud_rect(62, oy - 3, 356, 15, 0xFFCFE4FF);
                hud_text(68, oy, opts[i], (i == opt_cur) ? 0xFF003388 : 0xFF111111);
            }
            hud_text(64, 198, g_status_msg, 0xFF1B4B8A);
            hud_text(64, 220, "[Hoch/Runter] Waehlen   [X] Sofort umschalten   [O/START] Ok", 0xFF444444);
        }

        hud_rect(0, 256, 480, 16, 0xFF14100C);
        float sight_km = (cam_dist - 1.0f) * 6371.0f;
        char sbar[72];
        int lad = (int)fabsf(cam_lat), lam = (int)((fabsf(cam_lat) - lad) * 60.0f);
        float las = ((fabsf(cam_lat) - lad) * 60.0f - lam) * 60.0f;
        int lod = (int)fabsf(cam_lon), lom = (int)((fabsf(cam_lon) - lod) * 60.0f);
        float los = ((fabsf(cam_lon) - lod) * 60.0f - lom) * 60.0f;
        snprintf(sbar, sizeof(sbar), "%d deg %02d'%04.1f\"%c %d deg %02d'%04.1f\"%c | Hoehe 430m | Sicht %.1fkm",
                 lad, lam, las, cam_lat >= 0 ? 'N' : 'S', lod, lom, los, cam_lon >= 0 ? 'O' : 'W', sight_km);
        hud_text(6, 260, sbar, 0xFFDDDDDD);

        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
    }
    for (int i = 0; i != 32; ++i) { if (g_globe_tiles[i].m0) free(g_globe_tiles[i].m0); if (g_globe_tiles[i].m1) free(g_globe_tiles[i].m1); if (g_globe_tiles[i].m2) free(g_globe_tiles[i].m2); }
    for (int i = 0; i != 16; ++i) { if (g_bayern_2k[i].m0) free(g_bayern_2k[i].m0); if (g_bayern_2k[i].m1) free(g_bayern_2k[i].m1); if (g_bayern_2k[i].m2) free(g_bayern_2k[i].m2); }
    if (g_night_tile) free(g_night_tile);
    if (g_micro_tex) free(g_micro_tex);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
