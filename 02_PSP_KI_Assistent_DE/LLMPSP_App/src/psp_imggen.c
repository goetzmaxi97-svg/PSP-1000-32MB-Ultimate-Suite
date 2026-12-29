#include "psp_imggen.h"
#include "psp_ge_ui.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psprtc.h>
#include <pspdebug.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IMG_W 240
#define IMG_H 136

static unsigned int rng_state = 0x12345678u;
static unsigned int next_rand(void) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state;
}

static unsigned int make_abgr(int r, int g, int b) {
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return 0xFF000000u | ((unsigned int)b << 16) | ((unsigned int)g << 8) | (unsigned int)r;
}

static void save_bmp_24(const char *path, const unsigned int *pixels) {
    sceIoMkdir("ms0:/PICTURE", 0777);
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;

    unsigned int row_bytes = IMG_W * 3;
    unsigned int file_size = 54 + row_bytes * IMG_H;
    unsigned char hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (unsigned char)(file_size); hdr[3] = (unsigned char)(file_size >> 8);
    hdr[4] = (unsigned char)(file_size >> 16); hdr[5] = (unsigned char)(file_size >> 24);
    hdr[10] = 54; hdr[14] = 40;
    hdr[18] = (unsigned char)(IMG_W); hdr[19] = (unsigned char)(IMG_W >> 8);
    hdr[22] = (unsigned char)(IMG_H); hdr[23] = (unsigned char)(IMG_H >> 8);
    hdr[26] = 1; hdr[28] = 24;
    sceIoWrite(fd, hdr, 54);

    unsigned char row_buf[IMG_W * 3];
    for (int y = IMG_H - 1; y >= 0; --y) {
        for (int x = 0; x < IMG_W; ++x) {
            unsigned int c = pixels[y * IMG_W + x];
            row_buf[x * 3 + 0] = (unsigned char)((c >> 16) & 0xFF);
            row_buf[x * 3 + 1] = (unsigned char)((c >> 8) & 0xFF);
            row_buf[x * 3 + 2] = (unsigned char)(c & 0xFF);
        }
        sceIoWrite(fd, row_buf, sizeof(row_buf));
    }
    sceIoClose(fd);
}

static void render_scene_to_buf(unsigned int *fb, int theme) {
    for (int y = 0; y < IMG_H; ++y) {
        float ny = (float)y / (float)IMG_H;
        for (int x = 0; x < IMG_W; ++x) {
            float nx = (float)x / (float)IMG_W;
            unsigned int col = 0xFF131C31u;
            if (theme == 0) {
                if (y < 82) {
                    float t = (float)y / 82.0f;
                    int r = (int)(35 + t * 220), g = (int)(20 + t * 110), b = (int)(95 - t * 65);
                    float dx = (float)(x - 120), dy = (float)(y - 68);
                    if (dx * dx + dy * dy < 380.0f) { r = 255; g = 235; b = 120; }
                    col = make_abgr(r, g, b);
                } else {
                    float wt = (float)(y - 82) / (float)(IMG_H - 82);
                    int wave = (int)(sinf((float)x * 0.14f + (float)y * 0.45f) * 18.0f);
                    int sun_ref = (abs(x - 120) < (int)(12 + wt * 28) && ((x + y) % 3 != 0)) ? 95 : 0;
                    col = make_abgr(15 + sun_ref, 45 + (int)(wt * 30) + wave, 110 + (int)(wt * 45) + wave);
                }
            } else if (theme == 1) {
                int r = (int)(8 + ny * 18), g = (int)(10 + nx * 16), b = (int)(28 + ny * 35);
                if ((next_rand() % 280) == 0) { r = 255; g = 255; b = 240; }
                float dx = (float)(x - 148), dy = (float)(y - 58);
                if (dx * dx + dy * dy < 900.0f) {
                    float shade = 1.0f - (dx + 20.0f) / 60.0f;
                    if (shade < 0.15f) shade = 0.15f;
                    int band = (int)(sinf((float)y * 0.35f) * 25.0f);
                    r = (int)((210 + band) * shade); g = (int)((135 + band) * shade); b = (int)(75 * shade);
                }
                col = make_abgr(r, g, b);
            } else if (theme == 2) {
                int r = (int)(10 + ny * 15), g = (int)(18 + ny * 28), b = (int)(45 + ny * 45);
                if (y < 75 && (next_rand() % 220) == 0) { r = 245; g = 245; b = 255; }
                float mdx = (float)(x - 52), mdy = (float)(y - 30);
                if (mdx * mdx + mdy * mdy < 169.0f) { r = 250; g = 245; b = 205; }
                int ridge1 = 62 + (int)(sinf(nx * 7.5f) * 22.0f + cosf(nx * 19.0f) * 7.0f);
                int ridge2 = 86 + (int)(cosf(nx * 6.0f + 1.2f) * 18.0f + sinf(nx * 23.0f) * 5.0f);
                if (y > ridge1) { r = 28; g = 38; b = 58; }
                if (y > ridge2) { r = 14; g = 22; b = 32; }
                col = make_abgr(r, g, b);
            } else if (theme == 3) {
                int r = (int)(22 + ny * 55), g = (int)(10 + ny * 15), b = (int)(55 + ny * 75);
                int bld_h = 35 + ((x / 18) * 37) % 68;
                if (y > IMG_H - bld_h) {
                    r = 16; g = 18; b = 28;
                    if ((x % 18) > 3 && (x % 18) < 14 && (y % 9) > 2 && (y % 9) < 7 && (((x / 18) + (y / 9)) % 3 == 0)) {
                        r = 56; g = 189; b = 248;
                    }
                }
                if (y > 118 && ((x % 16 == 0) || (y % 6 == 0))) { r = 248; g = 180; b = 138; }
                col = make_abgr(r, g, b);
            } else if (theme == 4) {
                float v = sinf(nx * 12.0f) + sinf(ny * 12.0f) + sinf((nx + ny) * 10.0f) +
                          sinf(sqrtf((nx - 0.5f)*(nx - 0.5f) + (ny - 0.5f)*(ny - 0.5f)) * 22.0f);
                col = make_abgr((int)(128.0f + 127.0f * sinf(v * 1.5f)),
                                (int)(128.0f + 127.0f * sinf(v * 1.5f + 2.1f)),
                                (int)(128.0f + 127.0f * sinf(v * 1.5f + 4.2f)));
            } else {
                col = ((x % 16 == 0) || (y % 16 == 0)) ? 0xFF1E293Bu : 0xFF0F172Au;
            }
            fb[y * IMG_W + x] = col;
        }
    }
}

static void blit_canvas_studio(const unsigned int *fb, int cx, int cy, unsigned int brush_col, int brush_sz) {
    unsigned int *vram = (unsigned int *)0x44000000u;
    int ox = (480 - IMG_W) / 2;
    int oy = 46;

    for (int y = 22; y < 252; ++y) {
        for (int x = 96; x < 384; ++x) {
            unsigned int c = 0xFF131C31u;
            if (y == 22 || y == 251 || x == 96 || x == 383) c = 0xFF38BDF8u;
            else if (y < 40) c = 0xFF0B1324u;
            vram[y * 512 + x] = c;
        }
    }

    for (int y = 0; y < IMG_H; ++y) {
        memcpy(&vram[(oy + y) * 512 + ox], &fb[y * IMG_W], IMG_W * sizeof(unsigned int));
    }

    for (int y = 26; y < 36; ++y)
        for (int x = 354; x < 376; ++x)
            vram[y * 512 + x] = brush_col;

    int sx = ox + cx, sy = oy + cy;
    int r = brush_sz + 2;
    for (int d = -r; d <= r; ++d) {
        if (sx + d >= ox && sx + d < ox + IMG_W) vram[sy * 512 + sx + d] = 0xFFFFFFFFu;
        if (sy + d >= oy && sy + d < oy + IMG_H) vram[(sy + d) * 512 + sx] = 0xFFFFFFFFu;
    }
    sceKernelDcacheWritebackInvalidateAll();
}

void psp_imggen_open_canvas(int initial_theme, char *reply_out, size_t max_len) {
    static unsigned int fb[IMG_W * IMG_H];
    static const unsigned int palette[8] = {
        0xFF38BDF8u, 0xFFF8FAFCu, 0xFF34D399u, 0xFFF8B48Au,
        0xFF3898FFu, 0xFFF43F5Eu, 0xFFC084FCu, 0xFF0B1324u
    };

    ScePspDateTime tm;
    sceRtcGetCurrentClockLocalTime(&tm);
    rng_state = (unsigned int)(tm.second * 977 + tm.minute * 31 + tm.microsecond + 42);

    int theme = initial_theme;
    render_scene_to_buf(fb, theme);

    int cx = IMG_W / 2, cy = IMG_H / 2;
    int pal_idx = 0, brush_sz = 2;
    SceCtrlData pad;
    unsigned int prev = 0;

    pspDebugScreenSetBackColor(0xFF0B1324u);
    pspDebugScreenSetTextColor(0xFF38BDF8u);

    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned int pr = pad.Buttons & ~prev;
        prev = pad.Buttons;

        int dx = ((int)pad.Lx - 128) / 42;
        int dy = ((int)pad.Ly - 128) / 42;
        if (pad.Buttons & PSP_CTRL_LEFT)  dx -= 2;
        if (pad.Buttons & PSP_CTRL_RIGHT) dx += 2;
        if (pad.Buttons & PSP_CTRL_UP)    dy -= 2;
        if (pad.Buttons & PSP_CTRL_DOWN)  dy += 2;
        cx += dx; cy += dy;
        if (cx < 0) cx = 0; if (cx >= IMG_W) cx = IMG_W - 1;
        if (cy < 0) cy = 0; if (cy >= IMG_H) cy = IMG_H - 1;

        if (pr & PSP_CTRL_SQUARE)   pal_idx = (pal_idx + 1) & 7;
        if (pr & PSP_CTRL_TRIANGLE) brush_sz = (brush_sz == 1) ? 3 : ((brush_sz == 3) ? 6 : 1);
        if (pr & PSP_CTRL_RTRIGGER) { theme = (theme + 1) % 6; render_scene_to_buf(fb, theme); }
        if (pr & PSP_CTRL_LTRIGGER) { theme = (theme + 5) % 6; render_scene_to_buf(fb, theme); }

        if (pad.Buttons & PSP_CTRL_CROSS) {
            for (int py = -brush_sz; py <= brush_sz; ++py) {
                for (int px = -brush_sz; px <= brush_sz; ++px) {
                    if (px * px + py * py <= brush_sz * brush_sz) {
                        int tx = cx + px, ty = cy + py;
                        if (tx >= 0 && tx < IMG_W && ty >= 0 && ty < IMG_H)
                            fb[ty * IMG_W + tx] = palette[pal_idx];
                    }
                }
            }
        }

        blit_canvas_studio(fb, cx, cy, palette[pal_idx], brush_sz);
        pspDebugScreenSetXY(13, 3);
        pspDebugScreenPrintf("2026 CANVAS STUDIO  [Pinsel:%dpx]", brush_sz);
        pspDebugScreenSetXY(13, 24);
        pspDebugScreenPrintf("[X]Malen [Vi]Farbe [Dr]Gr [L/R]Motiv");
        pspDebugScreenSetXY(13, 25);
        pspDebugScreenPrintf("[START]BMP Speichern   [O]Zurueck");

        if (pr & PSP_CTRL_START) {
            sceRtcGetCurrentClockLocalTime(&tm);
            char bmp_path[128];
            snprintf(bmp_path, sizeof(bmp_path), "ms0:/PICTURE/PSP_CANVAS_%02d%02d%02d.bmp", tm.hour, tm.minute, tm.second);
            save_bmp_24(bmp_path, fb);
            if (reply_out && max_len > 0)
                snprintf(reply_out, max_len, "Canvas-Kunstwerk als %s gespeichert! (PSP-Menue -> Foto)", bmp_path);
            break;
        }
        if (pr & PSP_CTRL_CIRCLE) {
            if (reply_out && max_len > 0)
                snprintf(reply_out, max_len, "Canvas geschlossen.");
            break;
        }
        sceDisplayWaitVblankStart();
    }
}

int psp_imggen_try_generate(const char *prompt, char *reply_out, size_t max_len) {
    if (!prompt || !prompt[0]) return 0;

    char low[256];
    size_t i = 0;
    for (; prompt[i] && i + 1 < sizeof(low); ++i) low[i] = (char)tolower((unsigned char)prompt[i]);
    low[i] = '\0';

    if (strcmp(low, "canvas") == 0 || strstr(low, "oeffne canvas") != NULL || strstr(low, "zeichenbrett") != NULL) {
        psp_imggen_open_canvas(5, reply_out, max_len);
        return 1;
    }

    int is_img_req = (strncmp(low, "bild ", 5) == 0 || strncmp(low, "male ", 5) == 0 ||
                      strncmp(low, "zeichne ", 8) == 0 || strstr(low, "generiere bild") != NULL ||
                      strstr(low, "bild generieren") != NULL || strstr(low, "erstelle ein bild") != NULL);
    if (!is_img_req) return 0;

    int theme = 0;
    if (strstr(low, "weltraum") || strstr(low, "space") || strstr(low, "planet") || strstr(low, "galaxie") || strstr(low, "sterne")) theme = 1;
    else if (strstr(low, "berg") || strstr(low, "nacht") || strstr(low, "mond") || strstr(low, "wald")) theme = 2;
    else if (strstr(low, "cyber") || strstr(low, "neon") || strstr(low, "stadt") || strstr(low, "psp") || strstr(low, "matrix")) theme = 3;
    else if (strstr(low, "mandala") || strstr(low, "plasma") || strstr(low, "abstrakt") || strstr(low, "feuer")) theme = 4;

    psp_imggen_open_canvas(theme, reply_out, max_len);
    return 1;
}
