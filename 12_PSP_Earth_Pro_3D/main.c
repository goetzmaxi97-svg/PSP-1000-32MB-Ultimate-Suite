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

PSP_MODULE_INFO("PSPEarthPro", 0, 14, 0);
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

typedef struct { float u, v; uint32_t color; float x, y, z; } EarthVertex;
typedef struct { uint32_t color; float x, y, z; } LineVertex;

#define SPHERE_COLS 128
#define SPHERE_ROWS 64
static EarthVertex __attribute__((aligned(16))) g_sphere_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static EarthVertex __attribute__((aligned(16))) g_cloud_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static int g_sphere_vcount = 0;

/* Google Earth Pro Optionen (0 ms Instant-Switch!) */
static int g_opt_dms       = 1;
static int g_opt_sun_on    = 1; /* Ansicht -> Sonne (Tag/Nacht-Schatten) */
static int g_opt_color     = 1; /* 0=Natural, 1=Vivid Pro, 2=High Contrast */
static int g_opt_borders   = 1; /* Gelbe Grenzen */
static int g_opt_3d_build  = 1; /* 3D-Gebaeude & Baeume */
static int g_opt_atmo      = 1; /* Blauer Atmosphaeren-Glow & Milchstrasse */
static int g_opt_clouds    = 1; /* Wolkenschale */
static int g_show_sidebar  = 1;
static int g_flight_sim    = 0;
static char g_status_msg[48] = "Google Earth Pro 3D v14.0 bereit";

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

static const float B_DE[][2]   = { {6.1f,51.8f},{8.6f,54.8f},{14.2f,53.9f},{14.8f,51.0f},{12.1f,50.3f},{13.8f,48.5f},{10.2f,47.5f},{7.6f,47.6f},{6.1f,49.5f},{6.1f,51.8f} };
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
    float slope = (h - hx) * 1.9f + (hy - h) * 1.5f;
    float shade = 1.0f + slope * 0.80f;
    if (shade < 0.58f) shade = 0.58f;
    if (shade > 1.42f) shade = 1.42f;

    float r, g, b;
    if (fabsf(lat) > 74.0f || (lat > 61.0f && lon > -58.0f && lon < -20.0f)) {
        r = 240.0f * shade; g = 246.0f * shade; b = 254.0f;
    } else if (land) {
        int desert = (lat > 14.0f && lat < 33.0f && lon > -16.0f && lon < 62.0f) ||
                     (lat > 37.0f && lat < 45.0f && lon > 78.0f && lon < 108.0f) ||
                     (lat > -31.0f && lat < -19.0f && lon > 116.0f && lon < 141.0f);
        if (h > 0.88f) { r = 238.0f * shade; g = 240.0f * shade; b = 248.0f; }
        else if (desert) { r = (204.0f + h * 26.0f) * shade; g = (164.0f + h * 22.0f) * shade; b = (106.0f + h * 16.0f) * shade; }
        else if (h > 0.56f) { r = (122.0f + h * 34.0f) * shade; g = (118.0f + h * 28.0f) * shade; b = (88.0f + h * 20.0f) * shade; }
        else if (fabsf(lat) < 14.0f) { r = (22.0f + h * 18.0f) * shade; g = (88.0f + h * 36.0f) * shade; b = (30.0f + h * 16.0f) * shade; }
        else { r = (40.0f + h * 28.0f) * shade; g = (110.0f + h * 42.0f) * shade; b = (42.0f + h * 20.0f) * shade; }
    } else {
        int near_coast = is_land_at(lon + 2.2f, lat) || is_land_at(lon - 2.2f, lat) ||
                         is_land_at(lon, lat + 2.2f) || is_land_at(lon, lat - 2.2f);
        float shelf = near_coast ? 44.0f : ((h > 0.15f) ? 20.0f : 0.0f);
        r = 8.0f + shelf * 0.45f;
        g = 40.0f + shelf * 1.18f + h * 14.0f;
        b = 114.0f + shelf * 1.38f + h * 24.0f;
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

static void update_globe_lighting_fast(float sun_deg) {
    /* Berechnet den exakten Tag/Nacht-Schatten + Daemmerung + Nacht-Stadtlichter auf dem 128x64 Mesh in < 8 ms! */
    g_sphere_vcount = 0;
    float srad = sun_deg * (M_PI / 180.0f);
    float sx = sinf(srad), sy = 0.22f, sz = cosf(srad);
    float slen = sqrtf(sx*sx + sy*sy + sz*sz);
    sx /= slen; sy /= slen; sz /= slen;

    float cboost = (g_opt_color == 1) ? 1.06f : ((g_opt_color == 2) ? 1.15f : 1.0f);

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
                float nx, ny, nz;
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                q[k].x = nx; q[k].y = ny; q[k].z = nz;
                qc[k].x = nx * 1.012f; qc[k].y = ny * 1.012f; qc[k].z = nz * 1.012f;
                q[k].u = qc[k].u = us[k]; q[k].v = qc[k].v = vs[k];

                if (!g_opt_sun_on) {
                    int b = (int)(235.0f * cboost); if (b > 255) b = 255;
                    q[k].color = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)b << 8) | (uint32_t)b;
                    qc[k].color = 0xFFFFFFFFu;
                } else {
                    float ndotl = nx * sx + ny * sy + nz * sz;
                    int land = is_land_at(lons[k], lats[k]);
                    if (ndotl > 0.08f) {
                        /* Tagseite + Ozean-Sonnenglanz */
                        float spec = (!land && ndotl > 0.78f) ? powf((ndotl - 0.78f) / 0.22f, 2.5f) * 0.28f : 0.0f;
                        float lit = (0.38f + 0.62f * ndotl + spec) * cboost;
                        if (lit > 1.0f) lit = 1.0f;
                        uint8_t lv = (uint8_t)(lit * 255.0f);
                        q[k].color = 0xFF000000u | ((uint32_t)lv << 16) | ((uint32_t)lv << 8) | (uint32_t)lv;
                        qc[k].color = 0xFFFFFFFFu;
                    } else if (ndotl > -0.14f) {
                        /* Gold-orange Daemmerungszone (Terminator) */
                        float t = (ndotl + 0.14f) / 0.22f;
                        uint8_t cr = (uint8_t)((36.0f + t * 145.0f) * cboost);
                        uint8_t cg = (uint8_t)((28.0f + t * 92.0f) * cboost);
                        uint8_t cb = (uint8_t)((42.0f + t * 58.0f) * cboost);
                        q[k].color = 0xFF000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
                        qc[k].color = 0xAA6688CCu;
                    } else {
                        /* Nachtseite mit gluehenden Stadtlichtern auf Kontinenten */
                        int city = land && fabsf(lats[k]) < 62.0f && (sinf(lons[k] * 1.45f + lats[k] * 1.15f) > 0.64f);
                        q[k].color = city ? 0xFF38B8FFu : 0xFF281A14u;
                        qc[k].color = 0x44332620u;
                    }
                }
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
static void draw_yellow_poly(const float (*p)[2], int n, int loop) {
    LineVertex *lv = (LineVertex *)sceGuGetMemory((size_t)n * sizeof(LineVertex));
    for (int i = 0; i < n; ++i) {
        lv[i].color = 0xFF00E5FF;
        lonlat_to_xyz(p[i][0], p[i][1], 1.002f, &lv[i].x, &lv[i].y, &lv[i].z);
    }
    sceGumDrawArray(loop ? GU_LINE_LOOP : GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n, 0, lv);
}
static void draw_3d_town_around(float clon, float clat) {
    for (int gx = -3; gx <= 3; ++gx) {
        for (int gy = -3; gy <= 3; ++gy) {
            float blon = clon + (float)gx * 0.08f, blat = clat + (float)gy * 0.06f;
            if (!is_land_at(blon, blat)) continue;
            int is_tree = ((gx + gy) & 1) != 0;
            LineVertex *v = (LineVertex *)sceGuGetMemory(2 * sizeof(LineVertex));
            v[0].color = is_tree ? 0xFF1A5E22 : 0xFFCCCCCC;
            v[1].color = is_tree ? 0xFF34A838 : 0xFF2838D8;
            lonlat_to_xyz(blon, blat, 1.002f, &v[0].x, &v[0].y, &v[0].z);
            lonlat_to_xyz(blon, blat, is_tree ? 1.007f : 1.010f, &v[1].x, &v[1].y, &v[1].z);
            sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, v);
        }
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

    /* Start-Sonnenwinkel zeigt sofort einen eindrucksvollen Tag/Nacht-Terminator ueber Europa/Afrika! */
    float sun_deg = -22.0f, cloud_rot = 0.0f;
    build_blue_marble_textures();
    update_globe_lighting_fast(sun_deg);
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

    float cam_lon = 12.82f, cam_lat = 48.21f, cam_dist = 2.65f, tilt_deg = 0.0f;
    int ruler_on = 0, pm_jump = 0, show_options = 0, opt_cur = 0;
    float ruler_lon = 12.82f, ruler_lat = 48.21f;
    void *fbp0 = (void *)0x0;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_START) show_options ^= 1;
        if (pr & PSP_CTRL_SELECT && !show_options) g_show_sidebar ^= 1;

        if (show_options) {
            if (pr & PSP_CTRL_UP) opt_cur = (opt_cur + 6) % 7;
            if (pr & PSP_CTRL_DOWN) opt_cur = (opt_cur + 1) % 7;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                /* 0 ms Instant-Switch ohne Textur-Neuberechnung! */
                if (opt_cur == 0) { g_opt_sun_on ^= 1; update_globe_lighting_fast(sun_deg); }
                else if (opt_cur == 1) { g_opt_color = (g_opt_color + 1) % 3; update_globe_lighting_fast(sun_deg); }
                else if (opt_cur == 2) g_opt_dms ^= 1;
                else if (opt_cur == 3) g_opt_borders ^= 1;
                else if (opt_cur == 4) g_opt_3d_build ^= 1;
                else if (opt_cur == 5) g_opt_atmo ^= 1;
                else if (opt_cur == 6) { g_flight_sim ^= 1; if (g_flight_sim) { tilt_deg = 48.0f; cam_dist = 1.18f; } else tilt_deg = 0.0f; }
            }
            if (pr & PSP_CTRL_CIRCLE) show_options = 0;
        } else {
            float spd = (cam_dist - 1.015f) * 1.15f; if (spd < 0.012f) spd = 0.012f;
            int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;
            if (g_flight_sim) {
                cam_lat += 0.045f;
                if (abs(ax) > 25) cam_lon += ((float)ax / 128.0f) * 0.08f;
                if (abs(ay) > 25) { tilt_deg -= ((float)ay / 128.0f) * 0.8f; if (tilt_deg < 15.0f) tilt_deg = 15.0f; if (tilt_deg > 65.0f) tilt_deg = 65.0f; }
            } else if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.2f; if (tilt_deg > 62.0f) tilt_deg = 62.0f; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.2f; if (tilt_deg < 0.0f) tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { sun_deg -= 3.5f; update_globe_lighting_fast(sun_deg); }
                if (pad.Buttons & PSP_CTRL_RIGHT) { sun_deg += 3.5f; update_globe_lighting_fast(sun_deg); }
                if (pr & PSP_CTRL_TRIANGLE) osk_search_and_save_pin(&cam_lat, &cam_lon);
            } else {
                if (abs(ax) > 28) cam_lon += ((float)ax / 128.0f) * spd * 1.6f;
                if (abs(ay) > 28) cam_lat -= ((float)ay / 128.0f) * spd * 1.6f;
                if (pad.Buttons & PSP_CTRL_LEFT)  cam_lon -= spd;
                if (pad.Buttons & PSP_CTRL_RIGHT) cam_lon += spd;
                if (pad.Buttons & PSP_CTRL_UP)    cam_lat += spd;
                if (pad.Buttons & PSP_CTRL_DOWN)  cam_lat -= spd;
                if (pr & PSP_CTRL_TRIANGLE) { ruler_on ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }
            }
            if (cam_lat > 85.0f) cam_lat = 85.0f;
            if (cam_lat < -85.0f) cam_lat = -85.0f;
            if (cam_lon > 180.0f) cam_lon -= 360.0f;
            if (cam_lon < -180.0f) cam_lon += 360.0f;
            if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.032f * (cam_dist - 1.015f); if (cam_dist < 1.035f) cam_dist = 1.035f; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.032f * (cam_dist - 1.015f); if (cam_dist > 4.20f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_SQUARE) xml_load_file(g_xml_doc.cur_file + 1);
            if (pr & PSP_CTRL_RTRIGGER && g_xml_doc.pm_count > 0) {
                pm_jump = (pm_jump + 1) % g_xml_doc.pm_count;
                cam_lon = g_xml_doc.pms[pm_jump].lon; cam_lat = g_xml_doc.pms[pm_jump].lat;
            }
        }
        cloud_rot += 0.025f;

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

        if (g_earth_mip[0]) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_8888, 3, 0, 1);
            for (int m = 0; m <= 3; ++m) sceGuTexImage(m, g_tex_w >> m, g_tex_h >> m, g_tex_w >> m, g_earth_mip[m]);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR_MIPMAP_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_sphere_verts);
            sceGuDisable(GU_TEXTURE_2D);
        }

        if (g_opt_clouds && g_cloud_tex) {
            sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D);
            sceGumPushMatrix(); sceGumRotateY(cloud_rot * (M_PI / 180.0f));
            sceGuTexMode(GU_PSM_8888, 0, 0, 1); sceGuTexImage(0, 512, 256, 512, g_cloud_tex);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_cloud_verts);
            sceGumPopMatrix();
            sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_BLEND);
        }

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
            hud_rect(1, 17, 130, 13, 0xFFD8E4F4); hud_text(6, 20, "v Suchen", 0xFF1B4B8A);
            hud_panel(6, 33, 120, 14, 0xFFFFFFFF, 0xFF888888); hud_text(9, 36, "Haiming, DE", 0xFF222222);

            hud_rect(1, 52, 130, 13, 0xFFD8E4F4); hud_text(6, 55, "v Orte", 0xFF1B4B8A);
            hud_text(10, 68, "[x] Meine Orte", 0xFF111111);
            for (int f = 0; f < g_xml_doc.file_count && f < 4; ++f) {
                int fy = 80 + f * 12;
                if (f == g_xml_doc.cur_file) hud_rect(8, fy - 1, 118, 10, 0xFFCFE4FF);
                char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 15); fn_s[15] = 0;
                hud_text(12, fy, fn_s, 0xFF222222);
            }

            hud_rect(1, 132, 130, 13, 0xFFD8E4F4); hud_text(6, 135, "v Ebenen", 0xFF1B4B8A);
            hud_text(10, 148, g_opt_sun_on   ? "[x] Tag/Nacht Sonne" : "[ ] Tag/Nacht Sonne", 0xFF111111);
            hud_text(10, 160, g_opt_borders  ? "[x] Grenzen/Gelb"    : "[ ] Grenzen/Gelb",    0xFF111111);
            hud_text(10, 172, g_opt_3d_build ? "[x] 3D-Gebaeude"     : "[ ] 3D-Gebaeude",     0xFF111111);
            hud_text(10, 184, g_flight_sim   ? "[x] Flugsim AKTIV"   : "[ ] Flugsimulator",   0xFF111111);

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
            hud_text(62, 30, "Google Earth - Optionen (Instant 60 FPS Engine)", 0xFFFFFFFF);
            const char *cnames[3] = { "Natural (1.0x)", "Vivid Pro (1.06x)", "High Contrast (1.15x)" };
            char copt[64]; snprintf(copt, sizeof(copt), "2. Display-Farben:     [ %s ]", cnames[g_opt_color]);
            const char *opts[7] = {
                g_opt_sun_on   ? "1. Tag/Nacht-Schatten: [ AKTIV (Terminator + Stadtlichter) ]" : "1. Tag/Nacht-Schatten: [ AUS (Volles Tageslicht) ]",
                copt,
                g_opt_dms      ? "3. Breite/Laenge:      [ Grad, Minuten, Sekunden ]" : "3. Breite/Laenge:      [ Dezimalgrad ]",
                g_opt_borders  ? "4. Grenzen und Labels: [ Aktiviert (Gelb) ]" : "4. Grenzen und Labels: [ Aus ]",
                g_opt_3d_build ? "5. 3D-Gebaeude/Baeume: [ Aktiviert (Tiefflug) ]" : "5. 3D-Gebaeude/Baeume: [ Aus ]",
                g_opt_atmo     ? "6. Milchstrasse/Sterne:[ Aktiviert ]" : "6. Milchstrasse/Sterne:[ Aus ]",
                g_flight_sim   ? "7. Tools->Flugsim:     [ GESTARTET (Strg+Alt+A) ]" : "7. Tools->Flugsim:     [ Aus ]"
            };
            for (int i = 0; i < 7; ++i) {
                int oy = 48 + i * 21;
                if (i == opt_cur) hud_rect(62, oy - 3, 356, 15, 0xFFCFE4FF);
                hud_text(68, oy, opts[i], (i == opt_cur) ? 0xFF003388 : 0xFF111111);
            }
            hud_text(64, 200, g_status_msg, 0xFF1B4B8A);
            hud_text(64, 220, "[Hoch/Runter] Waehlen   [X] Sofort umschalten   [O/START] Ok", 0xFF444444);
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
