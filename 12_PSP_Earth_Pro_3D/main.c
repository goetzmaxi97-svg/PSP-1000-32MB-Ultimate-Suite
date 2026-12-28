#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <psprtc.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputility.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 13, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
static uint32_t *g_earth_mip[4] = { NULL, NULL, NULL, NULL };
static uint32_t *g_cloud_tex    = NULL;
static int g_tex_w = 1024, g_tex_h = 512;

typedef struct { float u, v; uint32_t color; float nx, ny, nz; float x, y, z; } EarthVertex;
typedef struct { uint32_t color; float x, y, z; } LineVertex;

#define SPHERE_COLS 96
#define SPHERE_ROWS 48
static EarthVertex __attribute__((aligned(16))) g_sphere_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static EarthVertex __attribute__((aligned(16))) g_cloud_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static int g_sphere_vcount = 0;

/* Google Earth Pro Optionen (aus Screenshot 10) */
static int g_opt_dms       = 1; /* 1 = Grad, Minuten, Sekunden; 0 = Dezimalgrad */
static int g_opt_elev_x    = 1; /* Hoehenverstaerkung 1..3 */
static int g_opt_borders   = 1; /* Gelbe Grenzen und Labels */
static int g_opt_3d_build  = 1; /* 3D-Gebaeude und Baeume */
static int g_opt_atmo      = 1; /* Atmosphaere & Milchstrasse */
static int g_opt_clouds    = 1; /* Wolkenschale */
static int g_show_sidebar  = 1; /* Seitenleiste (Suchen / Orte / Ebenen) */
static int g_flight_sim    = 0; /* Tools -> Flugsimulator (Strg+Alt+A) */
static char g_status_msg[48] = "Google Earth Pro 3D v13.0 bereit";

static int pt_in_poly(float lon, float lat, const float (*p)[2], int n) {
    int inside = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        if (((p[i][1] > lat) != (p[j][1] > lat)) &&
            (lon < (p[j][0] - p[i][0]) * (lat - p[i][1]) / (p[j][1] - p[i][1] + 1e-6f) + p[i][0]))
            inside = !inside;
    }
    return inside;
}

static const float P_EU[][2] = { {-9,36},{-9,43},{-2,43},{-4,48},{2,51},{8,54},{10,58},{6,62},{16,69},{28,71},{42,66},{48,45},{38,45},{29,41},{23,37},{16,38},{15,41},{12,44},{8,44},{3,43},{-5,36} };
static const float P_UK[][2] = { {-6,50},{1,51},{0,54},{-3,58},{-6,57},{-5,53} };
static const float P_GL[][2] = { {-52,60},{-42,60},{-22,70},{-20,82},{-45,83},{-60,76},{-54,68} };
static const float P_AF[][2] = { {-17,15},{-13,28},{-5,35},{10,37},{12,33},{25,31},{32,31},{35,24},{43,12},{51,12},{42,-2},{40,-12},{35,-24},{28,-33},{18,-34},{14,-22},{12,-6},{9,4},{2,6},{-8,5} };
static const float P_NA[][2] = { {-168,65},{-162,55},{-140,60},{-125,49},{-122,37},{-114,30},{-105,20},{-92,15},{-84,10},{-80,9},{-88,18},{-97,26},{-82,30},{-80,25},{-76,35},{-70,42},{-60,46},{-66,52},{-78,62},{-95,70},{-135,70} };
static const float P_SA[][2] = { {-78,9},{-72,12},{-60,7},{-50,1},{-35,-6},{-38,-15},{-41,-22},{-52,-33},{-62,-40},{-68,-55},{-74,-52},{-72,-36},{-71,-18},{-81,-5},{-78,2} };
static const float P_AS[][2] = { {27,41},{36,36},{48,30},{56,26},{58,21},{44,13},{36,28},{40,42},{52,46},{65,68},{105,76},{140,73},{175,66},{160,55},{142,53},{135,44},{128,35},{122,40},{121,31},{117,23},{108,21},{109,12},{103,2},{98,16},{92,22},{86,20},{80,8},{73,20},{67,25},{50,30} };
static const float P_JP[][2] = { {130,31},{136,34},{141,38},{145,44},{140,44},{136,37},{131,34} };
static const float P_AU[][2] = { {114,-22},{122,-16},{131,-12},{136,-15},{142,-11},{149,-20},{153,-28},{148,-38},{138,-35},{130,-32},{115,-34} };

/* Binnengrenzen (Deutschland / Alpen / Mittel- & Osteuropa / USA-Kanada) fuer gelbe Vektorlinien */
static const float B_DE[][2] = { {6.1f,51.8f},{8.6f,54.8f},{14.2f,53.9f},{14.8f,51.0f},{12.1f,50.3f},{13.8f,48.5f},{10.2f,47.5f},{7.6f,47.6f},{6.1f,49.5f},{6.1f,51.8f} };
static const float B_ALPS[][2] = { {6.0f,46.2f},{9.5f,47.5f},{13.8f,48.5f},{16.8f,48.0f},{13.6f,46.5f},{7.0f,45.8f} };
static const float B_USCA[][2] = { {-125.0f,49.0f},{-95.0f,49.0f},{-83.0f,46.0f},{-75.0f,45.0f},{-67.0f,45.0f} };

static int is_land_at(float lon, float lat) {
    return pt_in_poly(lon, lat, P_EU, 21) || pt_in_poly(lon, lat, P_UK, 6)  ||
           pt_in_poly(lon, lat, P_GL, 7)  || pt_in_poly(lon, lat, P_AF, 20) ||
           pt_in_poly(lon, lat, P_NA, 21) || pt_in_poly(lon, lat, P_SA, 15) ||
           pt_in_poly(lon, lat, P_AS, 30) || pt_in_poly(lon, lat, P_JP, 7)  ||
           pt_in_poly(lon, lat, P_AU, 11);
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

static float eval_height(float lon, float lat, int land) {
    float n1 = sinf(lon * 0.14f) * cosf(lat * 0.18f) * 0.35f;
    float n2 = sinf(lon * 0.55f + lat * 0.48f) * 0.25f;
    float n3 = cosf(lon * 1.65f - lat * 1.45f) * 0.14f;
    float n4 = sinf(lon * 4.20f + lat * 3.90f) * 0.06f;
    if (!land) return n1 + n2 * 0.5f;
    float alps    = expf(-((lon - 11.2f)*(lon - 11.2f)/24.0f + (lat - 46.6f)*(lat - 46.6f)/4.5f)) * 0.90f;
    float hima    = expf(-((lon - 86.5f)*(lon - 86.5f)/140.0f + (lat - 32.5f)*(lat - 32.5f)/22.0f)) * 1.15f;
    float andes   = expf(-((lon + 69.5f)*(lon + 69.5f)/32.0f + (lat + 21.0f)*(lat + 21.0f)/260.0f)) * 0.85f;
    float rockies = expf(-((lon + 112.0f)*(lon + 112.0f)/64.0f + (lat - 44.0f)*(lat - 44.0f)/140.0f)) * 0.78f;
    return 0.22f + n1 + n2 + n3 + n4 + alps + hima + andes + rockies;
}

static uint32_t sample_nasa_pixel(float lon, float lat) {
    int land = is_land_at(lon, lat);
    float h  = eval_height(lon, lat, land);
    float hx = eval_height(lon + 0.35f, lat, land);
    float hy = eval_height(lon, lat + 0.35f, land);
    float slope = (h - hx) * 1.8f + (hy - h) * 1.4f;
    float shade = 1.0f + slope * 0.75f;
    if (shade < 0.62f) shade = 0.62f;
    if (shade > 1.38f) shade = 1.38f;

    float r, g, b;
    if (fabsf(lat) > 74.0f || (lat > 61.0f && lon > -58.0f && lon < -20.0f)) {
        r = 238.0f * shade; g = 244.0f * shade; b = 252.0f;
    } else if (land) {
        int desert = (lat > 14.0f && lat < 33.0f && lon > -16.0f && lon < 62.0f) ||
                     (lat > 37.0f && lat < 45.0f && lon > 78.0f && lon < 108.0f) ||
                     (lat > -31.0f && lat < -19.0f && lon > 116.0f && lon < 141.0f);
        if (h > 0.88f) { r = 236.0f * shade; g = 238.0f * shade; b = 245.0f; }
        else if (desert) { r = (196.0f + h * 26.0f) * shade; g = (158.0f + h * 22.0f) * shade; b = (102.0f + h * 16.0f) * shade; }
        else if (h > 0.56f) { r = (118.0f + h * 34.0f) * shade; g = (114.0f + h * 28.0f) * shade; b = (86.0f + h * 20.0f) * shade; }
        else if (fabsf(lat) < 14.0f) { r = (24.0f + h * 18.0f) * shade; g = (84.0f + h * 36.0f) * shade; b = (32.0f + h * 16.0f) * shade; }
        else { r = (42.0f + h * 28.0f) * shade; g = (106.0f + h * 42.0f) * shade; b = (44.0f + h * 20.0f) * shade; }
    } else {
        int near_coast = is_land_at(lon + 2.2f, lat) || is_land_at(lon - 2.2f, lat) ||
                         is_land_at(lon, lat + 2.2f) || is_land_at(lon, lat - 2.2f);
        float shelf = near_coast ? 38.0f : ((h > 0.15f) ? 18.0f : 0.0f);
        r = 8.0f + shelf * 0.45f;
        g = 36.0f + shelf * 1.15f + h * 14.0f;
        b = 104.0f + shelf * 1.35f + h * 24.0f;
    }
    if (r < 0) r = 0;
    if (r > 255) r = 255;
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    if (b < 0) b = 0;
    if (b > 255) b = 255;
    return 0xFF000000u | ((uint32_t)(uint8_t)b << 16) | ((uint32_t)(uint8_t)g << 8) | (uint32_t)(uint8_t)r;
}

static void build_blue_marble_textures(void) {
    for (int m = 0; m < 4; ++m) { if (g_earth_mip[m]) { free(g_earth_mip[m]); g_earth_mip[m] = NULL; } }
    uint32_t *lin0 = (uint32_t *)memalign(16, (size_t)g_tex_w * (size_t)g_tex_h * 4);
    g_earth_mip[0] = (uint32_t *)memalign(16, (size_t)g_tex_w * (size_t)g_tex_h * 4);
    if (!lin0 || !g_earth_mip[0]) { if (lin0) free(lin0); return; }

    for (int y = 0; y < g_tex_h; ++y) {
        float lat = 90.0f - ((float)y / (float)(g_tex_h - 1)) * 180.0f;
        for (int x = 0; x < g_tex_w; ++x) {
            float lon = -180.0f + ((float)x / (float)(g_tex_w - 1)) * 360.0f;
            lin0[y * g_tex_w + x] = sample_nasa_pixel(lon, lat);
        }
    }
    swizzle_texture_32(g_earth_mip[0], lin0, g_tex_w, g_tex_h);

    uint32_t *prev = lin0;
    for (int m = 1; m < 4; ++m) {
        int pw = g_tex_w >> (m - 1), mw = g_tex_w >> m, mh = g_tex_h >> m;
        uint32_t *mlin = (uint32_t *)memalign(16, (size_t)mw * (size_t)mh * 4);
        g_earth_mip[m] = (uint32_t *)memalign(16, (size_t)mw * (size_t)mh * 4);
        if (!mlin || !g_earth_mip[m]) { if (mlin) free(mlin); break; }
        for (int y = 0; y < mh; ++y) {
            for (int x = 0; x < mw; ++x) {
                uint32_t c0 = prev[(y*2)*pw + x*2], c1 = prev[(y*2)*pw + x*2 + 1];
                uint32_t c2 = prev[(y*2+1)*pw + x*2], c3 = prev[(y*2+1)*pw + x*2 + 1];
                uint32_t r = (((c0&0xFF)+(c1&0xFF)+(c2&0xFF)+(c3&0xFF))>>2);
                uint32_t g = ((((c0>>8)&0xFF)+((c1>>8)&0xFF)+((c2>>8)&0xFF)+((c3>>8)&0xFF))>>2);
                uint32_t b = ((((c0>>16)&0xFF)+((c1>>16)&0xFF)+((c2>>16)&0xFF)+((c3>>16)&0xFF))>>2);
                mlin[y * mw + x] = 0xFF000000u | (b << 16) | (g << 8) | r;
            }
        }
        swizzle_texture_32(g_earth_mip[m], mlin, mw, mh);
        free(prev); prev = mlin;
    }
    free(prev);

    if (!g_cloud_tex) {
        uint32_t *clin = (uint32_t *)memalign(16, 512 * 256 * 4);
        g_cloud_tex = (uint32_t *)memalign(16, 512 * 256 * 4);
        if (clin && g_cloud_tex) {
            for (int y = 0; y < 256; ++y) {
                float lat = 90.0f - ((float)y / 255.0f) * 180.0f;
                for (int x = 0; x < 512; ++x) {
                    float lon = -180.0f + ((float)x / 511.0f) * 360.0f;
                    float w = sinf(lon * 0.18f + sinf(lat * 0.14f) * 2.2f) * cosf(lat * 0.24f) + sinf(lon * 0.62f - lat * 0.55f) * 0.42f;
                    int a = (w > 0.40f) ? (int)((w - 0.40f) * 135.0f) : 0;
                    if (a > 125) a = 125;
                    clin[y * 512 + x] = ((uint32_t)a << 24) | 0x00FFFFFFu;
                }
            }
            swizzle_texture_32(g_cloud_tex, clin, 512, 256);
        }
        if (clin) free(clin);
    }
    sceKernelDcacheWritebackInvalidateAll();
}

static void osk_search_and_save_pin(float *cam_lat, float *cam_lon) {
    unsigned short intext[36] = {0}, outtext[36] = {0}, desc[36] = {0};
    const char *d = "Suchen (Lat,Lon,Name z.B. 48.20,12.78,Haiming):";
    const char *def = "48.20,12.78,Haiming";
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
            snprintf(g_status_msg, sizeof(g_status_msg), "Ortsmarkierung '%s' gespeichert", pname);
        }
    }
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f), rlat = lat * (M_PI / 180.0f);
    *ox = r * cosf(rlat) * sinf(rlon);
    *oy = r * sinf(rlat);
    *oz = r * cosf(rlat) * cosf(rlon);
}

static void build_globe_mesh(void) {
    g_sphere_vcount = 0;
    float escale = (float)g_opt_elev_x;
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
            EarthVertex q[4], qc[4];
            for (int k = 0; k < 4; ++k) {
                int land = is_land_at(lons[k], lats[k]);
                float alps = expf(-((lons[k]-11.2f)*(lons[k]-11.2f)/24.0f + (lats[k]-46.6f)*(lats[k]-46.6f)/4.5f)) * 0.010f * escale;
                float hima = expf(-((lons[k]-86.5f)*(lons[k]-86.5f)/140.0f + (lats[k]-32.5f)*(lats[k]-32.5f)/22.0f)) * 0.014f * escale;
                float rad = 1.0f + (land ? (0.0015f + alps + hima) : 0.0f);
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &q[k].nx, &q[k].ny, &q[k].nz);
                q[k].x = q[k].nx * rad; q[k].y = q[k].ny * rad; q[k].z = q[k].nz * rad;
                qc[k].nx = q[k].nx; qc[k].ny = q[k].ny; qc[k].nz = q[k].nz;
                qc[k].x = q[k].nx * 1.012f; qc[k].y = q[k].ny * 1.012f; qc[k].z = q[k].nz * 1.012f;
                q[k].u = qc[k].u = us[k]; q[k].v = qc[k].v = vs[k];
                q[k].color = 0xFFFFFFFFu; qc[k].color = 0xFFFFFFFFu;
            }
            int idx = g_sphere_vcount;
            g_sphere_verts[idx]=q[0]; g_sphere_verts[idx+1]=q[2]; g_sphere_verts[idx+2]=q[1];
            g_sphere_verts[idx+3]=q[1]; g_sphere_verts[idx+4]=q[2]; g_sphere_verts[idx+5]=q[3];
            g_cloud_verts[idx]=qc[0]; g_cloud_verts[idx+1]=qc[2]; g_cloud_verts[idx+2]=qc[1];
            g_cloud_verts[idx+3]=qc[1]; g_cloud_verts[idx+4]=qc[2]; g_cloud_verts[idx+5]=qc[3];
            g_sphere_vcount += 6;
        }
    }
}

        sceGuStart(GU_DIRECT, g_gu_list);
        sceGuClearColor(0xFF0A0604); sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        int vp_x = g_show_sidebar ? 132 : 0;
        int vp_w = g_show_sidebar ? 348 : 480;
        sceGuViewport(2048 - 240 + vp_x + (vp_w / 2), 2048 - 136 + 16 + 120, vp_w, 240);
        sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
        sceGumPerspective(46.0f, (float)vp_w / 240.0f, 0.008f, 25.0f);
        sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
        ScePspFVector3 eye = { 0.0f, 0.0f, cam_dist }, at = { 0.0f, 0.0f, 0.0f }, up = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &at, &up);
        sceGumRotateX(-tilt_deg * (M_PI / 180.0f));
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        sceGumRotateX(cam_lat * (M_PI / 180.0f));
        sceGumRotateY(-cam_lon * (M_PI / 180.0f));

        if (g_opt_atmo) {
            LineVertex *stars = (LineVertex *)sceGuGetMemory(300 * sizeof(LineVertex));
            for (int st = 0; st < 300; ++st) {
                float slon = (float)((st * 73) % 360) - 180.0f;
                float slat = (st < 160) ? (slon * 0.35f + (float)((st * 19) % 26) - 13.0f) : ((float)((st * 41) % 180) - 90.0f);
                stars[st].color = (st < 160) ? 0xFFAAC4E8 : 0xFFFFFFFF;
                lonlat_to_xyz(slon, slat, 10.5f, &stars[st].x, &stars[st].y, &stars[st].z);
            }
            sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 300, 0, stars);
        }

        sceGuEnable(GU_LIGHTING); sceGuEnable(GU_LIGHT0);
        ScePspFVector3 ldir = { sinf(sun_deg * (M_PI / 180.0f)), 0.25f, cosf(sun_deg * (M_PI / 180.0f)) };
        sceGuLight(0, GU_DIRECTIONAL, GU_DIFFUSE_AND_SPECULAR, &ldir);
        sceGuLightColor(0, GU_DIFFUSE, 0xFFFFFFFF); sceGuLightColor(0, GU_SPECULAR, 0xFF88BBEE);
        sceGuLightAtt(0, 1.0f, 0.0f, 0.0f); sceGuSpecular(10.0f); sceGuAmbient(0xFF544B44);

        if (g_earth_mip[0]) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_8888, 3, 0, 1);
            for (int m = 0; m <= 3; ++m) sceGuTexImage(m, g_tex_w >> m, g_tex_h >> m, g_tex_w >> m, g_earth_mip[m]);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR_MIPMAP_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_sphere_verts);
            sceGuDisable(GU_TEXTURE_2D);
        }

        if (g_opt_clouds && g_cloud_tex) {
            sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D);
            sceGumPushMatrix(); sceGumRotateY(cloud_rot * (M_PI / 180.0f));
            sceGuTexMode(GU_PSM_8888, 0, 0, 1); sceGuTexImage(0, 512, 256, 512, g_cloud_tex);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_cloud_verts);
            sceGumPopMatrix();
            sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_BLEND);
        }
        sceGuDisable(GU_LIGHT0); sceGuDisable(GU_LIGHTING);

        if (g_opt_borders) {
            draw_yellow_poly(P_EU, 21, 1); draw_yellow_poly(P_UK, 6, 1);
            draw_yellow_poly(P_GL, 7, 1);  draw_yellow_poly(P_AF, 20, 1);
            draw_yellow_poly(P_NA, 21, 1); draw_yellow_poly(P_SA, 15, 1);
            draw_yellow_poly(P_AS, 30, 1); draw_yellow_poly(P_JP, 7, 1);
            draw_yellow_poly(P_AU, 11, 1); draw_yellow_poly(B_DE, 10, 0);
            draw_yellow_poly(B_ALPS, 6, 0); draw_yellow_poly(B_USCA, 5, 0);
        }

        if (g_opt_3d_build && cam_dist < 1.35f) draw_3d_town_around(cam_lon, cam_lat);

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
        hud_text(388, 4, "Google Earth", 0xFF555555);

        if (g_show_sidebar) {
            hud_panel(0, 16, 132, 240, 0xFFF4F4F4, 0xFFAAAAAA);
            hud_rect(1, 17, 130, 13, 0xFFD8E4F4);
            hud_text(6, 20, "v Suchen", 0xFF1B4B8A);
            hud_panel(6, 33, 120, 14, 0xFFFFFFFF, 0xFF888888);
            hud_text(9, 36, "Haiming, DE", 0xFF222222);

            hud_rect(1, 52, 130, 13, 0xFFD8E4F4);
            hud_text(6, 55, "v Orte", 0xFF1B4B8A);
            hud_text(10, 68, "[x] Meine Orte", 0xFF111111);
            for (int f = 0; f < g_xml_doc.file_count && f < 4; ++f) {
                int fy = 80 + f * 12;
                if (f == g_xml_doc.cur_file) hud_rect(8, fy - 1, 118, 10, 0xFFCFE4FF);
                char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 15); fn_s[15] = 0;
                hud_text(12, fy, fn_s, 0xFF222222);
            }

            hud_rect(1, 132, 130, 13, 0xFFD8E4F4);
            hud_text(6, 135, "v Ebenen", 0xFF1B4B8A);
            hud_text(10, 148, g_opt_borders  ? "[x] Grenzen/Gelb" : "[ ] Grenzen/Gelb", 0xFF111111);
            hud_text(10, 160, g_opt_3d_build ? "[x] 3D-Gebaeude"  : "[ ] 3D-Gebaeude",  0xFF111111);
            hud_text(10, 172, g_opt_clouds   ? "[x] Wolken"       : "[ ] Wolken",       0xFF111111);
            hud_text(10, 184, g_flight_sim   ? "[x] Flugsim AKTIV": "[ ] Flugsimulator",0xFF111111);

            hud_text(6, 208, "[START] Optionen...", 0xFF1B4B8A);
            hud_text(6, 220, "[L+Tri] Ort suchen", 0xFF1B4B8A);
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
            hud_text(62, 30, "Google Earth - Optionen (3D-Ansicht / Navigation)", 0xFFFFFFFF);
            char eopt[56]; snprintf(eopt, sizeof(eopt), "2. Hoehenverstaerkung: [ %dx (0,01 bis 3) ]", g_opt_elev_x);
            const char *opts[7] = {
                g_opt_dms      ? "1. Breite/Laenge:      [ Grad, Minuten, Sekunden ]" : "1. Breite/Laenge:      [ Dezimalgrad ]",
                eopt,
                g_opt_borders  ? "3. Grenzen und Labels: [ Aktiviert (Gelb) ]" : "3. Grenzen und Labels: [ Aus ]",
                g_opt_3d_build ? "4. 3D-Gebaeude/Baeume: [ Aktiviert (Tiefflug) ]" : "4. 3D-Gebaeude/Baeume: [ Aus ]",
                g_opt_atmo     ? "5. Atmosphaere/Sterne: [ Aktiviert ]" : "5. Atmosphaere/Sterne: [ Aus ]",
                g_opt_clouds   ? "6. Wolkenschale:       [ Aktiviert ]" : "6. Wolkenschale:       [ Aus ]",
                g_flight_sim   ? "7. Tools->Flugsim:     [ GESTARTET (Strg+Alt+A) ]" : "7. Tools->Flugsim:     [ Aus ]"
            };
            for (int i = 0; i < 7; ++i) {
                int oy = 48 + i * 21;
                if (i == opt_cur) hud_rect(62, oy - 3, 356, 15, 0xFFCFE4FF);
                hud_text(68, oy, opts[i], (i == opt_cur) ? 0xFF003388 : 0xFF111111);
            }
            hud_text(64, 200, g_status_msg, 0xFF1B4B8A);
            hud_text(64, 220, "[Hoch/Runter] Waehlen   [X] Aendern   [O/START] Ok", 0xFF444444);
        }

        hud_rect(0, 256, 480, 16, 0xFF14100C);
        float sight_km = (cam_dist - 1.0f) * 6371.0f;
        char sbar[72];
        if (g_opt_dms) {
            int lad = (int)fabsf(cam_lat), lam = (int)((fabsf(cam_lat) - lad) * 60.0f);
            float las = ((fabsf(cam_lat) - lad) * 60.0f - lam) * 60.0f;
            int lod = (int)fabsf(cam_lon), lom = (int)((fabsf(cam_lon) - lod) * 60.0f);
            float los = ((fabsf(cam_lon) - lod) * 60.0f - lom) * 60.0f;
            snprintf(sbar, sizeof(sbar), "%d deg %02d'%04.1f\"%c %d deg %02d'%04.1f\"%c | Hoehe 430m | Sicht %.1fkm",
                     lad, lam, las, cam_lat >= 0 ? 'N' : 'S', lod, lom, los, cam_lon >= 0 ? 'O' : 'W', sight_km);
        } else {
            snprintf(sbar, sizeof(sbar), "%.4fN %.4fE | Hoehe 430m | Sichthoehe %.1f km", cam_lat, cam_lon, sight_km);
        }
        hud_text(6, 260, sbar, 0xFFDDDDDD);

        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
    }
    for (int m = 0; m < 4; ++m) if (g_earth_mip[m]) free(g_earth_mip[m]);
    if (g_cloud_tex) free(g_cloud_tex);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
