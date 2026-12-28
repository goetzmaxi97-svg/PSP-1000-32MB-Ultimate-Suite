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
#include <pspnet_resolver.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 11, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static inline float vfpu_sinf(float rad) {
    float res, scale = 2.0f / M_PI;
    __asm__ volatile ("mtv %1, S000\n\tmtv %2, S001\n\tvmul.s S000, S000, S001\n\tvsin.s S000, S000\n\tmfv %0, S000\n\t" : "=r"(res) : "r"(rad), "r"(scale));
    return res;
}
static inline float vfpu_cosf(float rad) {
    float res, scale = 2.0f / M_PI;
    __asm__ volatile ("mtv %1, S000\n\tmtv %2, S001\n\tvmul.s S000, S000, S001\n\tvcos.s S000, S000\n\tmfv %0, S000\n\t" : "=r"(res) : "r"(rad), "r"(scale));
    return res;
}
static inline float vfpu_sqrtf(float x) {
    float res;
    __asm__ volatile ("mtv %1, S000\n\tvsqrt.s S000, S000\n\tmfv %0, S000\n\t" : "=r"(res) : "r"(x));
    return res;
}

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
static uint16_t *g_hd_world     = NULL; /* 2048x1024 RGB565 HD-Offline-Weltkarte im RAM (4 MB) */
static uint16_t *g_earth_mip[3] = { NULL, NULL, NULL };
static uint16_t *g_cloud_tex    = NULL;
static uint16_t *g_font_tex     = NULL;
static uint32_t *g_tile_tex     = NULL;
static int g_tex_w = 512, g_tex_h = 256;
static int g_tile_ready = 0;
static float g_tile_lon0 = 0, g_tile_lon1 = 0, g_tile_lat0 = 0, g_tile_lat1 = 0;

typedef struct __attribute__((packed, aligned(4))) {
    int16_t u, v;
    uint32_t color;
    int8_t nx, ny, nz, pad;
    int16_t x, y, z, pad2;
} GeoCompVertex;

typedef struct { uint32_t color; float x, y, z; } ColorVertex;
typedef struct { uint16_t u, v; uint32_t color; int16_t x, y, z; } Sprite2DVertex;
typedef struct { uint32_t color; int16_t x, y, z; } Flat2DVertex;

#define SPHERE_COLS 96
#define SPHERE_ROWS 48
static GeoCompVertex __attribute__((aligned(16))) g_sphere_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static GeoCompVertex __attribute__((aligned(16))) g_cloud_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static int g_sphere_vcount = 0;

static int g_online_mode = 0;
static int g_color_grade = 1;
static int g_show_clouds = 1;
static int g_show_atmo   = 1;
static int g_gps_follow  = 0;
static int g_show_pins   = 1;
static char g_net_msg[48] = "HD Offline Map 2048x1024 bereit";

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

static int is_land_at(float lon, float lat) {
    return pt_in_poly(lon, lat, P_EU, 15) || pt_in_poly(lon, lat, P_AF, 12) ||
           pt_in_poly(lon, lat, P_NA, 10) || pt_in_poly(lon, lat, P_SA, 9)  ||
           pt_in_poly(lon, lat, P_AS, 14) || pt_in_poly(lon, lat, P_AU, 7);
}

static uint16_t pack_565(int r, int g, int b) {
    if (g_color_grade == 1) { r = (int)(r * 1.08f); g = (int)(g * 1.06f); b = (int)(b * 1.12f); }
    else if (g_color_grade == 2) { r = (int)((r - 12) * 1.18f); g = (int)((g - 10) * 1.15f); b = (int)((b - 8) * 1.22f); }
    if (r < 0) r = 0;
    if (r > 255) r = 255;
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    if (b < 0) b = 0;
    if (b > 255) b = 255;
    return (uint16_t)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));
}

static uint16_t sample_earth_565(float lon, float lat) {
    int land = is_land_at(lon, lat);
    float n1 = vfpu_sinf(lon * 0.16f) * vfpu_cosf(lat * 0.20f);
    float n2 = vfpu_sinf(lon * 0.65f + lat * 0.52f) * 0.42f;
    float n3 = vfpu_cosf(lon * 1.90f - lat * 1.70f) * 0.18f;
    float micro = vfpu_sinf(lon * 5.2f) * vfpu_cosf(lat * 5.2f) * 0.09f;
    float alps = expf(-((lon - 11.5f)*(lon - 11.5f)/32.0f + (lat - 46.8f)*(lat - 46.8f)/6.0f)) * 0.85f;
    float hima = expf(-((lon - 86.0f)*(lon - 86.0f)/160.0f + (lat - 32.0f)*(lat - 32.0f)/24.0f)) * 0.95f;
    float elev = n1 + n2 + n3 + micro + alps + hima;
    float shade = 1.0f + (vfpu_cosf(lon * 0.65f + lat * 0.52f) * 0.30f + micro) * 0.32f;

    int water_inland = 0;
    if (land) {
        /* Grosse Stroeme & Binnenseen (Nil, Amazonas, Donau, Rhein, Bodensee, Viktoriasee, Grosse Seen) */
        if (lat > 2.0f && lat < 31.0f && fabsf(lon - (31.2f + vfpu_sinf(lat * 0.25f) * 0.7f)) < 0.34f) water_inland = 1;
        if (lon > -74.0f && lon < -49.0f && fabsf(lat - (-3.2f + vfpu_sinf(lon * 0.22f) * 0.9f)) < 0.38f) water_inland = 1;
        if (lon > 9.0f && lon < 29.0f && fabsf(lat - (47.5f - (lon - 9.0f) * 0.14f + vfpu_sinf(lon * 0.4f) * 0.35f)) < 0.28f) water_inland = 1;
        if (lon > 6.5f && lon < 9.2f && lat > 47.0f && lat < 51.8f && fabsf(lon - 7.8f) < 0.24f) water_inland = 1;
        if ((lon - 33.0f)*(lon - 33.0f) + (lat + 1.2f)*(lat + 1.2f) < 2.2f) water_inland = 1;
        if ((lon + 84.0f)*(lon + 84.0f)*0.25f + (lat - 45.0f)*(lat - 45.0f) < 6.5f) water_inland = 1;
    }
    if (fabsf(lat) > 74.0f) return pack_565(242, 247, 255);
    if (water_inland) return pack_565(22, 88, 166);
    if (land) {
        int r, g, b;
        if (fabsf(lat) < 27.0f && lon > -15.0f && lon < 56.0f) { r = (int)((208 + elev*18)*shade); g = (int)((166 + elev*15)*shade); b = (int)((96 + elev*11)*shade); }
        else if (elev > 0.76f) { r = 236; g = 238; b = 245; }
        else if (elev > 0.40f) { r = (int)((92 + elev*32)*shade); g = (int)((116 + elev*28)*shade); b = (int)((74 + elev*22)*shade); }
        else { r = (int)((40 + elev*24)*shade); g = (int)((118 + elev*40)*shade); b = (int)((44 + elev*18)*shade); }
        return pack_565(r, g, b);
    }
    int shelf = (elev > 0.30f) ? 46 : ((elev > 0.05f) ? 20 : 0);
    return pack_565(10 + shelf/2, 48 + shelf + (int)(elev*14), 128 + shelf + (int)(elev*24));
}

static void init_hd_offline_map(void) {
    /* 2048x1024 RGB565 HD-Offline-Weltkarte (4 MB) laden oder einmalig auf ms0:/EARTH/world_hd_2048.raw erzeugen */
    size_t hd_bytes = 2048 * 1024 * 2;
    if (!g_hd_world) g_hd_world = (uint16_t *)memalign(16, hd_bytes);
    if (!g_hd_world) return;

    sceIoMkdir("ms0:/EARTH", 0777);
    SceUID fd = sceIoOpen("ms0:/EARTH/world_hd_2048.raw", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        int r = sceIoRead(fd, g_hd_world, hd_bytes);
        sceIoClose(fd);
        if (r == (int)hd_bytes) {
            snprintf(g_net_msg, sizeof(g_net_msg), "HD-Karte 2048x1024 geladen!");
            return;
        }
    }

    for (int y = 0; y < 1024; ++y) {
        float lat = 90.0f - ((float)y / 1023.0f) * 180.0f;
        for (int x = 0; x < 2048; ++x) {
            float lon = -180.0f + ((float)x / 2047.0f) * 360.0f;
            g_hd_world[y * 2048 + x] = sample_earth_565(lon, lat);
        }
    }
    fd = sceIoOpen("ms0:/EARTH/world_hd_2048.raw", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, g_hd_world, hd_bytes); sceIoClose(fd); }
    snprintf(g_net_msg, sizeof(g_net_msg), "HD-Karte 2048x1024 gespeichert!");
}

static void build_edram_textures(void) {
    uint32_t vram_off = 0x00154000u;
    g_tex_w = 512; g_tex_h = 256;

    for (int m = 0; m < 3; ++m) {
        int mw = g_tex_w >> m, mh = g_tex_h >> m;
        size_t sz = (size_t)mw * (size_t)mh * 2;
        uint16_t *lin = (uint16_t *)memalign(16, sz);
        g_earth_mip[m] = (uint16_t *)(0x44000000u + vram_off);
        vram_off += (uint32_t)sz;
        if (lin) {
            int step_x = 2048 / mw, step_y = 1024 / mh;
            for (int y = 0; y < mh; ++y) {
                for (int x = 0; x < mw; ++x) {
                    if (g_hd_world) lin[y * mw + x] = g_hd_world[(y * step_y) * 2048 + (x * step_x)];
                    else lin[y * mw + x] = sample_earth_565(-180.0f + ((float)x/(mw-1))*360.0f, 90.0f - ((float)y/(mh-1))*180.0f);
                }
            }
            swizzle_texture_16(g_earth_mip[m], lin, mw, mh);
            free(lin);
        }
    }

    uint16_t *clin = (uint16_t *)memalign(16, 512 * 256 * 2);
    g_cloud_tex = (uint16_t *)(0x44000000u + vram_off);
    vram_off += 512 * 256 * 2;
    if (clin) {
        for (int y = 0; y < 256; ++y) {
            float lat = 90.0f - ((float)y / 255.0f) * 180.0f;
            for (int x = 0; x < 512; ++x) {
                float lon = -180.0f + ((float)x / 511.0f) * 360.0f;
                float w = vfpu_sinf(lon * 0.22f + vfpu_sinf(lat * 0.15f) * 2.0f) * vfpu_cosf(lat * 0.28f) + vfpu_sinf(lon * 0.7f - lat * 0.6f) * 0.45f;
                int a = (w > 0.35f) ? (int)((w - 0.35f) * 16.0f) : 0;
                if (a > 11) a = 11;
                clin[y * 512 + x] = (uint16_t)((a << 12) | 0x0FFFu);
            }
        }
        swizzle_texture_16(g_cloud_tex, clin, 512, 256);
        free(clin);
    }

    g_font_tex = (uint16_t *)(0x44000000u + vram_off);
    sceKernelDcacheWritebackInvalidateAll();
}

static void update_hd_zoom_patch(float lat, float lon) {
    if (!g_tile_tex) g_tile_tex = (uint32_t *)memalign(16, 256 * 256 * 4);
    if (!g_tile_tex || !g_hd_world) return;

    /* Schneidet beim Hineinzoomen den nativen 2048x1024 HD-Karten-Ausschnitt rund um die Kamera aus */
    g_tile_lon0 = lon - 14.0f; g_tile_lon1 = lon + 14.0f;
    g_tile_lat0 = lat + 8.0f;  g_tile_lat1 = lat - 8.0f;
    if (g_tile_lon0 < -179.0f) g_tile_lon0 = -179.0f;
    if (g_tile_lon1 > 179.0f) g_tile_lon1 = 179.0f;
    if (g_tile_lat0 > 84.0f) g_tile_lat0 = 84.0f;
    if (g_tile_lat1 < -84.0f) g_tile_lat1 = -84.0f;

    for (int py = 0; py < 256; ++py) {
        float tlat = g_tile_lat0 + ((float)py / 255.0f) * (g_tile_lat1 - g_tile_lat0);
        int hy = (int)(((90.0f - tlat) / 180.0f) * 1023.0f);
        if (hy < 0) hy = 0;
        if (hy > 1023) hy = 1023;
        for (int px = 0; px < 256; ++px) {
            float tlon = g_tile_lon0 + ((float)px / 255.0f) * (g_tile_lon1 - g_tile_lon0);
            int hx = (int)(((tlon + 180.0f) / 360.0f) * 2047.0f);
            if (hx < 0) hx = 0;
            if (hx > 2047) hx = 2047;
            uint16_t c565 = g_hd_world[hy * 2048 + hx];
            uint32_t r = ((c565 & 0x1F) << 3);
            uint32_t g = (((c565 >> 5) & 0x3F) << 2);
            uint32_t b = (((c565 >> 11) & 0x1F) << 3);
            g_tile_tex[py * 256 + px] = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    }
    g_tile_ready = 1;
    sceKernelDcacheWritebackInvalidateAll();
}

static void osk_search_and_save_pin(float *cam_lat, float *cam_lon) {
    unsigned short intext[36] = {0}, outtext[36] = {0}, desc[36] = {0};
    const char *d = "Lat,Lon,Name (z.B. 48.20,12.78,Haiming):";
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
        char buf[36] = {0}, pname[20] = "Mein Pin";
        for (int i = 0; outtext[i] && i < 35; ++i) buf[i] = (char)outtext[i];
        float la = 0, lo = 0;
        if (sscanf(buf, "%f,%f,%18[^\r\n]", &la, &lo, pname) >= 2) {
            *cam_lat = la; *cam_lon = lo;
            if (g_xml_doc.pm_count < MAX_PLACEMARKS) {
                int idx = g_xml_doc.pm_count++;
                strncpy(g_xml_doc.pms[idx].name, pname, 23);
                g_xml_doc.pms[idx].lat = la; g_xml_doc.pms[idx].lon = lo; g_xml_doc.pms[idx].alt = 400.0f;
            }
            sceIoMkdir("ms0:/EARTH", 0777);
            SceUID fd = sceIoOpen("ms0:/EARTH/meine_orte.kml", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
            if (fd >= 0) {
                char kml[192];
                int n = snprintf(kml, sizeof(kml), "<Placemark><name>%s</name><Point><coordinates>%.4f,%.4f,400</coordinates></Point></Placemark>\n", pname, lo, la);
                sceIoWrite(fd, kml, n); sceIoClose(fd);
            }
            snprintf(g_net_msg, sizeof(g_net_msg), "Pin '%s' gespeichert!", pname);
        }
    }
}

static void poll_psp290_gps(float *cam_lat, float *cam_lon) {
    SceUID gfd = sceIoOpen("usbgps0:", PSP_O_RDONLY | PSP_O_NBLOCK, 0);
    if (gfd >= 0) {
        char nmea[128] = {0}; int r = sceIoRead(gfd, nmea, sizeof(nmea) - 1); sceIoClose(gfd);
        float glat = 0, glon = 0;
        if (r > 10 && sscanf(nmea, "%f,%f", &glat, &glon) == 2) { *cam_lat = glat; *cam_lon = glon; snprintf(g_net_msg, sizeof(g_net_msg), "PSP-290 GPS Fix OK!"); return; }
    }
    snprintf(g_net_msg, sizeof(g_net_msg), "PSP-290 nicht verbunden");
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f), rlat = lat * (M_PI / 180.0f);
    float clat = vfpu_cosf(rlat);
    *ox = r * clat * vfpu_sinf(rlon);
    *oy = r * vfpu_sinf(rlat);
    *oz = r * clat * vfpu_cosf(rlon);
}

static void build_globe_mesh_16bit(void) {
    g_sphere_vcount = 0;
    for (int r = 0; r < SPHERE_ROWS; ++r) {
        float lat0 = 90.0f - (float)r * (180.0f / SPHERE_ROWS);
        float lat1 = 90.0f - (float)(r + 1) * (180.0f / SPHERE_ROWS);
        int16_t v0 = (int16_t)(((float)r / SPHERE_ROWS) * 32767.0f);
        int16_t v1 = (int16_t)(((float)(r + 1) / SPHERE_ROWS) * 32767.0f);
        for (int c = 0; c < SPHERE_COLS; ++c) {
            float lon0 = -180.0f + (float)c * (360.0f / SPHERE_COLS);
            float lon1 = -180.0f + (float)(c + 1) * (360.0f / SPHERE_COLS);
            int16_t u0 = (int16_t)(((float)c / SPHERE_COLS) * 32767.0f);
            int16_t u1 = (int16_t)(((float)(c + 1) / SPHERE_COLS) * 32767.0f);
            float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
            int16_t us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
            GeoCompVertex q[4], qc[4];
            for (int k = 0; k < 4; ++k) {
                int land = is_land_at(lons[k], lats[k]);
                float alps = expf(-((lons[k]-11.5f)*(lons[k]-11.5f)/28.0f + (lats[k]-46.8f)*(lats[k]-46.8f)/5.0f)) * 0.018f;
                float hima = expf(-((lons[k]-86.0f)*(lons[k]-86.0f)/150.0f + (lats[k]-32.0f)*(lats[k]-32.0f)/22.0f)) * 0.024f;
                float rad = 1.0f + (land ? (0.004f + alps + hima) : 0.0f);
                float nx, ny, nz; lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                q[k].nx = qc[k].nx = (int8_t)(nx * 127.0f);
                q[k].ny = qc[k].ny = (int8_t)(ny * 127.0f);
                q[k].nz = qc[k].nz = (int8_t)(nz * 127.0f);
                q[k].pad = qc[k].pad = 0; q[k].pad2 = qc[k].pad2 = 0;
                q[k].x = (int16_t)(nx * rad * 16384.0f); q[k].y = (int16_t)(ny * rad * 16384.0f); q[k].z = (int16_t)(nz * rad * 16384.0f);
                qc[k].x = (int16_t)(nx * 1.028f * 16384.0f); qc[k].y = (int16_t)(ny * 1.028f * 16384.0f); qc[k].z = (int16_t)(nz * 1.028f * 16384.0f);
                q[k].u = qc[k].u = us[k]; q[k].v = qc[k].v = vs[k];
                q[k].color = land ? 0xFFE8F4FFu : 0xFFFFFFFFu;
                qc[k].color = 0xFFFFFFFFu;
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

static void init_edram_font(void) {
    if (!g_font_tex) return;
    memset(g_font_tex, 0, 128 * 64 * 2);
    for (int ch = 0; ch < 96; ++ch) {
        int gx = (ch % 16) * 8, gy = (ch / 16) * 8;
        for (int r = 0; r < 8; ++r) {
            uint8_t bits = F8[ch][r];
            for (int c = 0; c < 8; ++c)
                if ((bits >> c) & 1) g_font_tex[(gy + r) * 128 + (gx + c)] = 0xFFFFu;
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

static void ge_rect_2d(int x, int y, int w, int h, uint32_t col) {
    Flat2DVertex *v = (Flat2DVertex *)sceGuGetMemory(2 * sizeof(Flat2DVertex));
    v[0].color = col; v[0].x = (int16_t)x; v[0].y = (int16_t)y; v[0].z = 0;
    v[1].color = col; v[1].x = (int16_t)(x + w); v[1].y = (int16_t)(y + h); v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
}
static void ge_panel_2d(int x, int y, int w, int h, uint32_t bg, uint32_t border) {
    ge_rect_2d(x, y, w, h, border); ge_rect_2d(x + 2, y + 2, w - 4, h - 4, bg);
}
static void ge_line_2d(int x0, int y0, int x1, int y1, uint32_t col) {
    Flat2DVertex *v = (Flat2DVertex *)sceGuGetMemory(2 * sizeof(Flat2DVertex));
    v[0].color = col; v[0].x = (int16_t)x0; v[0].y = (int16_t)y0; v[0].z = 0;
    v[1].color = col; v[1].x = (int16_t)x1; v[1].y = (int16_t)y1; v[1].z = 0;
    sceGuDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
}
static void ge_text_2d(int x, int y, const char *s, uint32_t col) {
    int len = (int)strlen(s);
    if (len <= 0 || !g_font_tex) return;
    Sprite2DVertex *v = (Sprite2DVertex *)sceGuGetMemory((size_t)len * 2 * sizeof(Sprite2DVertex));
    sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_4444, 0, 0, 0);
    sceGuTexImage(0, 128, 64, 128, g_font_tex);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    int n = 0;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        int idx = c - 32;
        uint16_t u0 = (uint16_t)((idx % 16) * 8), v0 = (uint16_t)((idx / 16) * 8);
        v[n].u = u0; v[n].v = v0; v[n].color = col; v[n].x = (int16_t)x; v[n].y = (int16_t)y; v[n].z = 0;
        v[n+1].u = (uint16_t)(u0 + 8); v[n+1].v = (uint16_t)(v0 + 8); v[n+1].color = col; v[n+1].x = (int16_t)(x + 8); v[n+1].y = (int16_t)(y + 8); v[n+1].z = 0;
        n += 2; x += 7;
    }
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, v);
    sceGuDisable(GU_TEXTURE_2D);
}
static float haversine_km(float lon1, float lat1, float lon2, float lat2) {
    float r = M_PI / 180.0f, dlat = (lat2 - lat1) * r, dlon = (lon2 - lon1) * r;
    float s1 = vfpu_sinf(dlat*0.5f), s2 = vfpu_sinf(dlon*0.5f);
    float a = s1*s1 + vfpu_cosf(lat1*r)*vfpu_cosf(lat2*r)*s2*s2;
    return 6371.0f * 2.0f * atan2f(vfpu_sqrtf(a), vfpu_sqrtf(1.0f - a));
}

int main(void) {
    scePowerSetClockFrequency(333, 333, 166);
    int thid = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);

    float sun_deg = 25.0f, cloud_rot = 0.0f;
    ScePspDateTime dt;
    if (sceRtcGetCurrentClockLocalTime(&dt) >= 0) sun_deg = (12.0f - ((float)dt.hour + (float)dt.minute / 60.0f)) * 15.0f;

    init_hd_offline_map();
    build_edram_textures();
    init_edram_font();
    build_globe_mesh_16bit();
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
    sceGuEnable(GU_LINE_SMOOTH);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CCW);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish(); sceGuSync(0, 0);
    sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);

    float cam_lon = 12.78f, cam_lat = 48.20f, cam_dist = 2.65f, tilt_deg = 0.0f;
    int ruler_on = 0, auto_spin = 0, pm_jump = 0, show_settings = 0, set_cursor = 0;
    float ruler_lon = 12.78f, ruler_lat = 48.20f;
    update_hd_zoom_patch(cam_lat, cam_lon);

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_START) {
            if (pad.Buttons & PSP_CTRL_LTRIGGER) { osk_search_and_save_pin(&cam_lat, &cam_lon); update_hd_zoom_patch(cam_lat, cam_lon); }
            else show_settings ^= 1;
        }
        if (show_settings) {
            if (pr & PSP_CTRL_UP) set_cursor = (set_cursor + 5) % 6;
            if (pr & PSP_CTRL_DOWN) set_cursor = (set_cursor + 1) % 6;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (set_cursor == 0) { g_online_mode ^= 1; update_hd_zoom_patch(cam_lat, cam_lon); }
                else if (set_cursor == 1) { g_color_grade = (g_color_grade + 1) % 3; init_hd_offline_map(); build_edram_textures(); update_hd_zoom_patch(cam_lat, cam_lon); }
                else if (set_cursor == 2) g_show_clouds ^= 1;
                else if (set_cursor == 3) g_show_atmo ^= 1;
                else if (set_cursor == 4) { g_gps_follow ^= 1; if (g_gps_follow) poll_psp290_gps(&cam_lat, &cam_lon); }
                else if (set_cursor == 5) g_show_pins ^= 1;
            }
            if (pr & PSP_CTRL_CIRCLE) show_settings = 0;
        } else {
            float spd = (cam_dist - 1.05f) * 0.9f; if (spd < 0.05f) spd = 0.05f;
            int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;
            if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.2f; if (tilt_deg > 52.0f) tilt_deg = 52.0f; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.2f; if (tilt_deg < 0.0f) tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  sun_deg -= 3.0f;
                if (pad.Buttons & PSP_CTRL_RIGHT) sun_deg += 3.0f;
                if (pr & PSP_CTRL_TRIANGLE) auto_spin ^= 1;
            } else {
                if (abs(ax) > 28) cam_lon += ((float)ax / 128.0f) * spd * 1.6f;
                if (abs(ay) > 28) cam_lat -= ((float)ay / 128.0f) * spd * 1.6f;
                if (pad.Buttons & PSP_CTRL_LEFT)  cam_lon -= spd;
                if (pad.Buttons & PSP_CTRL_RIGHT) cam_lon += spd;
                if (pad.Buttons & PSP_CTRL_UP)    cam_lat += spd;
                if (pad.Buttons & PSP_CTRL_DOWN)  cam_lat -= spd;
            }
            if (auto_spin) cam_lon += 0.35f;
            if (g_gps_follow) poll_psp290_gps(&cam_lat, &cam_lon);
            if (cam_lat > 85.0f) cam_lat = 85.0f;
            if (cam_lat < -85.0f) cam_lat = -85.0f;
            if (cam_lon > 180.0f) cam_lon -= 360.0f;
            if (cam_lon < -180.0f) cam_lon += 360.0f;
            if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.025f * (cam_dist - 1.05f); if (cam_dist < 1.12f) cam_dist = 1.12f; if (cam_dist < 1.95f) update_hd_zoom_patch(cam_lat, cam_lon); }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.025f * (cam_dist - 1.05f); if (cam_dist > 4.20f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_SQUARE) xml_load_file(g_xml_doc.cur_file + 1);
            if (pr & PSP_CTRL_RTRIGGER && g_xml_doc.pm_count > 0) {
                pm_jump = (pm_jump + 1) % g_xml_doc.pm_count;
                cam_lon = g_xml_doc.pms[pm_jump].lon; cam_lat = g_xml_doc.pms[pm_jump].lat;
                update_hd_zoom_patch(cam_lat, cam_lon);
            }
            if (pr & PSP_CTRL_SELECT) { ruler_on ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }
        }
        cloud_rot += 0.03f;

        sceGuStart(GU_DIRECT, g_gu_list);
        sceGuClearColor(0xFF0A0604); sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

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

        if (g_show_atmo) {
            sceGuEnable(GU_BLEND);
            sceGumPushMatrix(); sceGumLoadIdentity();
            ColorVertex *fresnel = (ColorVertex *)sceGuGetMemory(146 * sizeof(ColorVertex));
            for (int k = 0; k <= 72; ++k) {
                float a = ((float)k / 72.0f) * 2.0f * M_PI;
                float ca = vfpu_cosf(a), sa = vfpu_sinf(a);
                fresnel[k*2].color   = 0x77FF9933; fresnel[k*2].x   = 0.99f * ca; fresnel[k*2].y   = 0.99f * sa; fresnel[k*2].z   = -0.02f;
                fresnel[k*2+1].color = 0x00FF6611; fresnel[k*2+1].x = 1.07f * ca; fresnel[k*2+1].y = 1.07f * sa; fresnel[k*2+1].z = -0.02f;
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 146, 0, fresnel);
            sceGumPopMatrix();
            sceGuDisable(GU_BLEND);
        }

        sceGuEnable(GU_LIGHTING); sceGuEnable(GU_LIGHT0);
        ScePspFVector3 ldir = { vfpu_sinf(sun_deg * (M_PI / 180.0f)), 0.25f, vfpu_cosf(sun_deg * (M_PI / 180.0f)) };
        sceGuLight(0, GU_DIRECTIONAL, GU_DIFFUSE_AND_SPECULAR, &ldir);
        sceGuLightColor(0, GU_DIFFUSE, 0xFFFFFFFF); sceGuLightColor(0, GU_SPECULAR, 0xFF99CCFF);
        sceGuLightAtt(0, 1.0f, 0.0f, 0.0f); sceGuSpecular(12.0f); sceGuAmbient(0xFF3E3630);

        if (g_earth_mip[0]) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_5650, 2, 0, 1);
            for (int m = 0; m <= 2; ++m) sceGuTexImage(m, g_tex_w >> m, g_tex_h >> m, g_tex_w >> m, g_earth_mip[m]);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR_MIPMAP_LINEAR, GU_LINEAR);
            sceGumPushMatrix(); sceGumScale(&(ScePspFVector3){ 2.0f, 2.0f, 2.0f });
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_NORMAL_8BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_sphere_verts);
            sceGumPopMatrix();
            sceGuDisable(GU_TEXTURE_2D);
        }

        if (cam_dist < 1.95f && g_tile_ready && g_tile_tex) {
            typedef struct { float u, v; uint32_t color; float x, y, z; } HdPatchV;
            HdPatchV *tq = (HdPatchV *)sceGuGetMemory(6 * sizeof(HdPatchV));
            float lons[4] = { g_tile_lon0, g_tile_lon1, g_tile_lon0, g_tile_lon1 }, lats[4] = { g_tile_lat0, g_tile_lat0, g_tile_lat1, g_tile_lat1 };
            float us[4] = { 0, 1, 0, 1 }, vs[4] = { 0, 0, 1, 1 };
            HdPatchV c4[4];
            for (int k = 0; k < 4; ++k) { lonlat_to_xyz(lons[k], lats[k], 1.006f, &c4[k].x, &c4[k].y, &c4[k].z); c4[k].u = us[k]; c4[k].v = vs[k]; c4[k].color = 0xFFFFFFFF; }
            tq[0]=c4[0]; tq[1]=c4[2]; tq[2]=c4[1]; tq[3]=c4[1]; tq[4]=c4[2]; tq[5]=c4[3];
            sceGuDisable(GU_LIGHTING); sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_8888, 0, 0, 0); sceGuTexImage(0, 256, 256, 256, g_tile_tex);
            sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, tq);
            sceGuDisable(GU_TEXTURE_2D); sceGuEnable(GU_LIGHTING);
        }

        if (g_show_clouds && g_cloud_tex) {
            sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D);
            sceGumPushMatrix();
            sceGumRotateY(cloud_rot * (M_PI / 180.0f));
            sceGumScale(&(ScePspFVector3){ 2.0f, 2.0f, 2.0f });
            sceGuTexMode(GU_PSM_4444, 0, 0, 1); sceGuTexImage(0, 512, 256, 512, g_cloud_tex);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_NORMAL_8BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_cloud_verts);
            sceGumPopMatrix();
            sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_BLEND);
        }
        sceGuDisable(GU_LIGHT0); sceGuDisable(GU_LIGHTING);

        if (g_show_pins) {
            ColorVertex *iss_orb = (ColorVertex *)sceGuGetMemory(73 * sizeof(ColorVertex));
            float iss_t = (float)(sceKernelGetSystemTimeLow() / 1000000U) * 0.065f;
            for (int k = 0; k <= 72; ++k) {
                float a = ((float)k / 72.0f) * 2.0f * M_PI;
                iss_orb[k].color = 0xFF00D8FF;
                lonlat_to_xyz((a * 180.0f / M_PI) - 180.0f, 51.6f * vfpu_sinf(a + iss_t), 1.064f, &iss_orb[k].x, &iss_orb[k].y, &iss_orb[k].z);
            }
            sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 73, 0, iss_orb);
            for (int p = 0; p < g_xml_doc.pm_count; ++p) {
                ColorVertex *pv = (ColorVertex *)sceGuGetMemory(2 * sizeof(ColorVertex));
                pv[0].color = 0xFF3333FF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.005f, &pv[0].x, &pv[0].y, &pv[0].z);
                pv[1].color = 0xFF55FFFF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.042f, &pv[1].x, &pv[1].y, &pv[1].z);
                sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, pv);
            }
        }

        sceGuViewport(2048, 2048, 480, 272);
        sceGuDisable(GU_DEPTH_TEST); sceGuEnable(GU_BLEND);
        ge_rect_2d(0, 0, 480, 24, 0xDD281A12);
        ge_text_2d(8, 8, "PSP EARTH PRO v11.0 [HD OFFLINE 2048x1024]", 0xFFF2C840);
        char cstr[36]; snprintf(cstr, sizeof(cstr), "%.2fN %.2fE | HD-MAP", cam_lat, cam_lon);
        ge_text_2d(296, 8, cstr, 0xFF55FF55);

        int cx = 326, cy = 44;
        ge_rect_2d(cx - 12, cy - 12, 25, 25, 0xAA1A120C);
        float crad = -cam_lon * (M_PI / 180.0f);
        int nx = cx + (int)(vfpu_sinf(crad) * 9.0f), ny = cy - (int)(vfpu_cosf(crad) * 9.0f);
        ge_line_2d(cx, cy, nx, ny, 0xFF3333FF); ge_text_2d(nx - 3, ny - 4, "N", 0xFF55FFFF);
        ge_rect_2d(170, 140, 9, 1, 0xAAFFFFFF); ge_rect_2d(174, 136, 1, 9, 0xAAFFFFFF);
        if (ruler_on) { char ds[32]; snprintf(ds, sizeof(ds), "RULER: %.1f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat)); ge_text_2d(12, 32, ds, 0xFF00FFFF); }

        ge_rect_2d(348, 28, 128, 224, 0xCC221610);
        ge_text_2d(354, 34, "PLACES (ms0:/EARTH)", 0xFFF2C840);
        for (int f = 0; f < g_xml_doc.file_count && f < 5; ++f) {
            int fy = 48 + f * 13; if (f == g_xml_doc.cur_file) ge_rect_2d(351, fy - 1, 122, 11, 0xFF4E3422);
            char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 16); fn_s[16] = 0;
            ge_text_2d(354, fy, fn_s, (f == g_xml_doc.cur_file) ? 0xFF55FF55 : 0xFFCCCCCC);
        }
        ge_text_2d(354, 118, "HD OFFLINE MAP", 0xFFF2C840);
        ge_text_2d(354, 131, "Res: 2048x1024 HD", 0xFF55FF55);
        ge_text_2d(354, 144, cam_dist < 1.95f ? "Zoom: HD-PATCH AKTIV" : "Zoom: EDRAM Mipmap", 0xFF88E8FF);
        char st2[24]; snprintf(st2, sizeof(st2), "Hoehe: %.0f km", (cam_dist - 1.0f) * 6371.0f); ge_text_2d(354, 157, st2, 0xFFCCCCCC);
        ge_text_2d(354, 184, "[START] Setup-Menue", 0xFFF2C840);
        ge_text_2d(354, 198, "[L+START] Ort+Pin", 0xFF55FF55);
        ge_text_2d(354, 211, "[L+O/U] 3D-Tilt", 0xFFCCCCCC);

        if (show_settings) {
            ge_panel_2d(38, 30, 404, 212, 0xEE1A120C, 0xFFF2C840);
            ge_text_2d(52, 38, "PSP EARTH PRO 3D v11.0 - HD-KARTEN SETUP ([START] Zurueck)", 0xFFF2C840);
            const char *gnames[3] = { "STANDARD (1.0x)", "VIVID CINEMA (1.1x)", "DEEP SPACE (1.2x)" };
            char copt[64]; snprintf(copt, sizeof(copt), "2. Display-Farben:   [ %s ]", gnames[g_color_grade]);
            const char *opts[6] = {
                "1. HD-Offline-Karte: [ 2048x1024 world_hd_2048.raw AKTIV ]",
                copt,
                g_show_clouds ? "3. 3D-Wolken-Layer:  [ EIN (EDRAM 4444 Wolkenschale) ]" : "3. 3D-Wolken-Layer:  [ AUS ]",
                g_show_atmo   ? "4. Fresnel-Horizont: [ EIN (Volumetrischer Atmosphaerensaum) ]" : "4. Fresnel-Horizont: [ AUS ]",
                g_gps_follow  ? "5. PSP-290 USB-GPS:  [ EIN (Live-Position folgen) ]" : "5. PSP-290 USB-GPS:  [ AUS ]",
                g_show_pins   ? "6. 3D-Pins & ISS:    [ EIN (Orte + ISS-Orbit) ]" : "6. 3D-Pins & ISS:    [ AUS ]"
            };
            for (int i = 0; i < 6; ++i) {
                int oy = 58 + i * 21;
                if (i == set_cursor) ge_rect_2d(48, oy - 3, 384, 15, 0xFF4E3422);
                ge_text_2d(54, oy, opts[i], (i == set_cursor) ? 0xFF55FF55 : 0xFFFFFFFF);
            }
            ge_text_2d(52, 192, "Status:", 0xFFF2C840); ge_text_2d(108, 192, g_net_msg, 0xFF88E8FF);
            ge_text_2d(52, 216, "[Hoch/Runter] Waehlen   [X] Umschalten   [O/START] Schliessen", 0xFFCCCCCC);
        }

        ge_rect_2d(0, 255, 480, 17, 0xDD281A12);
        ge_text_2d(6, 260, "[START]Setup [L+START]Ort [X/O]Zoom [L+O/U]Tilt [R]Pin [SEL]km", 0xFFDDDDDD);
        sceGuDisable(GU_BLEND); sceGuEnable(GU_DEPTH_TEST);

        sceGuFinish(); sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }
    if (g_hd_world) free(g_hd_world);
    if (g_tile_tex) free(g_tile_tex);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
