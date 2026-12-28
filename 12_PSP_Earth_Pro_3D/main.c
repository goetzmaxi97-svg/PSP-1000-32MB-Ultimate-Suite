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

PSP_MODULE_INFO("PSPEarthPro", 0, 17, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
static uint16_t *g_globe_tiles[32] = { NULL };
static uint16_t *g_night_tile      = NULL;
static uint16_t *g_bayern_tile     = NULL;
static uint16_t *g_ultra_tile      = NULL;
static uint32_t *g_cloud_tex       = NULL;
static int g_hd_loaded = 0, g_night_loaded = 0, g_bayern_loaded = 0, g_ultra_loaded = 0;

typedef struct { float u, v; uint32_t color; float x, y, z; } EarthVertex;
typedef struct { uint32_t color; float x, y, z; } LineVertex;

#define SEC_COLS 16
#define SEC_ROWS 16
#define VERTS_PER_SEC (SEC_ROWS * SEC_COLS * 6)
static EarthVertex __attribute__((aligned(16))) g_sec_verts[32][VERTS_PER_SEC];
static EarthVertex __attribute__((aligned(16))) g_night_verts[32][VERTS_PER_SEC];
static EarthVertex __attribute__((aligned(16))) g_cloud_verts[64 * 32 * 6];
static EarthVertex __attribute__((aligned(16))) g_bayern_verts[16 * 16 * 6];
static EarthVertex __attribute__((aligned(16))) g_ultra_verts[16 * 16 * 6];
static int g_cloud_vcount = 0;

static int g_net_mode     = 0;
static int g_is_online    = 0;
static int g_opt_dms      = 1;
static int g_opt_sun_on   = 1;
static int g_opt_relief   = 1; /* Echtes 3D-Gebirgs-Relief */
static int g_opt_clouds   = 1; /* 3D-Wolken-Layer */
static int g_opt_borders  = 1;
static int g_opt_atmo     = 1;
static int g_show_sidebar = 1;
static int g_flight_sim   = 0;
static char g_status_msg[48] = "Lade 4K HD + Black Marble + Haiming...";

static const float B_DE[][2]   = { {6.1f,51.8f},{8.6f,54.8f},{14.2f,53.9f},{14.8f,51.0f},{12.1f,50.3f},{13.8f,48.5f},{10.2f,47.5f},{7.6f,47.6f},{6.1f,49.5f},{6.1f,51.8f} };
static const float B_ALPS[][2] = { {6.0f,46.2f},{9.5f,47.5f},{13.8f,48.5f},{16.8f,48.0f},{13.6f,46.5f},{7.0f,45.8f} };

static void swizzle_texture_16(uint16_t *dst, const uint16_t *src, int w, int h) {
    int row_blocks = (w * 2) / 16;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int bx = (x * 2) / 16, by = y / 8;
            int ox = (x * 2) % 16, oy = y % 8;
            dst[((by * row_blocks + bx) * 128 + oy * 16 + ox) / 2] = src[y * w + x];
        }
    }
}
static void swizzle_texture_32(uint32_t *dst, const uint32_t *src, int w, int h) {
    int row_blocks = (w * 4) / 16;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int bx = (x * 4) / 16, by = y / 8;
            int ox = (x * 4) % 16, oy = y % 8;
            dst[((by * row_blocks + bx) * 128 + oy * 16 + ox) / 4] = src[y * w + x];
        }
    }
}

static void update_network_auto_status(void) {
    if (g_net_mode == 2) { g_is_online = 0; snprintf(g_status_msg, sizeof(g_status_msg), "OFFLINE: 4096x2048 + Haiming Ultra"); return; }
    if (sceWlanGetSwitchState() == 1) {
        int state = 0; sceNetApctlGetState(&state);
        if (state == PSP_NET_APCTL_STATE_GOT_IP || g_net_mode == 1) {
            g_is_online = 1; snprintf(g_status_msg, sizeof(g_status_msg), "ONLINE: WLAN + 4096x2048 HD aktiv"); return;
        }
    }
    g_is_online = 0;
    snprintf(g_status_msg, sizeof(g_status_msg), "AUTO-OFFLINE: 4K NASA + Haiming HD");
}

static void load_all_photoreal_assets(void) {
    size_t tile_sz = 512 * 512 * 2;
    uint16_t *tmp = (uint16_t *)memalign(16, tile_sz);
    if (!tmp) return;

    SceUID fd = sceIoOpen("ms0:/EARTH/hd_globe.bin", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        int ok = 0;
        for (int i = 0; i < 32; ++i) {
            g_globe_tiles[i] = (uint16_t *)memalign(16, tile_sz);
            if (!g_globe_tiles[i]) break;
            if (sceIoRead(fd, tmp, tile_sz) == (int)tile_sz) { swizzle_texture_16(g_globe_tiles[i], tmp, 512, 512); ok++; }
        }
        sceIoClose(fd);
        if (ok == 32) g_hd_loaded = 1;
    }

    SceUID nfd = sceIoOpen("ms0:/EARTH/black_marble.raw", PSP_O_RDONLY, 0);
    if (nfd >= 0) {
        g_night_tile = (uint16_t *)memalign(16, tile_sz);
        if (g_night_tile && sceIoRead(nfd, tmp, tile_sz) == (int)tile_sz) { swizzle_texture_16(g_night_tile, tmp, 512, 512); g_night_loaded = 1; }
        sceIoClose(nfd);
    }

    SceUID bfd = sceIoOpen("ms0:/EARTH/bayern_hd.raw", PSP_O_RDONLY, 0);
    if (bfd >= 0) {
        g_bayern_tile = (uint16_t *)memalign(16, tile_sz);
        if (g_bayern_tile && sceIoRead(bfd, tmp, tile_sz) == (int)tile_sz) { swizzle_texture_16(g_bayern_tile, tmp, 512, 512); g_bayern_loaded = 1; }
        sceIoClose(bfd);
    }

    SceUID ufd = sceIoOpen("ms0:/EARTH/haiming_ultra.raw", PSP_O_RDONLY, 0);
    if (ufd >= 0) {
        g_ultra_tile = (uint16_t *)memalign(16, tile_sz);
        if (g_ultra_tile && sceIoRead(ufd, tmp, tile_sz) == (int)tile_sz) { swizzle_texture_16(g_ultra_tile, tmp, 512, 512); g_ultra_loaded = 1; }
        sceIoClose(ufd);
    }
    free(tmp);

    uint32_t *clin = (uint32_t *)memalign(16, 256 * 128 * 4);
    g_cloud_tex = (uint32_t *)memalign(16, 256 * 128 * 4);
    if (clin && g_cloud_tex) {
        for (int y = 0; y < 128; ++y) {
            float lat = 90.0f - ((float)y / 127.0f) * 180.0f;
            for (int x = 0; x < 256; ++x) {
                float lon = -180.0f + ((float)x / 255.0f) * 360.0f;
                float w = sinf(lon * 0.18f + sinf(lat * 0.14f) * 2.2f) * cosf(lat * 0.24f) + sinf(lon * 0.62f - lat * 0.55f) * 0.42f;
                int a = (w > 0.42f) ? (int)((w - 0.42f) * 115.0f) : 0;
                if (a > 105) a = 105;
                clin[y * 256 + x] = ((uint32_t)a << 24) | 0x00FFFFFFu;
            }
        }
        swizzle_texture_32(g_cloud_tex, clin, 256, 128);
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

static float eval_mountain_relief(float lon, float lat) {
    if (!g_opt_relief) return 1.0f;
    /* Realistisches 3D-Hoehenprofil fuer Alpen, Himalaya, Anden & Rocky Mountains */
    float alps    = expf(-((lon - 11.2f)*(lon - 11.2f)/22.0f + (lat - 46.6f)*(lat - 46.6f)/4.0f)) * 0.014f;
    float hima    = expf(-((lon - 86.5f)*(lon - 86.5f)/130.0f + (lat - 32.5f)*(lat - 32.5f)/20.0f)) * 0.022f;
    float andes   = expf(-((lon + 69.5f)*(lon + 69.5f)/28.0f + (lat + 21.0f)*(lat + 21.0f)/240.0f)) * 0.016f;
    float rockies = expf(-((lon + 112.0f)*(lon + 112.0f)/60.0f + (lat - 44.0f)*(lat - 44.0f)/130.0f)) * 0.013f;
    return 1.0f + alps + hima + andes + rockies;
}

static void eval_photoreal_lighting(float nx, float ny, float nz, float vx, float vy, float vz,
                                    float sx, float sy, float sz, uint32_t *day_col, uint32_t *night_col) {
    if (!g_opt_sun_on) {
        *day_col = 0xFFFFFFFFu;
        *night_col = 0x00000000u;
        return;
    }
    float ndotl = nx * sx + ny * sy + nz * sz;
    /* Ozean-Sonnenglanz (Blinn-Phong Half-Vector Specular Glint) */
    float hx = sx + vx, hy = sy + vy, hz = sz + vz;
    float hlen = sqrtf(hx*hx + hy*hy + hz*hz) + 1e-6f;
    float ndoth = (nx * hx + ny * hy + nz * hz) / hlen;
    float glint = (ndotl > 0.1f && ndoth > 0.86f) ? powf((ndoth - 0.86f) / 0.14f, 3.0f) * 0.35f : 0.0f;

    if (ndotl > 0.08f) {
        float lit = 0.42f + 0.58f * ndotl + glint;
        if (lit > 1.0f) lit = 1.0f;
        uint8_t lv = (uint8_t)(lit * 255.0f);
        *day_col = 0xFF000000u | ((uint32_t)lv << 16) | ((uint32_t)lv << 8) | (uint32_t)lv;
        *night_col = 0x00000000u;
    } else if (ndotl > -0.14f) {
        float t = (ndotl + 0.14f) / 0.22f;
        uint8_t cr = (uint8_t)(34.0f + t * 148.0f);
        uint8_t cg = (uint8_t)(26.0f + t * 94.0f);
        uint8_t cb = (uint8_t)(40.0f + t * 60.0f);
        uint8_t na = (uint8_t)((1.0f - t) * 210.0f);
        *day_col = 0xFF000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
        *night_col = ((uint32_t)na << 24) | 0x0088DDFFu;
    } else {
        *day_col = 0xFF241812u;
        *night_col = 0xEE99E2FFu; /* Leuchtende Gold-Orange Stadtlichter auf der Nachtseite */
    }
}

static void update_photoreal_globe(float sun_deg, float cam_lon, float cam_lat) {
    float srad = sun_deg * (M_PI / 180.0f);
    float sx = sinf(srad), sy = 0.22f, sz = cosf(srad);
    float slen = sqrtf(sx*sx + sy*sy + sz*sz);
    sx /= slen; sy /= slen; sz /= slen;

    float vx, vy, vz;
    lonlat_to_xyz(cam_lon, cam_lat, 1.0f, &vx, &vy, &vz);

    for (int ty = 0; ty < 4; ++ty) {
        float sec_lat0 = 90.0f - (float)ty * 45.0f;
        float sec_lat1 = 90.0f - (float)(ty + 1) * 45.0f;
        float nv0 = (float)ty * 0.25f, nv1 = (float)(ty + 1) * 0.25f;
        for (int tx = 0; tx < 8; ++tx) {
            int sidx = ty * 8 + tx;
            float sec_lon0 = -180.0f + (float)tx * 45.0f;
            float sec_lon1 = -180.0f + (float)(tx + 1) * 45.0f;
            float nu0 = (float)tx * 0.125f, nu1 = (float)(tx + 1) * 0.125f;
            int v = 0;
            for (int r = 0; r < SEC_ROWS; ++r) {
                float f0 = (float)r / SEC_ROWS, f1 = (float)(r + 1) / SEC_ROWS;
                float lat0 = sec_lat0 + f0 * (sec_lat1 - sec_lat0);
                float lat1 = sec_lat0 + f1 * (sec_lat1 - sec_lat0);
                for (int c = 0; c < SEC_COLS; ++c) {
                    float g0 = (float)c / SEC_COLS, g1 = (float)(c + 1) / SEC_COLS;
                    float lon0 = sec_lon0 + g0 * (sec_lon1 - sec_lon0);
                    float lon1 = sec_lon0 + g1 * (sec_lon1 - sec_lon0);
                    float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
                    float us[4] = { g0, g1, g0, g1 }, vs[4] = { f0, f0, f1, f1 };
                    float nus[4] = { nu0 + g0*(nu1-nu0), nu0 + g1*(nu1-nu0), nu0 + g0*(nu1-nu0), nu0 + g1*(nu1-nu0) };
                    float nvs[4] = { nv0 + f0*(nv1-nv0), nv0 + f0*(nv1-nv0), nv0 + f1*(nv1-nv0), nv0 + f1*(nv1-nv0) };
                    EarthVertex q[4], qn[4];
                    for (int k = 0; k < 4; ++k) {
                        float nx, ny, nz, rad = eval_mountain_relief(lons[k], lats[k]);
                        lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                        q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                        q[k].u = us[k]; q[k].v = vs[k];
                        qn[k].x = nx * (rad + 0.0008f); qn[k].y = ny * (rad + 0.0008f); qn[k].z = nz * (rad + 0.0008f);
                        qn[k].u = nus[k]; qn[k].v = nvs[k];
                        eval_photoreal_lighting(nx, ny, nz, vx, vy, vz, sx, sy, sz, &q[k].color, &qn[k].color);
                    }
                    g_sec_verts[sidx][v]=q[0]; g_sec_verts[sidx][v+1]=q[2]; g_sec_verts[sidx][v+2]=q[1];
                    g_sec_verts[sidx][v+3]=q[1]; g_sec_verts[sidx][v+4]=q[2]; g_sec_verts[sidx][v+5]=q[3];
                    g_night_verts[sidx][v]=qn[0]; g_night_verts[sidx][v+1]=qn[2]; g_night_verts[sidx][v+2]=qn[1];
                    g_night_verts[sidx][v+3]=qn[1]; g_night_verts[sidx][v+4]=qn[2]; g_night_verts[sidx][v+5]=qn[3];
                    v += 6;
                }
            }
        }
    }

    /* Bayern / Alpen HD-Patch (Zoom 9) & Haiming/Burghausen Ultra-Patch (Zoom 13) */
    float b_rect[4] = { 11.9531f, 13.3594f, 48.6909f, 47.7541f };
    float u_rect[4] = { 12.7881f, 12.8760f, 48.2539f, 48.1954f };
    for (int p = 0; p < 2; ++p) {
        float *rc = (p == 0) ? b_rect : u_rect;
        EarthVertex *dst = (p == 0) ? g_bayern_verts : g_ultra_verts;
        float r_off = (p == 0) ? 1.0014f : 1.0022f;
        int idx = 0;
        for (int r = 0; r < 16; ++r) {
            float lat0 = rc[2] + ((float)r / 16.0f) * (rc[3] - rc[2]);
            float lat1 = rc[2] + ((float)(r + 1) / 16.0f) * (rc[3] - rc[2]);
            float v0 = (float)r / 16.0f, v1 = (float)(r + 1) / 16.0f;
            for (int c = 0; c < 16; ++c) {
                float lon0 = rc[0] + ((float)c / 16.0f) * (rc[1] - rc[0]);
                float lon1 = rc[0] + ((float)(c + 1) / 16.0f) * (rc[1] - rc[0]);
                float u0 = (float)c / 16.0f, u1 = (float)(c + 1) / 16.0f;
                float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
                float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                EarthVertex q[4]; uint32_t dummy;
                for (int k = 0; k < 4; ++k) {
                    float nx, ny, nz; lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                    q[k].x = nx * r_off; q[k].y = ny * r_off; q[k].z = nz * r_off;
                    q[k].u = us[k]; q[k].v = vs[k];
                    eval_photoreal_lighting(nx, ny, nz, vx, vy, vz, sx, sy, sz, &q[k].color, &dummy);
                }
                dst[idx]=q[0]; dst[idx+1]=q[2]; dst[idx+2]=q[1];
                dst[idx+3]=q[1]; dst[idx+4]=q[2]; dst[idx+5]=q[3];
                idx += 6;
            }
        }
    }

    g_cloud_vcount = 0;
    for (int r = 0; r < 32; ++r) {
        float lat0 = 90.0f - (float)r * (180.0f / 32.0f), lat1 = 90.0f - (float)(r + 1) * (180.0f / 32.0f);
        float v0 = (float)r / 32.0f, v1 = (float)(r + 1) / 32.0f;
        for (int c = 0; c < 64; ++c) {
            float lon0 = -180.0f + (float)c * (360.0f / 64.0f), lon1 = -180.0f + (float)(c + 1) * (360.0f / 64.0f);
            float u0 = (float)c / 64.0f, u1 = (float)(c + 1) / 64.0f;
            float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
            float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
            EarthVertex qc[4]; uint32_t dummy;
            for (int k = 0; k < 4; ++k) {
                float nx, ny, nz; lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                qc[k].x = nx * 1.024f; qc[k].y = ny * 1.024f; qc[k].z = nz * 1.024f;
                qc[k].u = us[k]; qc[k].v = vs[k];
                eval_photoreal_lighting(nx, ny, nz, vx, vy, vz, sx, sy, sz, &qc[k].color, &dummy);
            }
            g_cloud_verts[g_cloud_vcount]=qc[0]; g_cloud_verts[g_cloud_vcount+1]=qc[2]; g_cloud_verts[g_cloud_vcount+2]=qc[1];
            g_cloud_verts[g_cloud_vcount+3]=qc[1]; g_cloud_verts[g_cloud_vcount+4]=qc[2]; g_cloud_verts[g_cloud_vcount+5]=qc[3];
            g_cloud_vcount += 6;
        }
    }
}

static void osk_search_and_save_pin(float *cam_lat, float *cam_lon) {
    unsigned short intext[36] = {0}, outtext[36] = {0}, desc[36] = {0};
    const char *d = "Suchen (Lat,Lon,Name z.B. 48.21,12.82,Haiming):";
    const char *def = "48.21,12.82,Haiming";
    for (int i = 0; d[i] && i < 35; ++i) desc[i] = (unsigned char)d[i];
    for (int i = 0; def[i] && i < 35; ++i) intext[i] = (unsigned char)def[i];

    SceUtilityOskData data; memset(&data, 0, sizeof(data));
    data.language = PSP_UTILITY_OSK_LANGUAGE_DEFAULT; data.lines = 1; data.unk_24 = 1;
    data.inputtype = PSP_UTILITY_OSK_INPUTTYPE_ALL;
    data.desc = desc; data.intext = intext; data.outtextlength = 36; data.outtextlimit = 35; data.outtext = outtext;

    SceUtilityOskParams params; memset(&params, 0, sizeof(params));
    params.base.size = sizeof(params); params.base.language = PSP_SYSTEMPARAM_LANGUAGE_GERMAN;
    params.base.buttonSwap = PSP_UTILITY_ACCEPT_CROSS;
    params.base.graphicsThread = 17; params.base.accessThread = 19; params.base.fontThread = 18; params.base.soundThread = 16;
    params.datacount = 1; params.data = &data;

    if (sceUtilityOskInitStart(&params) < 0) return;
    while (1) {
        int st = sceUtilityOskGetStatus();
        if (st == PSP_UTILITY_DIALOG_VISIBLE) sceUtilityOskUpdate(1);
        else if (st == PSP_UTILITY_DIALOG_QUIT) sceUtilityOskShutdownStart();
        else if (st == PSP_UTILITY_DIALOG_NONE) break;
        sceDisplayWaitVblankStart();
    }
    if (data.result == PSP_UTILITY_OSK_RESULT_CHANGED) {
        char buf[36] = {0}, pname[20] = "Mein Ort";
        for (int i = 0; outtext[i] && i < 35; ++i) buf[i] = (char)outtext[i];
        float la = 0, lo = 0;
        if (sscanf(buf, "%f,%f,%18[^\r\n]", &la, &lo, pname) >= 2) {
            *cam_lat = la; *cam_lon = lo;
            if (g_xml_doc.pm_count < MAX_PLACEMARKS) {
                int idx = g_xml_doc.pm_count++;
                strncpy(g_xml_doc.pms[idx].name, pname, 23);
                g_xml_doc.pms[idx].lat = la; g_xml_doc.pms[idx].lon = lo; g_xml_doc.pms[idx].alt = 430.0f;
            }
            sceIoMkdir("ms0:/EARTH", 0777);
            SceUID fd = sceIoOpen("ms0:/EARTH/meine_orte.kml", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
            if (fd >= 0) {
                char kml[192];
                int n = snprintf(kml, sizeof(kml), "<Placemark><name>%s</name><Point><coordinates>%.4f,%.4f,430</coordinates></Point></Placemark>\n", pname, lo, la);
                sceIoWrite(fd, kml, n); sceIoClose(fd);
            }
            snprintf(g_status_msg, sizeof(g_status_msg), "Ort '%s' gespeichert", pname);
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
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x;
    if (y + h > 272) h = 272 - y;
    for (int py = y; py < y + h; ++py) { uint32_t *row = g_hud_fb + py * 512 + x; for (int px = 0; px < w; ++px) row[px] = col; }
}
static void hud_panel(int x, int y, int w, int h, uint32_t bg, uint32_t border) {
    hud_rect(x, y, w, h, border); hud_rect(x + 1, y + 1, w - 2, h - 2, bg);
}
static void hud_line(int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int st = 0; st < 500; ++st) {
        if (x0 >= 0 && x0 < 480 && y0 >= 0 && y0 < 272) g_hud_fb[y0 * 512 + x0] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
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
            for (int ci = 0; ci < 8; ++ci) if ((bits >> ci) & 1) { int px = x + ci; if (px >= 0 && px < 480) g_hud_fb[py * 512 + px] = col; }
        }
        x += 7;
    }
}
static void draw_yellow_poly(const float (*p)[2], int n) {
    LineVertex *lv = (LineVertex *)sceGuGetMemory((size_t)n * sizeof(LineVertex));
    for (int i = 0; i < n; ++i) {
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

    float sun_deg = -22.0f, cloud_rot = 0.0f;
    float cam_lon = 12.82f, cam_lat = 48.21f, cam_dist = 2.65f, tilt_deg = 0.0f;
    load_all_photoreal_assets();
    update_network_auto_status();
    update_photoreal_globe(sun_deg, cam_lon, cam_lat);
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
    sceGuEnable(GU_DITHER);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CCW);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish(); sceGuSync(0, 0);
    sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);

    int ruler_on = 0, pm_jump = 0, show_options = 0, opt_cur = 0, net_tick = 0;
    float ruler_lon = 12.82f, ruler_lat = 48.21f;
    void *fbp0 = (void *)0x0;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (++net_tick >= 90) { net_tick = 0; update_network_auto_status(); }
        if (pr & PSP_CTRL_START) show_options ^= 1;
        if (pr & PSP_CTRL_SELECT && !show_options) g_show_sidebar ^= 1;

        if (show_options) {
            if (pr & PSP_CTRL_UP) opt_cur = (opt_cur + 5) % 6;
            if (pr & PSP_CTRL_DOWN) opt_cur = (opt_cur + 1) % 6;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (opt_cur == 0) { g_net_mode = (g_net_mode + 1) % 3; update_network_auto_status(); }
                else if (opt_cur == 1) { g_opt_sun_on ^= 1; update_photoreal_globe(sun_deg, cam_lon, cam_lat); }
                else if (opt_cur == 2) { g_opt_relief ^= 1; update_photoreal_globe(sun_deg, cam_lon, cam_lat); }
                else if (opt_cur == 3) g_opt_clouds ^= 1;
                else if (opt_cur == 4) g_opt_borders ^= 1;
                else if (opt_cur == 5) { g_flight_sim ^= 1; if (g_flight_sim) { tilt_deg = 48.0f; cam_dist = 1.12f; } else tilt_deg = 0.0f; }
            }
            if (pr & PSP_CTRL_CIRCLE) show_options = 0;
        } else {
            float spd = (cam_dist - 1.012f) * 1.15f; if (spd < 0.006f) spd = 0.006f;
            int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;
            int need_light = 0;
            if (g_flight_sim) {
                cam_lat += 0.035f; need_light = 1;
                if (abs(ax) > 25) cam_lon += ((float)ax / 128.0f) * 0.06f;
                if (abs(ay) > 25) { tilt_deg -= ((float)ay / 128.0f) * 0.8f; if (tilt_deg < 15.0f) tilt_deg = 15.0f; if (tilt_deg > 65.0f) tilt_deg = 65.0f; }
            } else if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.2f; if (tilt_deg > 62.0f) tilt_deg = 62.0f; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.2f; if (tilt_deg < 0.0f) tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { sun_deg -= 3.5f; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_RIGHT) { sun_deg += 3.5f; need_light = 1; }
                if (pr & PSP_CTRL_TRIANGLE) { osk_search_and_save_pin(&cam_lat, &cam_lon); need_light = 1; }
            } else {
                if (abs(ax) > 28) { cam_lon += ((float)ax / 128.0f) * spd * 1.6f; need_light = 1; }
                if (abs(ay) > 28) { cam_lat -= ((float)ay / 128.0f) * spd * 1.6f; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { cam_lon -= spd; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_RIGHT) { cam_lon += spd; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_UP)    { cam_lat += spd; need_light = 1; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { cam_lat -= spd; need_light = 1; }
                if (pr & PSP_CTRL_TRIANGLE) { ruler_on ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }
            }
            if (cam_lat > 85.0f) cam_lat = 85.0f;
            if (cam_lat < -85.0f) cam_lat = -85.0f;
            if (cam_lon > 180.0f) cam_lon -= 360.0f;
            if (cam_lon < -180.0f) cam_lon += 360.0f;
            if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.032f * (cam_dist - 1.012f); if (cam_dist < 1.022f) cam_dist = 1.022f; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.032f * (cam_dist - 1.012f); if (cam_dist > 4.20f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_SQUARE) xml_load_file(g_xml_doc.cur_file + 1);
            if (pr & PSP_CTRL_RTRIGGER && g_xml_doc.pm_count > 0) {
                pm_jump = (pm_jump + 1) % g_xml_doc.pm_count;
                cam_lon = g_xml_doc.pms[pm_jump].lon; cam_lat = g_xml_doc.pms[pm_jump].lat; need_light = 1;
            }
            if (need_light) update_photoreal_globe(sun_deg, cam_lon, cam_lat);
        }
        cloud_rot += 0.025f;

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

        if (g_opt_atmo) {
            LineVertex *stars = (LineVertex *)sceGuGetMemory(300 * sizeof(LineVertex));
            for (int st = 0; st != 300; ++st) {
                float slon = (float)((st * 73) % 360) - 180.0f;
                float slat = (st - 160 != 0 && !(st & 1)) ? (slon * 0.35f + (float)((st * 19) % 26) - 13.0f) : ((float)((st * 41) % 180) - 90.0f);
                stars[st].color = !(st & 1) ? 0xFFAAC4E8 : 0xFFFFFFFF;
                lonlat_to_xyz(slon, slat, 10.5f, &stars[st].x, &stars[st].y, &stars[st].z);
            }
            sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 300, 0, stars);

            sceGuEnable(GU_BLEND);
            sceGumPushMatrix(); sceGumLoadIdentity();
            float rim_r = 1.0f / cosf(asinf(1.0f / cam_dist));
            if (rim_r - 1.04f > 0.0f) rim_r = 1.04f;
            LineVertex *halo = (LineVertex *)sceGuGetMemory(146 * sizeof(LineVertex));
            for (int k = 0; k != 73; ++k) {
                float ang = ((float)k / 72.0f) * 2.0f * M_PI;
                float ca = cosf(ang), sa = sinf(ang);
                halo[k*2].color   = 0xAAFF9E38; halo[k*2].x   = (rim_r * 0.985f) * ca; halo[k*2].y   = (rim_r * 0.985f) * sa; halo[k*2].z   = -0.02f;
                halo[k*2+1].color = 0x00FF6810; halo[k*2+1].x = (rim_r * 1.065f) * ca; halo[k*2+1].y = (rim_r * 1.065f) * sa; halo[k*2+1].z = -0.02f;
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 146, 0, halo);
            sceGumPopMatrix();
            sceGuDisable(GU_BLEND);
        }

        if (g_hd_loaded) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_5650, 0, 0, 1);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
            sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            for (int s = 0; s < 32; ++s) {
                if (!g_globe_tiles[s]) continue;
                sceGuTexImage(0, 512, 512, 512, g_globe_tiles[s]);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, VERTS_PER_SEC, 0, g_sec_verts[s]);
            }
            if (g_bayern_loaded && g_bayern_tile && cam_dist < 1.65f) {
                sceGuTexImage(0, 512, 512, 512, g_bayern_tile);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 16 * 16 * 6, 0, g_bayern_verts);
            }
            if (g_ultra_loaded && g_ultra_tile && cam_dist < 1.20f) {
                sceGuTexImage(0, 512, 512, 512, g_ultra_tile);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 8 * 8 * 6, 0, g_ultra_verts);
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
            sceGumPushMatrix(); sceGumRotateY(cloud_rot * (M_PI / 180.0f));
            sceGuTexMode(GU_PSM_8888, 0, 0, 1); sceGuTexImage(0, 512, 256, 512, g_cloud_tex);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 64 * 128 * 6, 0, g_cloud_verts);
            sceGumPopMatrix();
            sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_BLEND);
        }

        if (g_opt_borders) { draw_yellow_poly(B_DE, 10); draw_yellow_poly(B_ALPS, 6); }

        for (int p = 0; p < g_xml_doc.pm_count; ++p) {
            LineVertex *pv = (LineVertex *)sceGuGetMemory(2 * sizeof(LineVertex));
            pv[0].color = 0xFF00D8FF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.003f, &pv[0].x, &pv[0].y, &pv[0].z);
            pv[1].color = 0xFF55FFFF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.032f, &pv[1].x, &pv[1].y, &pv[1].z);
            sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, pv);
        }
        sceGuFinish(); sceGuSync(0, 0);

        g_hud_fb = (uint32_t *)(0x44000000u + (uint32_t)fbp0);
        hud_rect(0, 0, 480, 16, 0xFFE6E6E6);
        hud_text(6, 4, "Datei  Bearbeiten  Ansicht  Tools  Hinzufuegen  Hilfe", 0xFF1A1A1A);
        hud_text(332, 4, g_is_online ? "[ONLINE 4K]" : "[PHOTOREAL 4K]", g_is_online ? 0xFF147A28 : 0xFF1B4B8A);

        if (g_show_sidebar) {
            hud_panel(0, 16, 132, 240, 0xFFF4F4F4, 0xFFAAAAAA);
            hud_rect(1, 17, 130, 13, 0xFFD8E4F4); hud_text(6, 20, "v Suchen", 0xFF1B4B8A);
            hud_panel(6, 33, 120, 14, 0xFFFFFFFF, 0xFF888888); hud_text(9, 36, "Haiming, Inn", 0xFF222222);

            hud_rect(1, 52, 130, 13, 0xFFD8E4F4); hud_text(6, 55, "v Orte", 0xFF1B4B8A);
            hud_text(10, 68, "[x] Meine Orte", 0xFF111111);
            for (int f = 0; f < g_xml_doc.file_count && f < 4; ++f) {
                int fy = 80 + f * 12;
                if (f == g_xml_doc.cur_file) hud_rect(8, fy - 1, 118, 10, 0xFFCFE4FF);
                char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 15); fn_s[15] = 0;
                hud_text(12, fy, fn_s, 0xFF222222);
            }

            hud_rect(1, 132, 130, 13, 0xFFD8E4F4); hud_text(6, 135, "v Ebenen", 0xFF1B4B8A);
            hud_text(10, 148, "[x] 4096x2048 NASA", 0xFF147A28);
            hud_text(10, 160, g_ultra_loaded ? "[x] Haiming Zoom13" : "[ ] Haiming HD", 0xFF147A28);
            hud_text(10, 172, g_opt_sun_on   ? "[x] Nachtlichter"   : "[ ] Nachtlichter", 0xFF111111);
            hud_text(10, 184, g_opt_relief   ? "[x] 3D-Alpen/Relief": "[ ] 3D-Relief",    0xFF111111);

            hud_text(6, 208, "[START] Optionen...", 0xFF1B4B8A);
            hud_text(6, 220, "[L+L/R] Sonne drehen", 0xFF1B4B8A);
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
            hud_text(62, 30, "Google Earth - Photorealismus v17.0 Optionen", 0xFFFFFFFF);
            const char *mnames[3] = { "AUTO (WLAN + 4096x2048 HD)", "ONLINE (WLAN erzwingen)", "OFFLINE (4K + Bayern/Haiming)" };
            char mopt[64]; snprintf(mopt, sizeof(mopt), "1. Karten-Modus:       [ %s ]", mnames[g_net_mode]);
            const char *opts[6] = {
                mopt,
                g_opt_sun_on  ? "2. Sonne & Nachtlicht: [ AKTIV (Black Marble + Glint) ]" : "2. Sonne & Nachtlicht: [ AUS ]",
                g_opt_relief  ? "3. 3D-Gebirgs-Relief:  [ AKTIV (Alpen & Himalaya 3D) ]" : "3. 3D-Gebirgs-Relief:  [ AUS ]",
                g_opt_clouds  ? "4. 3D-Wolkenschale:    [ Aktiviert ]" : "4. 3D-Wolkenschale:    [ Aus ]",
                g_opt_borders ? "5. Grenzen und Labels: [ Aktiviert (Gelb) ]" : "5. Grenzen und Labels: [ Aus ]",
                g_flight_sim  ? "6. Tools->Flugsim:     [ GESTARTET ]" : "6. Tools->Flugsim:     [ Aus ]"
            };
            for (int i = 0; i < 6; ++i) {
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
    for (int i = 0; i < 32; ++i) if (g_globe_tiles[i]) free(g_globe_tiles[i]);
    if (g_bayern_tile) free(g_bayern_tile);
    if (g_ultra_tile) free(g_ultra_tile);
    if (g_night_tile) free(g_night_tile);
    if (g_cloud_tex) free(g_cloud_tex);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
