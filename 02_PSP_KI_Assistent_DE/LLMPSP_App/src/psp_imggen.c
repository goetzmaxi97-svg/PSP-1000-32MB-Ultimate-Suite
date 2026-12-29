#include "psp_imggen.h"
#include "psp_ge_ui.h"
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psprtc.h>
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
    if (r < 0) r = 0;
    if (r > 255) r = 255;
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    if (b < 0) b = 0;
    if (b > 255) b = 255;
    return 0xFF000000u | ((unsigned int)b << 16) | ((unsigned int)g << 8) | (unsigned int)r;
}

static void save_bmp_24(const char *path, const unsigned int *pixels) {
    sceIoMkdir("ms0:/PICTURE", 0777);
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;

    unsigned int row_bytes = IMG_W * 3;
    unsigned int data_size = row_bytes * IMG_H;
    unsigned int file_size = 54 + data_size;
    unsigned char hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (unsigned char)(file_size);
    hdr[3] = (unsigned char)(file_size >> 8);
    hdr[4] = (unsigned char)(file_size >> 16);
    hdr[5] = (unsigned char)(file_size >> 24);
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = (unsigned char)(IMG_W);
    hdr[19] = (unsigned char)(IMG_W >> 8);
    hdr[22] = (unsigned char)(IMG_H);
    hdr[23] = (unsigned char)(IMG_H >> 8);
    hdr[26] = 1;
    hdr[28] = 24;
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

int psp_imggen_try_generate(const char *prompt, char *reply_out, size_t max_len) {
    if (!prompt || !prompt[0]) return 0;

    char low[256];
    size_t i = 0;
    for (; prompt[i] && i + 1 < sizeof(low); ++i) low[i] = (char)tolower((unsigned char)prompt[i]);
    low[i] = '\0';

    int is_img_req = (strncmp(low, "bild ", 5) == 0 || strncmp(low, "male ", 5) == 0 ||
                      strncmp(low, "zeichne ", 8) == 0 || strstr(low, "generiere bild") != NULL ||
                      strstr(low, "bild generieren") != NULL || strstr(low, "erstelle ein bild") != NULL);
    if (!is_img_req) return 0;

    /* Motiv-Erkennung aus dem Prompt */
    int theme = 0; /* 0=Sonnenuntergang/Meer, 1=Weltraum/Planeten, 2=Berge/Nacht, 3=Cyberpunk/Neon, 4=Plasma/Mandala */
    if (strstr(low, "weltraum") || strstr(low, "space") || strstr(low, "planet") || strstr(low, "galaxie") || strstr(low, "sterne")) theme = 1;
    else if (strstr(low, "berg") || strstr(low, "nacht") || strstr(low, "mond") || strstr(low, "wald")) theme = 2;
    else if (strstr(low, "cyber") || strstr(low, "neon") || strstr(low, "stadt") || strstr(low, "psp") || strstr(low, "matrix")) theme = 3;
    else if (strstr(low, "mandala") || strstr(low, "plasma") || strstr(low, "abstrakt") || strstr(low, "feuer")) theme = 4;

    ScePspDateTime tm;
    sceRtcGetCurrentClockLocalTime(&tm);
    rng_state = (unsigned int)(tm.second * 977 + tm.minute * 31 + tm.microsecond + strlen(low) * 13);

    static unsigned int fb[IMG_W * IMG_H];

    for (int y = 0; y < IMG_H; ++y) {
        float ny = (float)y / (float)IMG_H;
        for (int x = 0; x < IMG_W; ++x) {
            float nx = (float)x / (float)IMG_W;
            unsigned int col = 0xFF101018u;

            if (theme == 0) { /* Sonnenuntergang am Meer */
                if (y < 82) {
                    float t = (float)y / 82.0f;
                    int r = (int)(35 + t * 220);
                    int g = (int)(20 + t * 110);
                    int b = (int)(95 - t * 65);
                    float dx = (float)(x - 120), dy = (float)(y - 68);
                    if (dx * dx + dy * dy < 380.0f) { r = 255; g = 235; b = 120; }
                    col = make_abgr(r, g, b);
                } else {
                    float wt = (float)(y - 82) / (float)(IMG_H - 82);
                    int wave = (int)(sinf((float)x * 0.14f + (float)y * 0.45f) * 18.0f);
                    int sun_ref = (abs(x - 120) < (int)(12 + wt * 28) && ((x + y) % 3 != 0)) ? 95 : 0;
                    col = make_abgr(15 + sun_ref, 45 + (int)(wt * 30) + wave, 110 + (int)(wt * 45) + wave);
                }
            } else if (theme == 1) { /* Weltraum & Planeten */
                int r = (int)(8 + ny * 18), g = (int)(10 + nx * 16), b = (int)(28 + ny * 35);
                if ((next_rand() % 280) == 0) { r = 255; g = 255; b = 240; }
                float dx = (float)(x - 148), dy = (float)(y - 58);
                float d2 = dx * dx + dy * dy;
                if (d2 < 900.0f) {
                    float shade = 1.0f - (dx + 20.0f) / 60.0f;
                    if (shade < 0.15f) shade = 0.15f;
                    int band = (int)(sinf((float)y * 0.35f) * 25.0f);
                    r = (int)((210 + band) * shade);
                    g = (int)((135 + band) * shade);
                    b = (int)(75 * shade);
                }
                col = make_abgr(r, g, b);
            } else if (theme == 2) { /* Berglandschaft bei Nacht mit Mond */
                int r = (int)(10 + ny * 15), g = (int)(18 + ny * 28), b = (int)(45 + ny * 45);
                if (y < 75 && (next_rand() % 220) == 0) { r = 245; g = 245; b = 255; }
                float mdx = (float)(x - 52), mdy = (float)(y - 30);
                if (mdx * mdx + mdy * mdy < 169.0f) { r = 250; g = 245; b = 205; }
                int ridge1 = 62 + (int)(sinf(nx * 7.5f) * 22.0f + cosf(nx * 19.0f) * 7.0f);
                int ridge2 = 86 + (int)(cosf(nx * 6.0f + 1.2f) * 18.0f + sinf(nx * 23.0f) * 5.0f);
                if (y > ridge1) { r = 28; g = 38; b = 58; }
                if (y > ridge2) { r = 14; g = 22; b = 32; }
                col = make_abgr(r, g, b);
            } else if (theme == 3) { /* Cyberpunk / Neon-Skyline */
                int r = (int)(22 + ny * 55), g = (int)(10 + ny * 15), b = (int)(55 + ny * 75);
                int bld_h = 35 + ((x / 18) * 37) % 68;
                if (y > IMG_H - bld_h) {
                    r = 16; g = 18; b = 28;
                    if ((x % 18) > 3 && (x % 18) < 14 && (y % 9) > 2 && (y % 9) < 7 && (((x / 18) + (y / 9)) % 3 == 0)) {
                        r = 40; g = 230; b = 255;
                    }
                }
                if (y > 118 && ((x % 16 == 0) || (y % 6 == 0))) { r = 255; g = 45; b = 180; }
                col = make_abgr(r, g, b);
            } else { /* Abstraktes Plasma & Mandala */
                float v = sinf(nx * 12.0f) + sinf(ny * 12.0f) + sinf((nx + ny) * 10.0f) +
                          sinf(sqrtf((nx - 0.5f)*(nx - 0.5f) + (ny - 0.5f)*(ny - 0.5f)) * 22.0f);
                int r = (int)(128.0f + 127.0f * sinf(v * 1.5f));
                int g = (int)(128.0f + 127.0f * sinf(v * 1.5f + 2.1f));
                int b = (int)(128.0f + 127.0f * sinf(v * 1.5f + 4.2f));
                col = make_abgr(r, g, b);
            }
            fb[y * IMG_W + x] = col;
        }
    }

    char bmp_path[128];
    snprintf(bmp_path, sizeof(bmp_path), "ms0:/PICTURE/PSP_KI_%02d%02d%02d.bmp", tm.hour, tm.minute, tm.second);
    save_bmp_24(bmp_path, fb);

    /* Live-Vorschau zentriert auf dem PSP-Bildschirm anzeigen bis eine Taste gedrueckt wird */
    int ox = (480 - IMG_W) / 2;
    int oy = (272 - IMG_H) / 2 - 8;
    psp_ge_fill_rect(ox - 4, oy - 18, IMG_W + 8, IMG_H + 38, 0xFF1E1B18u);
    psp_ge_fill_rect(ox - 3, oy - 17, IMG_W + 6, 15, 0xFFF48542u);
    for (int y = 0; y < IMG_H; ++y) {
        for (int x = 0; x < IMG_W; ++x) {
            psp_ge_fill_rect(ox + x, oy + y, 1, 1, fb[y * IMG_W + x]);
        }
    }
    sceDisplayWaitVblankStart();

    SceCtrlData pad;
    for (int f = 0; f < 180; ++f) {
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE | PSP_CTRL_START)) break;
        sceDisplayWaitVblankStart();
    }

    snprintf(reply_out, max_len, "Bild erstellt und als %s gespeichert! Du findest es auch im PSP-Menue unter Foto.", bmp_path);
    return 1;
}
