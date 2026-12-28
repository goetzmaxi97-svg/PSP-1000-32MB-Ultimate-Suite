#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "earth_xml.h"

PSP_MODULE_INFO("PSPEarthPro", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static int g_buf_idx = 1;
static uint32_t *g_draw_buf = (uint32_t *)0x44088000;
static void flip_screen(void) {
    sceKernelDcacheWritebackInvalidateAll();
    sceDisplayWaitVblankStart();
    sceDisplaySetFrameBuf((void *)((uint32_t)g_draw_buf & ~0x40000000u), 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    g_buf_idx ^= 1;
    g_draw_buf = (uint32_t *)(g_buf_idx ? 0x44088000 : 0x44000000);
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

static void draw_rect(int x, int y, int w, int h, uint32_t col) {
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > 480) w = 480 - x; if (y + h > 272) h = 272 - y;
    for (int py = y; py < y + h; ++py) {
        uint32_t *row = g_draw_buf + py * 512 + x;
        for (int px = 0; px < w; ++px) row[px] = col;
    }
}

static void draw_line(int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (int steps = 0; steps < 600; ++steps) {
        if (x0 >= 4 && x0 < 344 && y0 >= 28 && y0 < 252) g_draw_buf[y0 * 512 + x0] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void draw_text(int x, int y, const char *s, uint32_t col) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const uint8_t *g = F8[c - 32];
        for (int r = 0; r < 8; ++r) {
            int py = y + r; if (py < 0 || py >= 272) continue;
            uint8_t bits = g[r];
            for (int ci = 0; ci < 8; ++ci)
                if ((bits >> ci) & 1) { int px = x + ci; if (px >= 0 && px < 480) g_draw_buf[py * 512 + px] = col; }
        }
        x += 7;
    }
}

static const float CONT_EU[][2] = { {-9,36},{-9,43},{-4,48},{2,51},{9,54},{10,58},{18,60},{28,70},{40,66},{45,45},{29,41},{24,38},{15,38},{12,44},{5,43},{-9,36} };
static const float CONT_AF[][2] = { {-17,15},{-5,35},{10,37},{32,31},{43,12},{51,12},{40,-10},{35,-25},{20,-35},{12,-18},{9,4},{-8,5},{-17,15} };
static const float CONT_NA[][2] = { {-168,65},{-130,55},{-124,40},{-110,23},{-85,10},{-80,25},{-75,40},{-55,50},{-80,68},{-140,70},{-168,65} };
static const float CONT_SA[][2] = { {-80,10},{-60,5},{-35,-8},{-40,-23},{-58,-38},{-68,-55},{-75,-45},{-71,-18},{-81,-4},{-80,10} };
static const float CONT_AS[][2] = { {28,42},{45,45},{60,68},{105,75},{170,66},{142,50},{130,35},{120,23},{105,10},{98,16},{80,8},{72,21},{55,25},{35,32},{28,42} };
static const float CONT_AU[][2] = { {114,-22},{130,-12},{145,-15},{153,-28},{146,-38},{130,-32},{115,-34},{114,-22} };

static int project_globe(float lon, float lat, float cam_lon, float cam_lat, float radius, int *sx, int *sy) {
    float dlon = (lon - cam_lon) * (M_PI / 180.0f);
    float rlat = lat * (M_PI / 180.0f), clat = cam_lat * (M_PI / 180.0f);
    float cos_c = sinf(clat) * sinf(rlat) + cosf(clat) * cosf(rlat) * cosf(dlon);
    if (cos_c < -0.05f) return 0;
    *sx = 174 + (int)((cosf(rlat) * sinf(dlon)) * radius);
    *sy = 140 - (int)((cosf(clat) * sinf(rlat) - sinf(clat) * cosf(rlat) * cosf(dlon)) * radius);
    return 1;
}

static float haversine_km(float lon1, float lat1, float lon2, float lat2) {
    float r = M_PI / 180.0f, dlat = (lat2 - lat1) * r, dlon = (lon2 - lon1) * r;
    float a = sinf(dlat*0.5f)*sinf(dlat*0.5f) + cosf(lat1*r)*cosf(lat2*r)*sinf(dlon*0.5f)*sinf(dlon*0.5f);
    return 6371.0f * 2.0f * atan2f(sqrtf(a), sqrtf(1.0f - a));
}

static void draw_poly_globe(const float (*pts)[2], int count, float cam_lon, float cam_lat, float radius, uint32_t col) {
    int px0 = 0, py0 = 0, ok0 = 0;
    for (int i = 0; i < count; ++i) {
        int px1 = 0, py1 = 0, ok1 = project_globe(pts[i][0], pts[i][1], cam_lon, cam_lat, radius, &px1, &py1);
        if (i > 0 && ok0 && ok1) draw_line(px0, py0, px1, py1, col);
        px0 = px1; py0 = py1; ok0 = ok1;
    }
}

int main(void) {
    scePowerSetClockFrequency(333, 333, 166);
    int thid = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);

    sceDisplaySetMode(0, 480, 272);
    sceDisplaySetFrameBuf((void *)0x04000000, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);

    xml_scan_folder();
    xml_load_file(0);

    float cam_lon = 14.0f, cam_lat = 46.0f, zoom = 1.35f;
    int view_2d_svg = 0, show_grid = 1, ruler_active = 0;
    float ruler_lon = 11.58f, ruler_lat = 48.13f;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        float spd = 1.6f / zoom;
        int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;
        if (abs(ax) > 28) cam_lon += ((float)ax / 128.0f) * spd * 1.5f;
        if (abs(ay) > 28) cam_lat -= ((float)ay / 128.0f) * spd * 1.5f;
        if (pad.Buttons & PSP_CTRL_LEFT)  cam_lon -= spd;
        if (pad.Buttons & PSP_CTRL_RIGHT) cam_lon += spd;
        if (pad.Buttons & PSP_CTRL_UP)    cam_lat += spd;
        if (pad.Buttons & PSP_CTRL_DOWN)  cam_lat -= spd;
        if (cam_lat > 85.0f) cam_lat = 85.0f; if (cam_lat < -85.0f) cam_lat = -85.0f;
        if (cam_lon > 180.0f) cam_lon -= 360.0f; if (cam_lon < -180.0f) cam_lon += 360.0f;

        if (pad.Buttons & PSP_CTRL_CROSS)  { zoom *= 1.035f; if (zoom > 28.0f) zoom = 28.0f; }
        if (pad.Buttons & PSP_CTRL_CIRCLE) { zoom *= 0.965f; if (zoom < 0.85f) zoom = 0.85f; }
        if (pr & PSP_CTRL_LTRIGGER) xml_load_file(g_xml_doc.cur_file - 1);
        if (pr & PSP_CTRL_RTRIGGER) xml_load_file(g_xml_doc.cur_file + 1);
        if (pr & PSP_CTRL_TRIANGLE) view_2d_svg ^= 1;
        if (pr & PSP_CTRL_SQUARE)   show_grid ^= 1;
        if (pr & PSP_CTRL_SELECT)   { ruler_active ^= 1; ruler_lon = cam_lon; ruler_lat = cam_lat; }

        draw_rect(0, 0, 480, 272, 0xFF100A06);
        draw_rect(0, 0, 480, 24, 0xFF281A12);
        draw_text(8, 8, "PSP EARTH PRO 3D (XML/KML VIEWER)", 0xFFF2C840);
        char cstr[36]; snprintf(cstr, sizeof(cstr), "%.2fN %.2fE | %.1fx", cam_lat, cam_lon, zoom);
        draw_text(308, 8, cstr, 0xFF55FF55);

        draw_rect(4, 28, 340, 224, 0xFF140C08);
        float radius = 102.0f * zoom;

        if (!view_2d_svg) {
            int r_int = (int)radius;
            for (int dy = -r_int; dy <= r_int; ++dy) {
                int py = 140 + dy; if (py < 28 || py >= 252) continue;
                int dx = (int)sqrtf((float)(r_int * r_int - dy * dy));
                int x1 = (174 - dx < 4) ? 4 : (174 - dx), x2 = (174 + dx > 344) ? 344 : (174 + dx);
                if (x2 > x1) {
                    uint32_t *row = g_draw_buf + py * 512;
                    for (int px = x1; px < x2; ++px) row[px] = 0xFF422210;
                    if (174 - dx >= 4 && 174 - dx < 344) row[174 - dx] = 0xFFD88840;
                    if (174 + dx >= 4 && 174 + dx < 344) row[174 + dx] = 0xFFD88840;
                }
            }
            if (show_grid) {
                for (int glat = -60; glat <= 60; glat += 30) {
                    int px0 = 0, py0 = 0, ok0 = 0;
                    for (int glon = -180; glon <= 180; glon += 15) {
                        int px1 = 0, py1 = 0, ok1 = project_globe((float)glon, (float)glat, cam_lon, cam_lat, radius, &px1, &py1);
                        if (glon > -180 && ok0 && ok1) draw_line(px0, py0, px1, py1, (glat == 0) ? 0xFF705030 : 0xFF54341C);
                        px0 = px1; py0 = py1; ok0 = ok1;
                    }
                }
            }
            draw_poly_globe(CONT_EU, 16, cam_lon, cam_lat, radius, 0xFF48A848);
            draw_poly_globe(CONT_AF, 13, cam_lon, cam_lat, radius, 0xFF48A848);
            draw_poly_globe(CONT_NA, 11, cam_lon, cam_lat, radius, 0xFF48A848);
            draw_poly_globe(CONT_SA, 10, cam_lon, cam_lat, radius, 0xFF48A848);
            draw_poly_globe(CONT_AS, 15, cam_lon, cam_lat, radius, 0xFF48A848);
            draw_poly_globe(CONT_AU, 8,  cam_lon, cam_lat, radius, 0xFF48A848);

            for (int s = 0; s < g_xml_doc.shape_count; ++s) {
                XmlShape *sh = &g_xml_doc.shapes[s]; int px0 = 0, py0 = 0, ok0 = 0;
                for (int i = 0; i < sh->num_pts; ++i) {
                    int px1 = 0, py1 = 0, ok1 = project_globe(sh->pts[i].x, sh->pts[i].y, cam_lon, cam_lat, radius, &px1, &py1);
                    if (i > 0 && ok0 && ok1) draw_line(px0, py0, px1, py1, sh->color);
                    px0 = px1; py0 = py1; ok0 = ok1;
                }
            }
            for (int p = 0; p < g_xml_doc.pm_count; ++p) {
                int sx = 0, sy = 0;
                if (project_globe(g_xml_doc.pms[p].lon, g_xml_doc.pms[p].lat, cam_lon, cam_lat, radius, &sx, &sy)) {
                    draw_rect(sx - 2, sy - 2, 5, 5, 0xFF3333FF);
                    draw_text(sx + 5, sy - 4, g_xml_doc.pms[p].name, 0xFFFFFFFF);
                }
            }
            if (ruler_active) {
                int rx = 0, ry = 0;
                if (project_globe(ruler_lon, ruler_lat, cam_lon, cam_lat, radius, &rx, &ry)) {
                    draw_line(rx, ry, 174, 140, 0xFF00FFFF);
                    char ds[28]; snprintf(ds, sizeof(ds), "Dist: %.1f km", haversine_km(ruler_lon, ruler_lat, cam_lon, cam_lat));
                    draw_text(12, 34, ds, 0xFF00FFFF);
                }
            }
        } else {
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
                for (int i = 1; i < sh->num_pts; ++i) {
                    int x0 = 24 + (int)(((sh->pts[i-1].x - minx) / span) * 290.0f);
                    int y0 = 236 - (int)(((sh->pts[i-1].y - miny) / span) * 190.0f);
                    int x1 = 24 + (int)(((sh->pts[i].x - minx) / span) * 290.0f);
                    int y1 = 236 - (int)(((sh->pts[i].y - miny) / span) * 190.0f);
                    draw_line(x0, y0, x1, y1, sh->color);
                }
            }
            draw_text(12, 34, "2D-XML / SVG VEKTOR-ANSICHT", 0xFFF2C840);
        }

        draw_rect(170, 140, 9, 1, 0x88FFFFFF); draw_rect(174, 136, 1, 9, 0x88FFFFFF);
        draw_rect(348, 28, 128, 224, 0xFF221610);
        draw_text(354, 34, "PLACES (ms0:/EARTH)", 0xFFF2C840);
        for (int f = 0; f < g_xml_doc.file_count && f < 6; ++f) {
            int fy = 48 + f * 13;
            if (f == g_xml_doc.cur_file) draw_rect(351, fy - 1, 122, 11, 0xFF4E3422);
            char fn_s[18]; strncpy(fn_s, g_xml_doc.files[f], 16); fn_s[16] = 0;
            draw_text(354, fy, fn_s, (f == g_xml_doc.cur_file) ? 0xFF55FF55 : 0xFFCCCCCC);
        }
        draw_text(354, 134, "XML OBJEKTE", 0xFFF2C840);
        char st1[24]; snprintf(st1, sizeof(st1), "Formen: %d", g_xml_doc.shape_count); draw_text(354, 147, st1, 0xFFFFFFFF);
        char st2[24]; snprintf(st2, sizeof(st2), "Pins:   %d", g_xml_doc.pm_count); draw_text(354, 160, st2, 0xFFFFFFFF);
        draw_text(354, 182, "LAYERS", 0xFFF2C840);
        draw_text(354, 195, view_2d_svg ? "Modus: 2D-XML" : "Modus: 3D-Globus", 0xFF88E8FF);
        draw_text(354, 208, show_grid ? "Gitter: EIN" : "Gitter: AUS", 0xFFCCCCCC);
        draw_text(354, 221, ruler_active ? "Lineal: AKTIV" : "Lineal: AUS", 0xFFCCCCCC);

        draw_rect(0, 255, 480, 17, 0xFF281A12);
        draw_text(6, 260, "[X/O]Zoom [L/R]XML [/\\]3D/2D [[]Gitter [SEL]Lineal", 0xFFDDDDDD);
        flip_screen();
    }
    sceKernelExitGame();
    return 0;
}
