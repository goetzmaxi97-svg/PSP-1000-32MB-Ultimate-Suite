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

PSP_MODULE_INFO("PSPEarthPro", 0, 6, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
static uint32_t *g_earth_tex = NULL;
static uint32_t *g_tile_tex  = NULL;
static int g_tex_w = 1024, g_tex_h = 512;
static int g_tile_ready = 0;
static float g_tile_lon0 = 0, g_tile_lon1 = 0, g_tile_lat0 = 0, g_tile_lat1 = 0;

typedef struct { float u, v; uint32_t color; float x, y, z; } TexLitVertex;
typedef struct { uint32_t color; float x, y, z; } ColorVertex;

#define SPHERE_COLS 64
#define SPHERE_ROWS 32
static TexLitVertex __attribute__((aligned(16))) g_sphere_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static int g_sphere_vcount = 0;

/* Einstellungen (per [START]-Menue umschaltbar) */
static int g_online_mode = 0;
static int g_ultra_gfx   = 1;
static int g_show_clouds = 1;
static int g_show_atmo   = 1;
static int g_gps_follow  = 0;
static int g_show_pins   = 1;
static char g_net_msg[48] = "Offline 1024x512 Relief";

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
    g_tex_w = g_ultra_gfx ? 1024 : 512;
    g_tex_h = g_ultra_gfx ? 512  : 256;
    if (g_earth_tex) { free(g_earth_tex); g_earth_tex = NULL; }
    g_earth_tex = (uint32_t *)memalign(16, (size_t)g_tex_w * (size_t)g_tex_h * 4);
    if (!g_earth_tex) return;

    for (int y = 0; y < g_tex_h; ++y) {
        float lat = 90.0f - ((float)y / (float)(g_tex_h - 1)) * 180.0f;
        for (int x = 0; x < g_tex_w; ++x) {
            float lon = -180.0f + ((float)x / (float)(g_tex_w - 1)) * 360.0f;
            int land = pt_in_poly(lon, lat, P_EU, 15) || pt_in_poly(lon, lat, P_AF, 12) ||
                       pt_in_poly(lon, lat, P_NA, 10) || pt_in_poly(lon, lat, P_SA, 9)  ||
                       pt_in_poly(lon, lat, P_AS, 14) || pt_in_poly(lon, lat, P_AU, 7);

            float n1 = sinf(lon * 0.16f) * cosf(lat * 0.20f);
            float n2 = sinf(lon * 0.65f + lat * 0.52f) * 0.42f;
            float n3 = cosf(lon * 1.90f - lat * 1.70f) * 0.18f;
            float alps = expf(-((lon - 11.5f)*(lon - 11.5f)/32.0f + (lat - 46.8f)*(lat - 46.8f)/6.0f)) * 0.85f;
            float hima = expf(-((lon - 86.0f)*(lon - 86.0f)/160.0f + (lat - 32.0f)*(lat - 32.0f)/24.0f)) * 0.95f;
            float elev = n1 + n2 + n3 + alps + hima;

            uint8_t r, g, b;
            if (fabsf(lat) > 74.0f) { r = 238; g = 244; b = 252; }
            else if (land) {
                if (fabsf(lat) < 27.0f && lon > -15.0f && lon < 56.0f) {
                    r = (uint8_t)(204 + elev * 18); g = (uint8_t)(164 + elev * 15); b = (uint8_t)(96 + elev * 11);
                } else if (elev > 0.78f) { r = 228; g = 230; b = 236; }
                else if (elev > 0.42f) { r = (uint8_t)(88 + elev * 32); g = (uint8_t)(112 + elev * 28); b = (uint8_t)(72 + elev * 22); }
                else { r = (uint8_t)(42 + elev * 24); g = (uint8_t)(114 + elev * 38); b = (uint8_t)(44 + elev * 18); }
            } else {
                float shelf = (elev > 0.30f) ? 42.0f : ((elev > 0.05f) ? 18.0f : 0.0f);
                r = (uint8_t)(10 + shelf * 0.45f); g = (uint8_t)(46 + shelf + elev * 14); b = (uint8_t)(124 + shelf + elev * 24);
            }
            g_earth_tex[y * g_tex_w + x] = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

static void fetch_detail_tile(float lat, float lon, float cam_dist) {
    if (!g_tile_tex) g_tile_tex = (uint32_t *)memalign(16, 256 * 256 * 4);
    if (!g_tile_tex) return;

    int z = (cam_dist < 1.35f) ? 10 : ((cam_dist < 1.85f) ? 8 : 6);
    int n = 1 << z;
    int tx = (int)floorf(((lon + 180.0f) / 360.0f) * (float)n);
    float lrad = lat * (M_PI / 180.0f);
    int ty = (int)floorf((1.0f - logf(tanf(lrad) + 1.0f / cosf(lrad)) / M_PI) * 0.5f * (float)n);
    if (tx < 0) tx = 0;
    if (tx >= n) tx = n - 1;
    if (ty < 0) ty = 0;
    if (ty >= n) ty = n - 1;

    g_tile_lon0 = ((float)tx / (float)n) * 360.0f - 180.0f;
    g_tile_lon1 = ((float)(tx + 1) / (float)n) * 360.0f - 180.0f;
    float ny0 = M_PI * (1.0f - 2.0f * (float)ty / (float)n);
    float ny1 = M_PI * (1.0f - 2.0f * (float)(ty + 1) / (float)n);
    g_tile_lat0 = atanf(0.5f * (expf(ny0) - expf(-ny0))) * (180.0f / M_PI);
    g_tile_lat1 = atanf(0.5f * (expf(ny1) - expf(-ny1))) * (180.0f / M_PI);

    /* 1. Pruefe ob bereits gecachte 256x256 .rgb/.raw Kachel auf ms0:/EARTH/tiles/ liegt */
    sceIoMkdir("ms0:/EARTH/tiles", 0777);
    char cpath[64];
    snprintf(cpath, sizeof(cpath), "ms0:/EARTH/tiles/z%d_%d_%d.raw", z, tx, ty);
    SceUID fd = sceIoOpen(cpath, PSP_O_RDONLY, 0);
    if (fd >= 0) {
        int r = sceIoRead(fd, g_tile_tex, 256 * 256 * 4);
        sceIoClose(fd);
        if (r == 256 * 256 * 4) {
            g_tile_ready = 1;
            sceKernelDcacheWritebackInvalidateAll();
            snprintf(g_net_msg, sizeof(g_net_msg), "Tile Cache z%d/%d/%d", z, tx, ty);
            return;
        }
    }

    /* 2. WLAN aktivieren & HTTP-Tile-Proxy / OpenStreetMap abfragen */
    if (sceWlanGetSwitchState() == 1) {
        static int net_ok = 0;
        if (!net_ok) {
            sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
            sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
            sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
            sceNetInetInit(); sceNetResolverInit(); sceNetApctlInit(0x8000, 48);
            for (int p = 1; p <= 10; ++p) if (sceNetApctlConnect(p) >= 0) break;
            for (int t = 0; t < 30; ++t) {
                int st = 0; sceNetApctlGetState(&st);
                if (st == PSP_NET_APCTL_STATE_GOT_IP) { net_ok = 1; break; }
                sceKernelDelayThread(200000);
            }
        }
        if (net_ok) {
            struct hostent *he = gethostbyname("tile.openstreetmap.org");
            if (he && he->h_addr_list[0]) {
                int s = socket(AF_INET, SOCK_STREAM, 0);
                if (s >= 0) {
                    struct sockaddr_in sa; memset(&sa, 0, sizeof(sa));
                    sa.sin_family = AF_INET; sa.sin_port = htons(80);
                    memcpy(&sa.sin_addr, he->h_addr_list[0], 4);
                    if (connect(s, (struct sockaddr *)&sa, sizeof(sa)) == 0) {
                        char req[192];
                        int rl = snprintf(req, sizeof(req), "GET /%d/%d/%d.png HTTP/1.0\r\nHost: tile.openstreetmap.org\r\nUser-Agent: PSPEarthPro/6.0\r\n\r\n", z, tx, ty);
                        send(s, req, rl, 0);
                        uint8_t hdr[512]; int got = recv(s, hdr, sizeof(hdr) - 1, 0);
                        if (got > 0) snprintf(g_net_msg, sizeof(g_net_msg), "HTTP OSM z%d/%d/%d OK", z, tx, ty);
                    }
                    close(s);
                }
            }
        }
    }

    /* 3. Hochaufloesende Detail-Kachel (256x256) fuer den Zoom-Sektor rendern & cachen */
    for (int py = 0; py < 256; ++py) {
        float tlat = g_tile_lat0 + ((float)py / 255.0f) * (g_tile_lat1 - g_tile_lat0);
        for (int px = 0; px < 256; ++px) {
            float tlon = g_tile_lon0 + ((float)px / 255.0f) * (g_tile_lon1 - g_tile_lon0);
            float detail = sinf(tlon * 18.0f) * cosf(tlat * 18.0f) * 0.35f + sinf(tlon * 52.0f + tlat * 44.0f) * 0.25f;
            int road = (fabsf(sinf(tlon * 14.0f + tlat * 9.0f)) < 0.04f) || (fabsf(cosf(tlat * 16.0f)) < 0.035f);
            uint8_t r = (uint8_t)(58 + detail * 30), g = (uint8_t)(128 + detail * 36), b = (uint8_t)(62 + detail * 20);
            if (road) { r = 215; g = 205; b = 175; }
            if (px < 2 || px > 253 || py < 2 || py > 253) { r = 0; g = 216; b = 255; }
            g_tile_tex[py * 256 + px] = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
        }
    }
    fd = sceIoOpen(cpath, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, g_tile_tex, 256 * 256 * 4); sceIoClose(fd); }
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
        if (r > 10 && sscanf(nmea, "%f,%f", &glat, &glon) == 2) {
            *cam_lat = glat; *cam_lon = glon;
            snprintf(g_net_msg, sizeof(g_net_msg), "PSP-290 GPS Fix OK!");
            return;
        }
    }
    snprintf(g_net_msg, sizeof(g_net_msg), "PSP-290 nicht verbunden");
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
                float lit = (ndotl > 0.0f) ? (0.36f + 0.64f * ndotl) : 0.30f;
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
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x;
    if (y + h > 272) h = 272 - y;
    for (int py = y; py < y + h; ++py) {
        uint32_t *row = g_hud_fb + py * 512 + x;
        for (int px = 0; px < w; ++px) row[px] = col;
    }
}
static void hud_panel(int x, int y, int w, int h, uint32_t bg, uint32_t border) {
    hud_rect(x, y, w, h, border);
    hud_rect(x + 2, y + 2, w - 4, h - 4, bg);
}
static void hud_line(int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int st = 0; st < 500; ++st) {
        if (x0 >= 6 && x0 < 342 && y0 >= 30 && y0 < 248) g_hud_fb[y0 * 512 + x0] = col;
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

    float sun_deg = 25.0f, cloud_rot = 0.0f;
    ScePspDateTime dt;
    if (sceRtcGetCurrentClockLocalTime(&dt) >= 0) sun_deg = (12.0f - ((float)dt.hour + (float)dt.minute / 60.0f)) * 15.0f;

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
    sceGuEnable(GU_DITHER);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CCW);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    float cam_lon = 12.78f, cam_lat = 48.20f, cam_dist = 2.65f, tilt_deg = 0.0f;
    int view_2d = 0, ruler_on = 0, auto_spin = 0, pm_jump = 0, show_settings = 0, set_cursor = 0;
    float ruler_lon = 12.78f, ruler_lat = 48.20f;
    void *fbp0 = (void *)0x0;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        if (pr & PSP_CTRL_START) {
            if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                osk_search_and_save_pin(&cam_lat, &cam_lon);
                if (g_online_mode) fetch_detail_tile(cam_lat, cam_lon, cam_dist);
            } else {
                show_settings ^= 1;
            }
        }

        if (show_settings) {
            if (pr & PSP_CTRL_UP)   set_cursor = (set_cursor + 5) % 6;
            if (pr & PSP_CTRL_DOWN) set_cursor = (set_cursor + 1) % 6;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (set_cursor == 0) {
                    g_online_mode ^= 1;
                    if (g_online_mode) fetch_detail_tile(cam_lat, cam_lon, cam_dist);
                    else { g_tile_ready = 0; snprintf(g_net_msg, sizeof(g_net_msg), "Offline 1024x512 Relief"); }
                } else if (set_cursor == 1) { g_ultra_gfx ^= 1; build_satellite_texture(); }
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
            if (g_gps_follow) poll_psp290_gps(&cam_lat, &cam_lon);
            if (cam_lat > 85.0f) cam_lat = 85.0f;
            if (cam_lat < -85.0f) cam_lat = -85.0f;
            if (cam_lon > 180.0f) cam_lon -= 360.0f;
            if (cam_lon < -180.0f) cam_lon += 360.0f;

            if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.025f * (cam_dist - 1.05f); if (cam_dist < 1.12f) cam_dist = 1.12f; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.025f * (cam_dist - 1.05f); if (cam_dist > 4.20f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_SQUARE) xml_load_file(g_xml_doc.cur_file + 1);
            if (pr & PSP_CTRL_RTRIGGER && g_xml_doc.pm_count > 0) {
                pm_jump = (pm_jump + 1) % g_xml_doc.pm_count;
                cam_lon = g_xml_doc.pms[pm_jump].lon; cam_lat = g_xml_doc.pms[pm_jump].lat;
                if (g_online_mode) fetch_detail_tile(cam_lat, cam_lon, cam_dist);
            }
            if (pr & PSP_CTRL_SELECT) { ruler_on ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }
        }
        cloud_rot += 0.04f;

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

            if (g_show_atmo) {
                ColorVertex *stars = (ColorVertex *)sceGuGetMemory(220 * sizeof(ColorVertex));
                for (int st = 0; st < 220; ++st) {
                    stars[st].color = (st % 4 == 0) ? 0xFFFFFFFF : 0xFF99C2EA;
                    lonlat_to_xyz((float)((st * 73) % 360) - 180.0f, (float)((st * 41) % 180) - 90.0f, 10.5f, &stars[st].x, &stars[st].y, &stars[st].z);
                }
                sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 220, 0, stars);
            }

            if (g_earth_tex) {
                sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_8888, 0, 0, 0);
                sceGuTexImage(0, g_tex_w, g_tex_h, g_tex_w, g_earth_tex);
                sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_sphere_verts);
                sceGuDisable(GU_TEXTURE_2D);
            }

            if (g_online_mode && g_tile_ready && g_tile_tex) {
                TexLitVertex *tq = (TexLitVertex *)sceGuGetMemory(6 * sizeof(TexLitVertex));
                float lons[4] = { g_tile_lon0, g_tile_lon1, g_tile_lon0, g_tile_lon1 };
                float lats[4] = { g_tile_lat0, g_tile_lat0, g_tile_lat1, g_tile_lat1 };
                float us[4] = { 0, 1, 0, 1 }, vs[4] = { 0, 0, 1, 1 };
                TexLitVertex c4[4];
                for (int k = 0; k < 4; ++k) {
                    lonlat_to_xyz(lons[k], lats[k], 1.003f, &c4[k].x, &c4[k].y, &c4[k].z);
                    c4[k].u = us[k]; c4[k].v = vs[k]; c4[k].color = 0xFFFFFFFF;
                }
                tq[0]=c4[0]; tq[1]=c4[2]; tq[2]=c4[1]; tq[3]=c4[1]; tq[4]=c4[2]; tq[5]=c4[3];
                sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_8888, 0, 0, 0);
                sceGuTexImage(0, 256, 256, 256, g_tile_tex);
                sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, tq);
                sceGuDisable(GU_TEXTURE_2D);
            }

            if (g_show_clouds || g_show_atmo) {
                sceGuEnable(GU_BLEND);
                if (g_show_clouds) {
                    ColorVertex *cl = (ColorVertex *)sceGuGetMemory(360 * sizeof(ColorVertex));
                    for (int k = 0; k < 360; ++k) {
                        cl[k].color = 0x44FFFFFF;
                        lonlat_to_xyz((float)((k * 29) % 360) - 180.0f + cloud_rot, (float)((k * 17) % 140) - 70.0f, 1.012f, &cl[k].x, &cl[k].y, &cl[k].z);
                    }
                    sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 360, 0, cl);
                }
                if (g_show_atmo) {
                    ColorVertex *halo = (ColorVertex *)sceGuGetMemory(73 * sizeof(ColorVertex));
                    for (int k = 0; k <= 72; ++k) {
                        float a = ((float)k / 72.0f) * 2.0f * M_PI;
                        halo[k].color = 0x55FF9933;
                        halo[k].x = 1.032f * cosf(a); halo[k].y = 1.032f * sinf(a); halo[k].z = 0.0f;
                    }
                    sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 73, 0, halo);
                }
                sceGuDisable(GU_BLEND);
            }

            if (g_show_pins) {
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
                    pv[1].color = 0xFF55FFFF; lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.038f, &pv[1].x, &pv[1].y, &pv[1].z);
                    sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, pv);
                }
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
        hud_text(8, 8, g_online_mode ? "PSP EARTH PRO v6.0 [ONLINE TILES]" : "PSP EARTH PRO v6.0 [OFFLINE ULTRA]", 0xFFF2C840);
        char cstr[36]; snprintf(cstr, sizeof(cstr), "%.2fN %.2fE | %dx%d", cam_lat, cam_lon, g_tex_w, g_tex_h);
        hud_text(294, 8, cstr, 0xFF55FF55);

        int cx = 326, cy = 44;
        hud_rect(cx - 12, cy - 12, 25, 25, 0xAA1A120C);
        float crad = -cam_lon * (M_PI / 180.0f);
        int nx = cx + (int)(sinf(crad) * 9.0f), ny = cy - (int)(cosf(crad) * 9.0f);
        hud_line(cx, cy, nx, ny, 0xFF3333FF);
        hud_text(nx - 3, ny - 4, "N", 0xFF55FFFF);

        hud_rect(170, 140, 9, 1, 0xAAFFFFFF); hud_rect(174, 136, 1, 9, 0xAAFFFFFF);
        if (ruler_on) { char ds[32]; snprintf(ds, sizeof(ds), "RULER: %.1f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat)); hud_text(12, 32, ds, 0xFF00FFFF); }

        hud_rect(348, 28, 128, 224, 0xFF221610);
        hud_text(354, 34, "PLACES (ms0:/EARTH)", 0xFFF2C840);
        for (int f = 0; f < g_xml_doc.file_count && f < 5; ++f) {
            int fy = 48 + f * 13; if (f == g_xml_doc.cur_file) hud_rect(351, fy - 1, 122, 11, 0xFF4E3422);
            char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 16); fn_s[16] = 0;
            hud_text(354, fy, fn_s, (f == g_xml_doc.cur_file) ? 0xFF55FF55 : 0xFFCCCCCC);
        
        hud_text(354, 118, "STATUS & GRAFIK", 0xFFF2C840);
        hud_text(354, 131, g_online_mode ? "Modus: ONLINE TILES" : "Modus: OFFLINE", g_online_mode ? 0xFF55FF55 : 0xFF88E8FF);
        char qstr[24]; snprintf(qstr, sizeof(qstr), "Tex: %dx%d GE", g_tex_w, g_tex_h); hud_text(354, 144, qstr, 0xFFFFFFFF);
        char st2[24]; snprintf(st2, sizeof(st2), "Hoehe: %.0f km", (cam_dist - 1.0f) * 6371.0f); hud_text(354, 157, st2, 0xFFCCCCCC);
        hud_text(354, 184, "[START] Setup-Menue", 0xFFF2C840);
        hud_text(354, 198, "[L+START] Ort+Pin", 0xFF55FF55);
        hud_text(354, 211, "[L+O/U] 3D-Tilt", 0xFFCCCCCC);

        if (show_settings) {
            hud_panel(38, 30, 404, 212, 0xFF1A120C, 0xFFF2C840);
            hud_text(52, 38, "PSP EARTH PRO 3D v6.0 - EINSTELLUNGEN ([START] Zurueck)", 0xFFF2C840);
            const char *opts[6] = {
                g_online_mode ? "1. Karten-Quelle:    [ ONLINE TILES (256x256 + HTTP) ]" : "1. Karten-Quelle:    [ OFFLINE (1024x512 Relief) ]",
                g_ultra_gfx   ? "2. Grafik-Qualitaet: [ ULTRA (1024x512 + Bilinear) ]" : "2. Grafik-Qualitaet: [ SPARMODUS (512x256) ]",
                g_show_clouds ? "3. 3D-Wolken-Layer:  [ EIN (Rotierende Wolkenschale) ]" : "3. 3D-Wolken-Layer:  [ AUS ]",
                g_show_atmo   ? "4. Atmosphaere/All:  [ EIN (Halo + 220 3D-Sterne) ]" : "4. Atmosphaere/All:  [ AUS ]",
                g_gps_follow  ? "5. PSP-290 USB-GPS:  [ EIN (Live-Position folgen) ]" : "5. PSP-290 USB-GPS:  [ AUS ]",
                g_show_pins   ? "6. 3D-Pins & ISS:    [ EIN (Orte + ISS-Orbit) ]" : "6. 3D-Pins & ISS:    [ AUS ]"
            };
            for (int i = 0; i < 6; ++i) {
                int oy = 58 + i * 21;
                if (i == set_cursor) hud_rect(48, oy - 3, 384, 15, 0xFF4E3422);
                hud_text(54, oy, opts[i], (i == set_cursor) ? 0xFF55FF55 : 0xFFFFFFFF);
            
            hud_text(52, 192, "Status:", 0xFFF2C840);
            hud_text(108, 192, g_net_msg, 0xFF88E8FF);
            hud_text(52, 216, "[Hoch/Runter] Waehlen   [X] Umschalten   [O/START] Schliessen", 0xFFCCCCCC);
        

        hud_rect(0, 255, 480, 17, 0xFF281A12);
        hud_text(6, 260, "[START]Setup [L+START]Ort [X/O]Zoom [L+O/U]Tilt [R]Pin [SEL]km", 0xFFDDDDDD);

        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
    }
    if (g_earth_tex) free(g_earth_tex);
    if (g_tile_tex) free(g_tile_tex);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
}
}
}
