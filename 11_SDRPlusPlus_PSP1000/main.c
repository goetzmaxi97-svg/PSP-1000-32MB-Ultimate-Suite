#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspaudio.h>
#include <psppower.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <psputility.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sdr_dsp.h"

PSP_MODULE_INFO("SDRPlusPlus_PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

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

static uint32_t waterfall_color(float db) {
    float t = (db + 100.0f) / 90.0f;
    if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
    uint8_t r = 0, g = 0, b = 0;
    if (t < 0.25f) { b = (uint8_t)(40 + (t / 0.25f) * 190); }
    else if (t < 0.50f) { g = (uint8_t)(((t - 0.25f) / 0.25f) * 230); b = 230; }
    else if (t < 0.75f) { float k = (t - 0.50f) / 0.25f; r = (uint8_t)(k * 255); g = 230; b = (uint8_t)((1.0f - k) * 230); }
    else { r = 255; g = (uint8_t)((1.0f - (t - 0.75f) / 0.25f) * 230); }
    return 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

#define WF_W 340
#define WF_H 106
static uint32_t g_wf_hist[WF_H][WF_W];
static int g_wf_head = 0;

static void generate_sim_iq(uint8_t *iq, int pairs, uint64_t freq_hz, float *phase_acc, int frame) {
    uint64_t stations[3] = { 100000000ULL, 101500000ULL, 145500000ULL };
    int64_t min_off = 999999999LL;
    for (int s = 0; s < 3; ++s) {
        int64_t d = (int64_t)freq_hz - (int64_t)stations[s];
        if (llabs(d) < llabs(min_off)) min_off = d;
    }
    float mod_tone = (frame % 30 < 15) ? 650.0f : 440.0f;
    float carrier_amp = (llabs(min_off) < 120000LL) ? (0.65f * expf(-(float)llabs(min_off) / 60000.0f)) : 0.02f;
    float offset_norm = (float)min_off / 250000.0f;
    if (offset_norm > 0.45f) offset_norm = 0.45f; if (offset_norm < -0.45f) offset_norm = -0.45f;
    for (int i = 0; i < pairs; ++i) {
        *phase_acc += 2.0f * M_PI * offset_norm;
        if (*phase_acc > 2.0f * M_PI) *phase_acc -= 2.0f * M_PI;
        if (*phase_acc < -2.0f * M_PI) *phase_acc += 2.0f * M_PI;
        float fm_dev = 0.25f * sinf(2.0f * M_PI * mod_tone * (float)i / 22050.0f);
        float ni = ((float)(rand() & 255) - 127.5f) * 0.0012f, nq = ((float)(rand() & 255) - 127.5f) * 0.0012f;
        int ii = (int)((carrier_amp * cosf(*phase_acc + fm_dev) + ni) * 120.0f + 127.5f);
        int qq = (int)((carrier_amp * sinf(*phase_acc + fm_dev) + nq) * 120.0f + 127.5f);
        if (ii < 0) ii = 0; if (ii > 255) ii = 255; if (qq < 0) qq = 0; if (qq > 255) qq = 255;
        iq[i * 2] = (uint8_t)ii; iq[i * 2 + 1] = (uint8_t)qq;
    }
}

int main(void) {
    scePowerSetClockFrequency(333, 333, 166);
    int thid = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);

    sceDisplaySetMode(0, 480, 272);
    sceDisplaySetFrameBuf((void *)0x04000000, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    int aud_ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 512, PSP_AUDIO_FORMAT_MONO);

    SdrDspState dsp; sdr_dsp_init(&dsp);
    uint64_t freq_hz = 100000000ULL;
    DemodMode mode = DEMOD_WFM;
    int squelch_db = -85, step_idx = 2, source_mode = 0, rtl_sock = -1, frame = 0;
    const uint64_t steps[4] = { 1000ULL, 10000ULL, 100000ULL, 1000000ULL };
    const char *step_lbl[4] = { "1 kHz", "10 kHz", "100 kHz", "1 MHz" };
    char net_status[48] = "Interner SDR-Empfaenger";

    uint8_t iq_buf[512 * 2]; int16_t pcm_buf[512]; float spec_db[FFT_SIZE]; float phase_acc = 0.0f;
    for (int y = 0; y < WF_H; ++y) for (int x = 0; x < WF_W; ++x) g_wf_hist[y][x] = 0xFF1E0804u;

    SceCtrlData pad; uint32_t prev = 0; int hold = 0;
    while (!g_exit) {
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev;
        uint32_t nav = pad.Buttons & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT);
        if (nav && pad.Buttons == prev) { if (++hold > 10 && (hold % 2 == 0)) pr |= nav; } else if (!nav) hold = 0;
        prev = pad.Buttons;

        if (pr & PSP_CTRL_LEFT)  { if (freq_hz > steps[step_idx] + 100000ULL) freq_hz -= steps[step_idx]; }
        if (pr & PSP_CTRL_RIGHT) { if (freq_hz < 1700000000ULL) freq_hz += steps[step_idx]; }
        if (pr & PSP_CTRL_UP)    { if (squelch_db < -10) squelch_db += 5; }
        if (pr & PSP_CTRL_DOWN)  { if (squelch_db > -110) squelch_db -= 5; }
        if (pr & PSP_CTRL_TRIANGLE) mode = (DemodMode)((mode + 1) % DEMOD_COUNT);
        if (pr & PSP_CTRL_SQUARE)   step_idx = (step_idx + 1) % 4;
        if (pr & PSP_CTRL_SELECT) {
            source_mode ^= 1;
            if (source_mode == 1 && sceWlanGetSwitchState() == 1) {
                sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
                sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
                sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
                sceNetInetInit(); sceNetApctlInit(0x8000, 48);
                for (int p = 1; p <= 10; ++p) if (sceNetApctlConnect(p) >= 0) break;
                snprintf(net_status, sizeof(net_status), "WLAN rtl_tcp (Port 1234)");
            } else {
                source_mode = 0;
                if (rtl_sock >= 0) { close(rtl_sock); rtl_sock = -1; }
                snprintf(net_status, sizeof(net_status), "Interner SDR-Empfaenger");
            }
        }

        generate_sim_iq(iq_buf, 512, freq_hz, &phase_acc, frame);
        int peak_db = sdr_demodulate_u8(&dsp, iq_buf, 512, mode, squelch_db, spec_db, pcm_buf);
        if (aud_ch >= 0) sceAudioOutputPanned(aud_ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, pcm_buf);

        for (int x = 0; x < WF_W; ++x) g_wf_hist[g_wf_head][x] = waterfall_color(spec_db[(x * FFT_SIZE) / WF_W]);
        g_wf_head = (g_wf_head + WF_H - 1) % WF_H;

        draw_rect(0, 0, 480, 272, 0xFF1A120E);
        draw_rect(0, 0, 480, 26, 0xFF2B1C14);
        draw_text(10, 9, "SDR++ PSP-1000 EDITION (32MB VFPU)", 0xFFF2C840);
        char fstr[32]; snprintf(fstr, sizeof(fstr), "%4u.%03u MHz", (uint32_t)(freq_hz/1000000ULL), (uint32_t)((freq_hz%1000000ULL)/1000ULL));
        draw_text(350, 9, fstr, 0xFF55FF55);

        draw_rect(6, 30, WF_W, 114, 0xFF120B08);
        for (int gx = 6; gx <= 6 + WF_W; gx += 68) draw_rect(gx, 30, 1, 114, 0xFF2E201A);
        for (int gy = 30; gy <= 144; gy += 28) draw_rect(6, gy, WF_W, 1, 0xFF2E201A);
        for (int x = 0; x < WF_W; ++x) {
            int h = (int)(((spec_db[(x * FFT_SIZE) / WF_W] + 110.0f) / 110.0f) * 110.0f);
            if (h < 1) h = 1; if (h > 112) h = 112;
            draw_rect(6 + x, 144 - h, 1, h, 0xFF884418);
            draw_rect(6 + x, 144 - h, 1, 2, 0xFFFFE040);
        }
        draw_rect(6 + WF_W / 2, 30, 1, 114, 0xFF3333FF);

        for (int row = 0; row < WF_H; ++row)
            memcpy(g_draw_buf + (148 + row) * 512 + 6, g_wf_hist[(g_wf_head + row) % WF_H], WF_W * sizeof(uint32_t));

        draw_rect(352, 30, 122, 224, 0xFF241812);
        draw_text(358, 36, "RADIO / DEMOD", 0xFFF2C840);
        draw_text(358, 50, DEMOD_NAMES[mode], 0xFFFFFFFF);
        char bw_s[24]; snprintf(bw_s, sizeof(bw_s), "BW: %d Hz", DEMOD_BW_HZ[mode]);
        draw_text(358, 64, bw_s, 0xFFAAAAAA);
        draw_text(358, 86, "STEP / TUNING", 0xFFF2C840);
        draw_text(358, 100, step_lbl[step_idx], 0xFFFFFFFF);
        draw_text(358, 122, "SQUELCH / RSSI", 0xFFF2C840);
        char sq_s[24]; snprintf(sq_s, sizeof(sq_s), "SQL: %d dB", squelch_db);
        draw_text(358, 136, sq_s, 0xFFFFFFFF);
        char pk_s[24]; snprintf(pk_s, sizeof(pk_s), "SIG: %d dB", peak_db);
        draw_text(358, 150, pk_s, (peak_db >= squelch_db) ? 0xFF55FF55 : 0xFF888888);
        draw_text(358, 174, "PRESETS", 0xFFF2C840);
        draw_text(358, 188, "100.0 UKW FM", 0xFFCCCCCC);
        draw_text(358, 200, "101.5 UKW 2", 0xFFCCCCCC);
        draw_text(358, 212, "145.5 2m AFU", 0xFFCCCCCC);

        draw_rect(0, 256, 480, 16, 0xFF2B1C14);
        char foot[80]; snprintf(foot, sizeof(foot), "[L/R]Freq [O/U]SQL [/\\]Mode [[]Step [SEL]WLAN | %s", net_status);
        draw_text(8, 260, foot, 0xFFCCCCCC);

        flip_screen();
        frame++;
    }
    if (aud_ch >= 0) sceAudioChRelease(aud_ch);
    sceKernelExitGame();
    return 0;
}
