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
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 19, 0);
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
static uint32_t  *g_night_tile = NULL;
static uint32_t  *g_cloud_tex  = NULL;
static uint8_t   *g_dem_data     = NULL;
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

/* 3D-Labels & Fly-To Datenbank (Staedte, Alpengipfel, Fluesse & Weltmetropolen) */
typedef struct { const char *name; float lat, lon; int alt_m; float min_dist; uint32_t col; } GeoLabel;
static const GeoLabel G_LABELS[] = {
    { "Haiming (Inn)",        48.212f,  12.822f,  430, 1.45f, 0xFF55FFFF },
    { "Burghausen (Burg)",    48.165f,  12.831f,  420, 1.38f, 0xFF88FFFF },
    { "Altoetting",           48.226f,  12.677f,  403, 1.35f, 0xFFFFFFFF },
    { "Inn-Salzach-Spitz",    48.204f,  12.931f,  355, 1.30f, 0xFFFFCC66 },
    { "Chiemsee",             47.880f,  12.450f,  518, 1.55f, 0xFFFFBB44 },
    { "Watzmann (2713m)",     47.554f,  12.922f, 2713, 1.55f, 0xFF99EEFF },
    { "Salzburg",             47.809f,  13.055f,  424, 1.65f, 0xFFFFFFFF },
    { "Muenchen",             48.137f,  11.576f,  519, 2.10f, 0xFFFFFFFF },
    { "Zugspitze (2962m)",    47.421f,  10.985f, 2962, 1.85f, 0xFF99EEFF },
    { "Grossglockner (3798m)",47.074f,  12.694f, 3798, 1.85f, 0xFF99EEFF },
    { "Wien",                 48.208f,  16.373f,  171, 2.40f, 0xFFFFFFFF },
    { "Berlin",               52.520f,  13.405f,   34, 2.80f, 0xFFFFFFFF },
    { "Paris",                48.856f,   2.352f,   35, 3.10f, 0xFFFFFFFF },
    { "Rom",                  41.902f,  12.496f,   21, 3.10f, 0xFFFFFFFF },
    { "London",               51.507f,  -0.127f,   11, 3.10f, 0xFFFFFFFF },
    { "Madrid",               40.416f,  -3.703f,  667, 3.10f, 0xFFFFFFFF },
    { "Athen",                37.983f,  23.727f,   70, 3.10f, 0xFFFFFFFF },
    { "Kairo",                30.044f,  31.235f,   23, 3.40f, 0xFFFFFFFF },
    { "New York",             40.712f, -74.006f,   10, 3.80f, 0xFFFFFFFF },
    { "San Francisco",        37.774f,-122.419f,   16, 3.80f, 0xFFFFFFFF },
    { "Rio de Janeiro",      -22.906f, -43.172f,    5, 3.80f, 0xFFFFFFFF },
    { "Tokio",                35.676f, 139.650f,   40, 3.80f, 0xFFFFFFFF },
    { "Mount Everest (8848m)",27.988f,  86.925f, 8848, 3.20f, 0xFF99EEFF },
    { "Sydney",              -33.868f, 151.209f,    3, 3.80f, 0xFFFFFFFF }
};
#define NUM_LABELS (int)(sizeof(G_LABELS) / sizeof(G_LABELS[0]))

static int g_net_mode       = 0;
static int g_is_online      = 0;
static int g_opt_rtc_sun    = 1; /* 1 = Echte PSP-Systemuhr (RTC) Sonne, 0 = Manuell */
static int g_opt_sun_on     = 1;
static int g_opt_relief     = 1;
static int g_opt_labels     = 1;
static int g_opt_iss        = 1;
static int g_show_sidebar   = 1;
static int g_flight_sim     = 0;
static char g_status_msg[48] = "World Data & Live Telemetry v19.0";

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
static void build_mip_tile_565(MipTile565 *mt, const uint16_t *lin512, uint16_t *tmp256, uint16_t *tmp128) {
    mt->m0 = (uint16_t *)memalign(16, 512 * 512 * 2);
    mt->m1 = (uint16_t *)memalign(16, 256 * 256 * 2);
    mt->m2 = (uint16_t *)memalign(16, 128 * 128 * 2);
    if (!mt->m0 || !mt->m1 || !mt->m2) return;
    swizzle_16(mt->m0, lin512, 512, 512);
    for (int y = 0; y != 256; ++y)
        for (int x = 0; x != 256; ++x) {
            uint16_t a = lin512[(y*2)*512 + x*2], b = lin512[(y*2+1)*512 + x*2 + 1];
            tmp256[y*256 + x] = (((((a>>11)&31)+((b>>11)&31))>>1) << 11) | (((((a>>5)&63)+((b>>5)&63))>>1) << 5) | (((a&31)+(b&31))>>1);
        }
    swizzle_16(mt->m1, tmp256, 256, 256);
    for (int y = 0; y != 128; ++y)
        for (int x = 0; x != 128; ++x) {
            uint16_t a = tmp256[(y*2)*256 + x*2], b = tmp256[(y*2+1)*256 + x*2 + 1];
            tmp128[y*128 + x] = (((((a>>11)&31)+((b>>11)&31))>>1) << 11) | (((((a>>5)&63)+((b>>5)&63))>>1) << 5) | (((a&31)+(b&31))>>1);
        }
    swizzle_16(mt->m2, tmp128, 128, 128);
}
static inline float vfpu_dot3(float ax, float ay, float az, float bx, float by, float bz) {
    float res;
    __asm__ volatile (
        "mtv %1, S000\n\t" "mtv %2, S001\n\t" "mtv %3, S002\n\t"
        "mtv %4, S010\n\t" "mtv %5, S011\n\t" "mtv %6, S012\n\t"
        "vdot.t S020, C000, C010\n\t" "mfv %0, S020\n\t"
        : "=r"(res) : "r"(ax), "r"(ay), "r"(az), "r"(bx), "r"(by), "r"(bz)
    );
    return res;
}

static int query_dem_elevation_m(float lon, float lat) {
    if (!g_dem_data) return 430;
    int x = (int)(((lon + 180.0f) / 360.0f) * 511.0f);
    int y = (int)(((90.0f - lat) / 180.0f) * 255.0f);
    if (0 - x > 0) x = 0;
    if (x - 511 > 0) x = 511;
    if (0 - y > 0) y = 0;
    if (y - 255 > 0) y = 255;
    return (int)((g_dem_data[y * 512 + x] / 255.0f) * 9000.0f);
}

static float compute_rtc_sun_lon(char *time_str, size_t max_len) {
    pspTime t;
    if (sceRtcGetCurrentClockUtc(&t, 0) == 0) {
        float utc_hours = (float)t.hour + ((float)t.minutes / 60.0f) + ((float)t.seconds / 3600.0f);
        pspTime loc;
        if (sceRtcGetCurrentClockLocalTime(&loc) == 0)
            snprintf(time_str, max_len, "%02d:%02d:%02d", loc.hour, loc.minutes, loc.seconds);
        else
            snprintf(time_str, max_len, "%02d:%02d UTC", t.hour, t.minutes);
        float slon = (12.0f - utc_hours) * 15.0f;
        while (slon - 180.0f > 0.0f) slon -= 360.0f;
        while (-180.0f - slon > 0.0f) slon += 360.0f;
        return slon;
    }
    snprintf(time_str, max_len, "RTC Live");
    return -22.0f;
}

static void update_network_auto_status(void) {
    if (g_net_mode == 2) { g_is_online = 0; snprintf(g_status_msg, sizeof(g_status_msg), "OFFLINE: 4K + Oberbayern 2K + DEM"); return; }
    if (sceWlanGetSwitchState() == 1) {
        int state = 0; sceNetApctlGetState(&state);
        if (state == PSP_NET_APCTL_STATE_GOT_IP || g_net_mode == 1) {
            g_is_online = 1; snprintf(g_status_msg, sizeof(g_status_msg), "ONLINE: WLAN aktiv + Live-Telemetrie"); return;
        }
    }
    g_is_online = 0;
    snprintf(g_status_msg, sizeof(g_status_msg), "AUTO-OFFLINE: DEM + 3D-Labels aktiv");
}

static void load_all_world_assets(void) {
    size_t tsz = 512 * 512 * 2;
    uint16_t *t512 = (uint16_t *)memalign(16, tsz);
    uint16_t *t256 = (uint16_t *)memalign(16, 256 * 256 * 2);
    uint16_t *t128 = (uint16_t *)memalign(16, 128 * 128 * 2);

    SceUID fd = sceIoOpen("ms0:/EARTH/hd_globe.bin", PSP_O_RDONLY, 0);
    if (fd >= 0 && t512 && t256 && t128) {
        int ok = 0;
        for (int i = 0; i != 32; ++i) if (sceIoRead(fd, t512, tsz) == (int)tsz) { build_mip_tile_565(&g_globe_tiles[i], t512, t256, t128); ok++; }
        sceIoClose(fd);
        if (ok == 32) g_hd_loaded = 1;
    }
    SceUID mfd = sceIoOpen("ms0:/EARTH/oberbayern_2k.bin", PSP_O_RDONLY, 0);
    if (mfd >= 0 && t512 && t256 && t128) {
        int ok = 0;
        for (int i = 0; i != 16; ++i) if (sceIoRead(mfd, t512, tsz) == (int)tsz) { build_mip_tile_565(&g_bayern_2k[i], t512, t256, t128); ok++; }
        sceIoClose(mfd);
        if (ok == 16) g_2k_loaded = 1;
    }
    if (t512) free(t512);
    if (t256) free(t256);
    if (t128) free(t128);

    g_dem_data = (uint8_t *)memalign(16, 512 * 256);
    SceUID dfd = sceIoOpen("ms0:/EARTH/dem_world.bin", PSP_O_RDONLY, 0);
    if (dfd >= 0 && g_dem_data) { sceIoRead(dfd, g_dem_data, 512 * 256); sceIoClose(dfd); }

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
    sceKernelDcacheWritebackInvalidateAll();
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f), rlat = lat * (M_PI / 180.0f);
    *ox = r * cosf(rlat) * sinf(rlon);
    *oy = r * sinf(rlat);
    *oz = r * cosf(rlat) * cosf(rlon);
}

static float eval_dem_radius(float lon, float lat) {
    if (!g_opt_relief) return 1.0f;
    float elev_m = (float)query_dem_elevation_m(lon, lat);
    return 1.0f + (elev_m / 9000.0f) * 0.018f;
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
        return 0xFF000000u | ((uint32_t)(uint8_t)(40.0f + t * 65.0f) << 16) | ((uint32_t)(uint8_t)(26.0f + t * 90.0f) << 8) | (uint8_t)(34.0f + t * 150.0f);
    }
    return 0xFF241812u;
}

static void update_world_mesh(float sun_deg, float cam_lon, float cam_lat) {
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
                        float nx, ny, nz, rad = eval_dem_radius(lons[k], lats[k]);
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
    for (int my = 0; my != 4; ++my) {
        float tlat0 = m_lat0 + ((float)my / 4.0f) * (m_lat1 - m_lat0), tlat1 = m_lat0 + ((float)(my + 1) / 4.0f) * (m_lat1 - m_lat0);
        for (int mx = 0; mx != 4; ++mx) {
            int midx = my * 4 + mx;
            float tlon0 = m_lon0 + ((float)mx / 4.0f) * (m_lon1 - m_lon0), tlon1 = m_lon0 + ((float)(mx + 1) / 4.0f) * (m_lon1 - m_lon0);
            int mv = 0;
            for (int r = 0; r != 6; ++r) {
                float lat0 = tlat0 + ((float)r / 6.0f) * (tlat1 - tlat0), lat1 = tlat0 + ((float)(r + 1) / 6.0f) * (tlat1 - tlat0);
                float v0 = (float)r / 6.0f, v1 = (float)(r + 1) / 6.0f;
                for (int c = 0; c != 6; ++c) {
                    float lon0 = tlon0 + ((float)c / 6.0f) * (tlon1 - tlon0), lon1 = tlon0 + ((float)(c + 1) / 6.0f) * (tlon1 - tlon0);
                    float u0 = (float)c / 6.0f, u1 = (float)(c + 1) / 6.0f;
                    float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
                    float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                    EarthVertex q[4];
                    for (int k = 0; k != 4; ++k) {
                        float nx, ny, nz, rad = eval_dem_radius(lons[k], lats[k]) + 0.0012f;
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
                float nx, ny, nz, rad = eval_dem_radius(lons[k], lats[k]);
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

static void osk_flyto_search(float *fly_lat, float *fly_lon, float *fly_dist, int *fly_active) {
    unsigned short intext[36] = {0}, outtext[36] = {0}, desc[36] = {0};
    const char *d = "Fly-To Ort (z.B. Watzmann, Tokio, Rom, Haiming):";
    const char *def = "Watzmann";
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
        for (int i = 0; i != NUM_LABELS; ++i) {
            if (strncasecmp(G_LABELS[i].name, buf, strlen(buf)) == 0) {
                *fly_lat = G_LABELS[i].lat; *fly_lon = G_LABELS[i].lon; *fly_dist = 1.12f; *fly_active = 1;
                snprintf(g_status_msg, sizeof(g_status_msg), "Fly-To: %s", G_LABELS[i].name);
                return;
            }
        }
        float la = 0, lo = 0;
        if (sscanf(buf, "%f,%f", &la, &lo) == 2) {
            *fly_lat = la; *fly_lon = lo; *fly_dist = 1.15f; *fly_active = 1;
            snprintf(g_status_msg, sizeof(g_status_msg), "Fly-To: %.2f, %.2f", la, lo);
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

    char rtc_str[20] = "RTC Live";
    float sun_deg = compute_rtc_sun_lon(rtc_str, sizeof(rtc_str)), cloud_rot = 0.0f, iss_phase = 0.0f;
    float cam_lon = 12.82f, cam_lat = 48.21f, cam_dist = 2.65f, tilt_deg = 0.0f;
    load_all_world_assets();
    update_network_auto_status();
    update_world_mesh(sun_deg, cam_lon, cam_lat);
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

    int ruler_on = 0, show_options = 0, show_flyto = 0, opt_cur = 0, fly_cur = 0, net_tick = 0, fly_active = 0;
    float ruler_lon = 12.82f, ruler_lat = 48.21f, fly_lat = 48.21f, fly_lon = 12.82f, fly_dist = 1.15f;
    void *fbp0 = (void *)0x0;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (++net_tick == 60) {
            net_tick = 0;
            update_network_auto_status();
            if (g_opt_rtc_sun) { sun_deg = compute_rtc_sun_lon(rtc_str, sizeof(rtc_str)); update_world_mesh(sun_deg, cam_lon, cam_lat); }
        }
        if (pr & PSP_CTRL_START) { show_options ^= 1; show_flyto = 0; }
        if (pr & PSP_CTRL_SQUARE && !show_options) { show_flyto ^= 1; }
        if (pr & PSP_CTRL_SELECT && !show_options && !show_flyto) g_show_sidebar ^= 1;

        if (show_flyto) {
            if (pr & PSP_CTRL_UP) fly_cur = (fly_cur + NUM_LABELS - 1) % NUM_LABELS;
            if (pr & PSP_CTRL_DOWN) fly_cur = (fly_cur + 1) % NUM_LABELS;
            if (pr & PSP_CTRL_CROSS) {
                fly_lat = G_LABELS[fly_cur].lat; fly_lon = G_LABELS[fly_cur].lon; fly_dist = 1.12f; fly_active = 1;
                snprintf(g_status_msg, sizeof(g_status_msg), "Fly-To: %s", G_LABELS[fly_cur].name);
                show_flyto = 0;
            }
            if (pr & PSP_CTRL_TRIANGLE) { show_flyto = 0; osk_flyto_search(&fly_lat, &fly_lon, &fly_dist, &fly_active); }
            if (pr & PSP_CTRL_CIRCLE) show_flyto = 0;
        } else if (show_options) {
            if (pr & PSP_CTRL_UP) opt_cur = (opt_cur + 5) % 6;
            if (pr & PSP_CTRL_DOWN) opt_cur = (opt_cur + 1) % 6;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (opt_cur == 0) { g_net_mode = (g_net_mode + 1) % 3; update_network_auto_status(); }
                else if (opt_cur == 1) { g_opt_rtc_sun ^= 1; if (g_opt_rtc_sun) sun_deg = compute_rtc_sun_lon(rtc_str, sizeof(rtc_str)); update_world_mesh(sun_deg, cam_lon, cam_lat); }
                else if (opt_cur == 2) { g_opt_relief ^= 1; update_world_mesh(sun_deg, cam_lon, cam_lat); }
                else if (opt_cur == 3) g_opt_labels ^= 1;
                else if (opt_cur == 4) g_opt_iss ^= 1;
                else if (opt_cur == 5) { g_flight_sim ^= 1; if (g_flight_sim) { tilt_deg = 48.0f; cam_dist = 1.10f; } else tilt_deg = 0.0f; }
            }
            if (pr & PSP_CTRL_CIRCLE) show_options = 0;
        } else {
            float spd = (cam_dist - 1.012f) * 1.15f; if (0.005f - spd > 0.0f) spd = 0.005f;
            int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128, need_light = 0;
            if (fly_active) {
                cam_lat += (fly_lat - cam_lat) * 0.09f;
                cam_lon += (fly_lon - cam_lon) * 0.09f;
                cam_dist += (fly_dist - cam_dist) * 0.08f;
                need_light = 1;
                if (fabsf(fly_lat - cam_lat) - 0.02f != 0.0f && 0.02f - fabsf(fly_lat - cam_lat) > 0.0f && 0.02f - fabsf(fly_lon - cam_lon) > 0.0f) fly_active = 0;
            } else if (g_flight_sim) {
                cam_lat += 0.032f; need_light = 1;
                if (abs(ax) - 25 > 0) cam_lon += ((float)ax / 128.0f) * 0.055f;
                if (abs(ay) - 25 > 0) { tilt_deg -= ((float)ay / 128.0f) * 0.8f; if (15.0f - tilt_deg > 0.0f) tilt_deg = 15.0f; if (tilt_deg - 65.0f > 0.0f) tilt_deg = 65.0f; }
            } else if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.2f; if (tilt_deg - 62.0f > 0.0f) tilt_deg = 62.0f; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.2f; if (0.0f - tilt_deg > 0.0f) tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { g_opt_rtc_sun = 0; sun_deg -= 3.5f; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_RIGHT) { g_opt_rtc_sun = 0; sun_deg += 3.5f; need_light = 1; }
                if (pr & PSP_CTRL_TRIANGLE) osk_flyto_search(&fly_lat, &fly_lon, &fly_dist, &fly_active);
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
            if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.032f * (cam_dist - 1.012f); if (1.020f - cam_dist > 0.0f) cam_dist = 1.020f; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.032f * (cam_dist - 1.012f); if (cam_dist - 4.20f > 0.0f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_RTRIGGER) { fly_cur = (fly_cur + 1) % NUM_LABELS; fly_lat = G_LABELS[fly_cur].lat; fly_lon = G_LABELS[fly_cur].lon; fly_dist = 1.12f; fly_active = 1; }
            if (need_light) update_world_mesh(sun_deg, cam_lon, cam_lat);
        }
        cloud_rot += 0.025f;
        iss_phase += 0.08f;

        sceGuStart(GU_DIRECT, g_gu_list);
        sceGuClearColor(0xFF0A0604); sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        int vp_x = g_show_sidebar ? 132 : 0;
        int vp_w = g_show_sidebar ? 348 : 480;
        sceGuViewport(2048 - 240 + vp_x + (vp_w / 2), 2048 - 136 + 16 + 120, vp_w, 240);
        sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
        sceGumPerspective(46.0f, (float)vp_w / 240.0f, 0.006f, 25.0f);
        sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
        ScePspFVector3 eye = { 0.0f, 0.0f, cam_dist }, at = { 0.0f, 0.0f, 0.0f }, up = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &at, &up);
        sceGumRotateX(-tilt_deg * (M_PI / 180.0f));
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        sceGumRotateX(cam_lat * (M_PI / 180.0f));
        sceGumRotateY(-cam_lon * (M_PI / 180.0f));

        LineVertex *stars = (LineVertex *)sceGuGetMemory(300 * sizeof(LineVertex));
        for (int st = 0; st != 300; ++st) {
            float slon = (float)((st * 73) % 360) - 180.0f;
            float slat = !(st & 1) ? (slon * 0.35f + (float)((st * 19) % 26) - 13.0f) : ((float)((st * 41) % 180) - 90.0f);
            stars[st].color = !(st & 1) ? 0xFFAAC4E8 : 0xFFFFFFFF;
            lonlat_to_xyz(slon, slat, 10.5f, &stars[st].x, &stars[st].y, &stars[st].z);
        }
        sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 300, 0, stars);

        if (g_opt_bloom) {
            sceGuEnable(GU_BLEND);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0x00FFFFFF);
            sceGumPushMatrix(); sceGumLoadIdentity();
            float rim_r = 1.0f / cosf(asinf(1.0f / cam_dist));
            if (rim_r - 1.04f > 0.0f) rim_r = 1.04f;
            LineVertex *halo = (LineVertex *)sceGuGetMemory(146 * sizeof(LineVertex));
            for (int k = 0; k != 73; ++k) {
                float ang = ((float)k / 72.0f) * 2.0f * M_PI;
                float ca = cosf(ang), sa = sinf(ang);
                halo[k*2].color   = 0xCCFFAE44; halo[k*2].x   = (rim_r * 0.985f) * ca; halo[k*2].y   = (rim_r * 0.985f) * sa; halo[k*2].z   = -0.02f;
                halo[k*2+1].color = 0x00FF5508; halo[k*2+1].x = (rim_r * 1.080f) * ca; halo[k*2+1].y = (rim_r * 1.080f) * sa; halo[k*2+1].z = -0.02f;
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 146, 0, halo);
            sceGumPopMatrix();
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
            sceGuDisable(GU_BLEND);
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

        if (g_opt_clouds && g_cloud_tex) {
            sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_8888, 0, 0, 1); sceGuTexImage(0, 512, 256, 512, g_cloud_tex);
            sceGuTexFilter(GU_LINEAR, GU_LINEAR);

            sceGumPushMatrix();
            sceGumRotateY((cloud_rot - sinf(sun_deg * (M_PI / 180.0f)) * 1.4f) * (M_PI / 180.0f));
            ScePspFVector3 csc = { 0.991f, 0.991f, 0.991f };
            sceGumScale(&csc);
            sceGuTexEnvColor(0x55000000u);
            sceGuTexFunc(GU_TFX_BLEND, GU_TCC_RGBA);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 64 * 128 * 6, 0, g_cloud_verts);
            sceGumPopMatrix();

            sceGumPushMatrix();
            sceGumRotateY(cloud_rot * (M_PI / 180.0f));
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 64 * 128 * 6, 0, g_cloud_verts);
            sceGumPopMatrix();

            sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_BLEND);
        }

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

            LineVertex *iss_pt = (LineVertex *)sceGuGetMemory(2 * sizeof(LineVertex));
            iss_pt[0].color = 0xFF00FF00u; lonlat_to_xyz(iss_lon, iss_lat, 1.003f, &iss_pt[0].x, &iss_pt[0].y, &iss_pt[0].z);
            iss_pt[1].color = 0xFFFFFFFFu; lonlat_to_xyz(iss_lon, iss_lat, 1.064f, &iss_pt[1].x, &iss_pt[1].y, &iss_pt[1].z);
            sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, iss_pt);
        }

        if (g_opt_borders) { draw_yellow_poly(B_DE, 10); draw_yellow_poly(B_ALPS, 6); }

        for (int p = 0; p != g_xml_doc.pm_count; ++p) {
            LineVertex *pv = (LineVertex *)sceGuGetMemory(2 * sizeof(LineVertex));
            pv[0].color = 0xFF00D8FF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.003f, &pv[0].x, &pv[0].y, &pv[0].z);
            pv[1].color = 0xFF55FFFF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.032f, &pv[1].x, &pv[1].y, &pv[1].z);
            sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, pv);
        }
        sceGuFinish(); sceGuSync(0, 0);

        g_hud_fb = (uint32_t *)(0x44000000u + (uint32_t)fbp0);

        if (g_opt_labels) {
            for (int i = 0; i != g_db_count; ++i) {
                if (cam_dist - g_db[i].min_dist > 0.0f) continue;
                int sx2, sy2;
                if (project_3d_to_2d(g_db[i].lon, g_db[i].lat, 1.006f, cam_lon, cam_lat, cam_dist, tilt_deg, vp_x, vp_w, &sx2, &sy2)) {
                    uint32_t col = (g_db[i].type == 1) ? 0xFF88FFFFu : ((g_db[i].type == 2) ? 0xFFFFCC66u : 0xFFFFFFFFu);
                    hud_rect(sx2 - 1, sy2 - 1, 3, 3, col);
                    hud_text(sx2 + 4, sy2 - 3, g_db[i].name, col);
                }
            }
            if (g_opt_iss) {
                int ix, iy;
                if (project_3d_to_2d(iss_lon, iss_lat, 1.066f, cam_lon, cam_lat, cam_dist, tilt_deg, vp_x, vp_w, &ix, &iy)) {
                    hud_rect(ix - 2, iy - 2, 5, 5, 0xFF00FF00u);
                    hud_text(ix + 5, iy - 3, "ISS (408km)", 0xFF00FF00u);
                }
            }
        }

        hud_rect(0, 0, 480, 16, 0xFFE6E6E6);
        hud_text(6, 4, "Datei  Bearbeiten  Ansicht  Tools  Hinzufuegen  Hilfe", 0xFF1A1A1A);
        hud_text(326, 4, g_opt_rtc_sun ? "[RTC LIVE 4K]" : "[SILICON 4K]", 0xFF147A28);

        if (g_show_sidebar) {
            hud_panel(0, 16, 132, 240, 0xFFF4F4F4, 0xFFAAAAAA);
            hud_rect(1, 17, 130, 13, 0xFFD8E4F4); hud_text(6, 20, "v Suchen [L+Tri]", 0xFF1B4B8A);
            hud_panel(6, 33, 120, 14, 0xFFFFFFFF, 0xFF888888); hud_text(9, 36, g_db[db_cur].name, 0xFF222222);

            hud_rect(1, 52, 130, 13, 0xFFD8E4F4); hud_text(6, 55, "v Orte", 0xFF1B4B8A);
            hud_text(10, 68, "[x] Meine Orte", 0xFF111111);
            for (int f = 0; f != g_xml_doc.file_count && 4 - f > 0; ++f) {
                int fy = 80 + f * 12;
                if (f == g_xml_doc.cur_file) hud_rect(8, fy - 1, 118, 10, 0xFFCFE4FF);
                char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 15); fn_s[15] = 0;
                hud_text(12, fy, fn_s, 0xFF222222);
            }

            hud_rect(1, 132, 130, 13, 0xFFD8E4F4); hud_text(6, 135, "v Ebenen", 0xFF1B4B8A);
            hud_text(10, 148, g_opt_labels  ? "[x] 3D-Ortsnamen"  : "[ ] 3D-Ortsnamen", 0xFF147A28);
            hud_text(10, 160, g_opt_iss     ? "[x] ISS Live-Orbit": "[ ] ISS Live-Orbit", 0xFF147A28);
            hud_text(10, 172, g_opt_rtc_sun ? "[x] RTC Echtzeit"  : "[ ] RTC Echtzeit", 0xFF111111);
            hud_text(10, 184, g_opt_relief  ? "[x] SRTM 3D-Relief": "[ ] SRTM 3D-Relief", 0xFF111111);

            hud_text(6, 208, "[START] Optionen...", 0xFF1B4B8A);
            hud_text(6, 220, "[L+Tri] Fly-To DB", 0xFF1B4B8A);
            hud_text(6, 232, "[SEL] Seitenleiste", 0xFF444444);
        }

        int cx = 460, cy = 34;
        hud_rect(cx - 12, cy - 12, 25, 25, 0xAA222222);
        float crad = -cam_lon * (M_PI / 180.0f);
        int nx = cx + (int)(sinf(crad) * 9.0f), ny = cy - (int)(cosf(crad) * 9.0f);
        hud_line(cx, cy, nx, ny, 0xFF3333FF); hud_text(nx - 3, ny - 4, "N", 0xFFFFFFFF);
        if (ruler_on) { char ds[32]; snprintf(ds, sizeof(ds), "Lineal: %.2f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat)); hud_text(vp_x + 8, 22, ds, 0xFF00FFFF); }

        if (show_db) {
            hud_panel(64, 24, 352, 222, 0xFFF4F6FA, 0xFF3366AA);
            hud_rect(65, 25, 350, 14, 0xFF3366AA);
            hud_text(72, 28, "Google Earth - Fly-To Datenbank (Staedte, Gipfel & Fluesse)", 0xFFFFFFFF);
            int start = (db_cur / 12) * 12;
            for (int r = 0; r != 12 && start + r != g_db_count; ++r) {
                int idx = start + r, ry = 44 + r * 14;
                if (idx == db_cur) hud_rect(70, ry - 2, 340, 12, 0xFFCFE4FF);
                char line[56];
                snprintf(line, sizeof(line), "%-24s  %.2fN  %.2fE", g_db[idx].name, g_db[idx].lat, g_db[idx].lon);
                hud_text(74, ry, line, (idx == db_cur) ? 0xFF003388 : 0xFF111111);
            }
            hud_text(72, 216, "[Hoch/Runter] Ort   [X] Hinfliegen   [O] Schliessen", 0xFF444444);
        }

        if (show_options) {
            hud_panel(54, 26, 372, 214, 0xFFF0F0F0, 0xFF3366AA);
            hud_rect(55, 27, 370, 14, 0xFF3366AA);
            hud_text(62, 30, "Google Earth - Real-World Data v19.0 Optionen", 0xFFFFFFFF);
            const char *opts[6] = {
                g_opt_rtc_sun ? "1. PSP-Systemuhr (RTC): [ AKTIV (Echtzeit-Sonne & ISS) ]" : "1. PSP-Systemuhr (RTC): [ Manuell ([L + Links/Rechts]) ]",
                g_opt_iss     ? "2. ISS Live-Position:   [ AKTIV (408 km Umlaufbahn) ]" : "2. ISS Live-Position:   [ AUS ]",
                g_opt_labels  ? "3. 3D-Orts- & Gipfel:   [ AKTIV (Haiming, Watzmann, Inn) ]" : "3. 3D-Orts- & Gipfel:   [ AUS ]",
                g_opt_relief  ? "4. SRTM 3D-Hoehenmodell:[ AKTIV (Alpen & Welt-Topografie) ]" : "4. SRTM 3D-Hoehenmodell:[ AUS ]",
                g_opt_clouds  ? "5. 3D-Wolkenschatten:   [ AKTIV (Boden-Schatten + Layer) ]" : "5. 3D-Wolkenschatten:   [ AUS ]",
                g_flight_sim  ? "6. Tools->Flugsim:      [ GESTARTET ]" : "6. Tools->Flugsim:      [ Aus ]"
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
    if (g_cloud_tex) free(g_cloud_tex);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
