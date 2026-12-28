#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputility.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

/* Hardware GE Display-Liste & 16-Bit Z-Buffer im EDRAM */
static unsigned int __attribute__((aligned(16))) g_gu_list[65536];
/* 512x256 Satelliten-Textur im uncached VRAM (0x44154000) */
static uint32_t *g_earth_tex = (uint32_t *)0x44154000;

typedef struct {
    float u, v;
    uint32_t color;
    float x, y, z;
} TexLitVertex;

typedef struct {
    uint32_t color;
    float x, y, z;
} ColorVertex;

/* 3D-UV-Kugel-Mesh (48x24 Segmente) */
#define SPHERE_COLS 48
#define SPHERE_ROWS 24
static TexLitVertex __attribute__((aligned(16))) g_sphere_verts[SPHERE_ROWS * SPHERE_COLS * 6];
static int g_sphere_vcount = 0;

/* Kontinent-Polygone fuer hochaufloesende Satellitentextur-Generierung */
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

/* Erzeugt 512x256 Satelliten- & Relief-Textur direkt im schnellen EDRAM-VRAM */
static void build_satellite_texture(void) {
    for (int y = 0; y < 256; ++y) {
        float lat = 90.0f - ((float)y / 255.0f) * 180.0f;
        for (int x = 0; x < 512; ++x) {
            float lon = -180.0f + ((float)x / 511.0f) * 360.0f;
            int land = pt_in_poly(lon, lat, P_EU, 15) || pt_in_poly(lon, lat, P_AF, 12) ||
                       pt_in_poly(lon, lat, P_NA, 10) || pt_in_poly(lon, lat, P_SA, 9)  ||
                       pt_in_poly(lon, lat, P_AS, 14) || pt_in_poly(lon, lat, P_AU, 7);
            float n1 = sinf(lon * 0.18f) * cosf(lat * 0.22f);
            float n2 = sinf(lon * 0.55f + lat * 0.45f) * 0.5f;
            float elev = n1 + n2;
            uint8_t r, g, b;
            if (fabsf(lat) > 74.0f) {
                /* Polar-Eiskappen */
                r = 235; g = 242; b = 250;
            } else if (land) {
                if (fabsf(lat) < 26.0f && lon > -15.0f && lon < 55.0f) {
                    /* Sahara / Arabische Wueste (Sandgold) */
                    r = (uint8_t)(195 + elev * 20); g = (uint8_t)(158 + elev * 16); b = (uint8_t)(95 + elev * 12);
                } else if (elev > 0.75f) {
                    /* Hochgebirge / Alpen / Himalaya (Fels & Schnee) */
                    r = 215; g = 215; b = 220;
                } else {
                    /* Satelliten-Vegetation & Relief-Schattierung */
                    r = (uint8_t)(48 + elev * 24);
                    g = (uint8_t)(118 + elev * 34);
                    b = (uint8_t)(46 + elev * 16);
                }
            } else {
                /* Tiefsee-Bathymetrie & Kuestenschelf */
                float shelf = (elev > 0.35f) ? 35.0f : 0.0f;
                r = (uint8_t)(14 + shelf * 0.5f);
                g = (uint8_t)(52 + shelf + elev * 12);
                b = (uint8_t)(128 + shelf + elev * 22);
            }
            /* Feines 30-Grad Satelliten-Koordinatennetz einweben */
            if ((x % 42 == 0) || (y % 42 == 0)) {
                r = (uint8_t)((r * 3 + 90) / 4);
                g = (uint8_t)((g * 3 + 120) / 4);
                b = (uint8_t)((b * 3 + 150) / 4);
            }
            g_earth_tex[y * 512 + x] = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f);
    float rlat = lat * (M_PI / 180.0f);
    *ox = r * cosf(rlat) * sinf(rlon);
    *oy = r * sinf(rlat);
    *oz = r * cosf(rlat) * cosf(rlon);
}

/* Baut das 3D-Globus-Mesh inkl. Sonnenstand-Lichtberechnung (Tag/Nacht-Terminator) */
static void build_globe_mesh(float sun_angle_deg) {
    g_sphere_vcount = 0;
    float srad = sun_angle_deg * (M_PI / 180.0f);
    float sx = sinf(srad), sy = 0.25f, sz = cosf(srad);
    float slen = sqrtf(sx*sx + sy*sy + sz*sz);
    sx /= slen; sy /= slen; sz /= slen;

    for (int r = 0; r < SPHERE_ROWS; ++r) {
        float lat0 = 90.0f - (float)r * (180.0f / SPHERE_ROWS);
        float lat1 = 90.0f - (float)(r + 1) * (180.0f / SPHERE_ROWS);
        float v0 = (float)r / SPHERE_ROWS;
        float v1 = (float)(r + 1) / SPHERE_ROWS;
        for (int c = 0; c < SPHERE_COLS; ++c) {
            float lon0 = -180.0f + (float)c * (360.0f / SPHERE_COLS);
            float lon1 = -180.0f + (float)(c + 1) * (360.0f / SPHERE_COLS);
            float u0 = (float)c / SPHERE_COLS;
            float u1 = (float)(c + 1) / SPHERE_COLS;

            float lons[4] = { lon0, lon1, lon0, lon1 };
            float lats[4] = { lat0, lat0, lat1, lat1 };
            float us[4]   = { u0, u1, u0, u1 };
            float vs[4]   = { v0, v0, v1, v1 };
            TexLitVertex q[4];
            for (int k = 0; k < 4; ++k) {
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &q[k].x, &q[k].y, &q[k].z);
                q[k].u = us[k]; q[k].v = vs[k];
                float ndotl = q[k].x * sx + q[k].y * sy + q[k].z * sz;
                float lit = (ndotl > 0.0f) ? (0.32f + 0.68f * ndotl) : 0.26f; /* Nachtseite leicht sichtbar */
                uint8_t lv = (uint8_t)(lit * 255.0f);
                q[k].color = 0xFF000000u | ((uint32_t)lv << 16) | ((uint32_t)lv << 8) | (uint32_t)lv;
            }
            g_sphere_verts[g_sphere_vcount++] = q[0];
            g_sphere_verts[g_sphere_vcount++] = q[2];
            g_sphere_verts[g_sphere_vcount++] = q[1];
            g_sphere_verts[g_sphere_vcount++] = q[1];
            g_sphere_verts[g_sphere_vcount++] = q[2];
            g_sphere_verts[g_sphere_vcount++] = q[3];
        }
    }
}
            sceGumRotateX(cam_lat * (M_PI / 180.0f));
            sceGumRotateY(-cam_lon * (M_PI / 180.0f));

            /* 1. Satelliten-texturierte 3D-Erdkugel zeichnen */
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_8888, 0, 0, 0);
            sceGuTexImage(0, 512, 256, 512, g_earth_tex);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
            sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                            g_sphere_vcount, 0, g_sphere_verts);
            sceGuDisable(GU_TEXTURE_2D);

            /* 2. .xml / .kml Pfade & 3D-Hoehentuerme direkt im 3D-Raum rendern */
            for (int s = 0; s < g_xml_doc.shape_count; ++s) {
                XmlShape *sh = &g_xml_doc.shapes[s];
                ColorVertex *lv = (ColorVertex *)sceGuGetMemory(sh->num_pts * 2 * sizeof(ColorVertex));
                int vc = 0;
                for (int i = 0; i < sh->num_pts; ++i) {
                    float h_scale = 1.006f + (sh->pts[i].z / 150000.0f);
                    lv[vc].color = sh->color;
                    lonlat_to_xyz(sh->pts[i].x, sh->pts[i].y, h_scale, &lv[vc].x, &lv[vc].y, &lv[vc].z);
                    vc++;
                }
                sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, vc, 0, lv);
            }

            /* 3. 3D-Hoehensaeulen fuer alle XML-Placemarks */
            for (int p = 0; p < g_xml_doc.pm_count; ++p) {
                ColorVertex *pv = (ColorVertex *)sceGuGetMemory(2 * sizeof(ColorVertex));
                float top_r = 1.02f + (g_xml_doc.pms[p].alt / 35000.0f);
                pv[0].color = 0xFF3333FF;
                lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, 1.002f, &pv[0].x, &pv[0].y, &pv[0].z);
                pv[1].color = 0xFF55FFFF;
                lonlat_to_xyz(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, top_r, &pv[1].x, &pv[1].y, &pv[1].z);
                sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 2, 0, pv);
            }
        }

        sceGuFinish();
        sceGuSync(0, 0);

        g_hud_fb = (uint32_t *)(0x44000000u + (uint32_t)fbp0);

        if (view_2d) {
            hud_rect(4, 28, 340, 224, 0xFF140D0A);
            float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
            for (int s = 0; s < g_xml_doc.shape_count; ++s) {
                for (int i = 0; i < g_xml_doc.shapes[s].num_pts; ++i) {
                    float vx = g_xml_doc.shapes[s].pts[i].x, vy = g_xml_doc.shapes[s].pts[i].y;
                    if (vx < minx) minx = vx; if (vx > maxx) maxx = vx;
                    if (vy < miny) miny = vy; if (vy > maxy) maxy = vy;
                }
            }
            float span = ((maxx - minx) > (maxy - miny)) ? (maxx - minx) : (maxy - miny);
            if (span < 0.001f) span = 1.0f;
            for (int s = 0; s < g_xml_doc.shape_count; ++s) {
                XmlShape *sh = &g_xml_doc.shapes[s];
                for (int i = 0; i < sh->num_pts; ++i) {
                    int x0 = 24 + (int)(((sh->pts[i].x - minx) / span) * 290.0f);
                    int y0 = 236 - (int)(((sh->pts[i].y - miny) / span) * 190.0f);
                    hud_rect(x0 - 1, y0 - 1, 3, 3, sh->color);
                }
            }
            hud_text(12, 34, "2D-XML / SVG VEKTOR-ANSICHT", 0xFFF2C840);
        }

        hud_rect(0, 0, 480, 24, 0xFF281A12);
        hud_text(8, 8, "PSP EARTH PRO 3D 2026 [GE+VFPU+IRDA]", 0xFFF2C840);
        char cstr[36]; snprintf(cstr, sizeof(cstr), "%.2fN %.2fE | T:%.0f", cam_lat, cam_lon, tilt_deg);
        hud_text(312, 8, cstr, 0xFF55FF55);
        hud_rect(170, 140, 9, 1, 0xAAFFFFFF); hud_rect(174, 136, 1, 9, 0xAAFFFFFF);

        if (ruler_on) {
            char ds[32]; snprintf(ds, sizeof(ds), "RULER: %.1f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat));
            hud_text(12, 32, ds, 0xFF00FFFF);
        }

        hud_rect(348, 28, 128, 224, 0xFF221610);
        hud_text(354, 34, "PLACES (ms0:/EARTH)", 0xFFF2C840);
        for (int f = 0; f < g_xml_doc.file_count && f < 5; ++f) {
            int fy = 48 + f * 13;
            if (f == g_xml_doc.cur_file) hud_rect(351, fy - 1, 122, 11, 0xFF4E3422);
            char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 16); fn_s[16] = 0;
            hud_text(354, fy, fn_s, (f == g_xml_doc.cur_file) ? 0xFF55FF55 : 0xFFCCCCCC);
        }
        hud_text(354, 120, "3D TELEMETRIE", 0xFFF2C840);
        char st1[28]; snprintf(st1, sizeof(st1), "Formen: %d | Pins: %d", g_xml_doc.shape_count, g_xml_doc.pm_count);
        hud_text(354, 133, st1, 0xFFFFFFFF);
        char st2[28]; snprintf(st2, sizeof(st2), "Hoehe:  %.0f km", (cam_dist - 1.0f) * 6371.0f);
        hud_text(354, 146, st2, 0xFF88E8FF);

        hud_text(354, 168, "STEUERUNG 2026", 0xFFF2C840);
        hud_text(354, 181, "[L+O/U] 3D-Tilt", 0xFFCCCCCC);
        hud_text(354, 194, "[L+L/R] Sonne/Tag", 0xFFCCCCCC);
        hud_text(354, 207, "[R] Pin-Sprung", 0xFFCCCCCC);
        hud_text(354, 220, "[[] Naechste XML", 0xFFCCCCCC);

        hud_rect(0, 255, 480, 17, 0xFF281A12);
        hud_text(6, 260, "[X/O]Zoom [L+O/U]Tilt [R]Pin [[]XML [/\\]2D [SEL]Lineal", 0xFFDDDDDD);

        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
        (void)fbp1;
    }
    if (irda_fd >= 0) sceIoClose(irda_fd);
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
