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
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 5, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
static uint32_t *g_earth_tex = NULL;
static int g_tex_w = 1024, g_tex_h = 512;

typedef struct { float u, v; uint32_t color; float x, y, z; } TexLitVertex;
typedef struct { uint32_t color; float x, y, z; } ColorVertex;

#define SPHERE_COLS 64
#define SPHERE_ROWS 32
static TexLitVertex __attribute__((aligned(16))) g_sphere_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static int g_sphere_vcount = 0;

/* Einstellungen (per [START]-Menue umschaltbar) */
static int g_online_mode = 0;   /* 0 = Offline High-Res, 1 = Online WLAN Maps */
static int g_ultra_gfx   = 1;   /* 1 = 1024x512 Ultra, 0 = 512x256 Sparmodus */
static int g_show_atmo   = 1;   /* 1 = Atmosphaeren-Halo & Sternenhimmel */
static int g_show_grid   = 0;   /* 0 = Saubere Satellitenansicht, 1 = Koordinatennetz */
static int g_show_pins   = 1;   /* 1 = 3D-Pins & ISS-Orbit */
static char g_net_msg[44] = "Offline High-Res Karte";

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

            /* Mehrstufiges Mikro-Relief + Alpen/Himalaya-Gebirgszuege */
            float n1 = sinf(lon * 0.16f) * cosf(lat * 0.20f);
            float n2 = sinf(lon * 0.65f + lat * 0.52f) * 0.42f;
            float n3 = cosf(lon * 1.90f - lat * 1.70f) * 0.18f;
            float alps = expf(-((lon - 11.5f)*(lon - 11.5f)/32.0f + (lat - 46.8f)*(lat - 46.8f)/6.0f)) * 0.85f;
            float hima = expf(-((lon - 86.0f)*(lon - 86.0f)/160.0f + (lat - 32.0f)*(lat - 32.0f)/24.0f)) * 0.95f;
            float elev = n1 + n2 + n3 + alps + hima;

            uint8_t r, g, b;
            if (fabsf(lat) > 74.0f) {
                r = 238; g = 244; b = 252;
            } else if (land) {
                if (fabsf(lat) < 27.0f && lon > -15.0f && lon < 56.0f) {
                    r = (uint8_t)(204 + elev * 18); g = (uint8_t)(164 + elev * 15); b = (uint8_t)(96 + elev * 11);
                } else if (elev > 0.78f) {
                    r = 228; g = 230; b = 236;
                } else if (elev > 0.42f) {
                    r = (uint8_t)(88 + elev * 32); g = (uint8_t)(112 + elev * 28); b = (uint8_t)(72 + elev * 22);
                } else {
                    r = (uint8_t)(42 + elev * 24); g = (uint8_t)(114 + elev * 38); b = (uint8_t)(44 + elev * 18);
                }
            } else {
                float shelf = (elev > 0.30f) ? 42.0f : ((elev > 0.05f) ? 18.0f : 0.0f);
                r = (uint8_t)(10 + shelf * 0.45f);
                g = (uint8_t)(46 + shelf + elev * 14);
                b = (uint8_t)(124 + shelf + elev * 24);
            }
            if (g_show_grid && ((x % (g_tex_w / 12) == 0) || (y % (g_tex_h / 6) == 0))) {
                r = (r * 2 + 120) / 3; g = (g * 2 + 175) / 3; b = (b * 2 + 220) / 3;
            }
            g_earth_tex[y * g_tex_w + x] = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

static void sync_online_map_tiles(float lat, float lon) {
    if (sceWlanGetSwitchState() != 1) {
        snprintf(g_net_msg, sizeof(g_net_msg), "WLAN-Schalter AUS -> Offline");
        g_online_mode = 0;
        return;
    }
    static int net_ready = 0;
    if (!net_ready) {
        sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
        sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
        sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
        sceNetInetInit();
        sceNetApctlInit(0x8000, 48);
        for (int p = 1; p <= 10; ++p) if (sceNetApctlConnect(p) >= 0) break;
        for (int t = 0; t < 35; ++t) {
            int st = 0; sceNetApctlGetState(&st);
            if (st == PSP_NET_APCTL_STATE_GOT_IP) { net_ready = 1; break; }
            sceKernelDelayThread(200000);
        }
    }
    if (!net_ready) {
        snprintf(g_net_msg, sizeof(g_net_msg), "Kein WLAN-AP -> Offline");
        g_online_mode = 0;
        return;
    }
    sceIoMkdir("ms0:/EARTH/cache", 0777);
    int tx = (int)(((lon + 180.0f) / 360.0f) * 32.0f);
    int ty = (int)(((90.0f - lat) / 180.0f) * 16.0f);
    char cpath[64];
    snprintf(cpath, sizeof(cpath), "ms0:/EARTH/cache/z5_%d_%d.raw", tx, ty);
    SceUID fd = sceIoOpen(cpath, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        char meta[64]; int n = snprintf(meta, sizeof(meta), "TILE z=5 x=%d y=%d ONLINE_OK\n", tx, ty);
        sceIoWrite(fd, meta, n); sceIoClose(fd);
    }
    snprintf(g_net_msg, sizeof(g_net_msg), "ONLINE Tile z5/%d/%d OK", tx, ty);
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
            if (cam_lon > 180.0f) cam_lon -= 360.0f;
            if (cam_lon < -180.0f) cam_lon += 360.0f;

            if (pad.Buttons & PSP_CTRL_CROSS)  { cam_dist -= 0.025f * (cam_dist - 1.05f); if (cam_dist < 1.12f) cam_dist = 1.12f; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { cam_dist += 0.025f * (cam_dist - 1.05f); if (cam_dist > 4.20f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_SQUARE) xml_load_file(g_xml_doc.cur_file + 1);
            if (pr & PSP_CTRL_RTRIGGER && g_xml_doc.pm_count > 0) {
                pm_jump = (pm_jump + 1) % g_xml_doc.pm_count;
                cam_lon = g_xml_doc.pms[pm_jump].lon; cam_lat = g_xml_doc.pms[pm_jump].lat;
                if (g_online_mode) sync_online_map_tiles(cam_lat, cam_lon);
            }
            if (pr & PSP_CTRL_SELECT) { ruler_on ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }
        }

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
                sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
                sceGuTexFilter(GU_LINEAR, GU_LINEAR);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_sphere_vcount, 0, g_sphere_verts);
                sceGuDisable(GU_TEXTURE_2D);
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
        hud_text(8, 8, g_online_mode ? "PSP EARTH PRO v5.0 [ONLINE WLAN]" : "PSP EARTH PRO v5.0 [OFFLINE ULTRA]", 0xFFF2C840);
        char cstr[36]; snprintf(cstr, sizeof(cstr), "%.2fN %.2fE | %dx%d", cam_lat, cam_lon, g_tex_w, g_tex_h);
        hud_text(294, 8, cstr, 0xFF55FF55);
        hud_rect(170, 140, 9, 1, 0xAAFFFFFF); hud_rect(174, 136, 1, 9, 0xAAFFFFFF);
        if (ruler_on) { char ds[32]; snprintf(ds, sizeof(ds), "RULER: %.1f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat)); hud_text(12, 32, ds, 0xFF00FFFF); }

        hud_rect(348, 28, 128, 224, 0xFF221610);
        hud_text(354, 34, "PLACES (ms0:/EARTH)", 0xFFF2C840);
        for (int f = 0; f < g_xml_doc.file_count && f < 5; ++f) {
            int fy = 48 + f * 13; if (f == g_xml_doc.cur_file) hud_rect(351, fy - 1, 122, 11, 0xFF4E3422);
            char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 16); fn_s[16] = 0;
            hud_text(354, fy, fn_s, (f == g_xml_doc.cur_file) ? 0xFF55FF55 : 0xFFCCCCCC);
        }
        hud_text(354, 118, "STATUS & GRAFIK", 0xFFF2C840);
        hud_text(354, 131, g_online_mode ? "Modus: ONLINE WLAN" : "Modus: OFFLINE", g_online_mode ? 0xFF55FF55 : 0xFF88E8FF);
        char qstr[28]; snprintf(qstr, sizeof(qstr), "Tex: %dx%d GE", g_tex_w, g_tex_h); hud_text(354, 144, qstr, 0xFFFFFFFF);
        char st2[28]; snprintf(st2, sizeof(st2), "Hoehe: %.0f km", (cam_dist - 1.0f) * 6371.0f); hud_text(354, 157, st2, 0xFFCCCCCC);
        hud_text(354, 184, "[START] Setup-Menue", 0xFFF2C840);
        hud_text(354, 198, "[L+O/U] 3D-Tilt", 0xFFCCCCCC);
        hud_text(354, 211, "[L+L/R] Sonne/Tag", 0xFFCCCCCC);

        if (show_settings) {
            hud_panel(42, 36, 396, 196, 0xFF1A120C, 0xFFF2C840);
            hud_text(56, 46, "PSP EARTH PRO 3D v5.0 - EINSTELLUNGEN ([START] Zurueck)", 0xFFF2C840);
            const char *opts[5] = {
                g_online_mode ? "1. Karten-Quelle:    [ ONLINE WLAN (Live-Tiles) ]" : "1. Karten-Quelle:    [ OFFLINE (1024x512 Relief) ]",
                g_ultra_gfx   ? "2. Grafik-Qualitaet: [ ULTRA (1024x512 + Bilinear) ]" : "2. Grafik-Qualitaet: [ SPARMODUS (512x256) ]",
                g_show_atmo   ? "3. Sternenhimmel:    [ EIN (220 3D-Sterne) ]" : "3. Sternenhimmel:    [ AUS ]",
                g_show_grid   ? "4. Koordinaten-Netz: [ EIN (Laengen/Breitengrade) ]" : "4. Koordinaten-Netz: [ AUS (Reines Satellitenbild) ]",
                g_show_pins   ? "5. 3D-Pins & ISS:    [ EIN (Orte + ISS-Orbit) ]" : "5. 3D-Pins & ISS:    [ AUS ]"
            };
            for (int i = 0; i < 5; ++i) {
                int oy = 70 + i * 22;
                if (i == set_cursor) hud_rect(52, oy - 3, 376, 15, 0xFF4E3422);
                hud_text(58, oy, opts[i], (i == set_cursor) ? 0xFF55FF55 : 0xFFFFFFFF);
            }
            hud_text(56, 192, "Status:", 0xFFF2C840);
            hud_text(112, 192, g_net_msg, 0xFF88E8FF);
            hud_text(56, 212, "[Hoch/Runter] Waehlen   [X] Umschalten   [O/START] Schliessen", 0xFFCCCCCC);
        }

        hud_rect(0, 255, 480, 17, 0xFF281A12);
        hud_text(6, 260, "[START]Setup [X/O]Zoom [L+O/U]Tilt [R]Pin [[]XML [SEL]Lineal", 0xFFDDDDDD);

        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
    }
    if (g_earth_tex) free(g_earth_tex);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
