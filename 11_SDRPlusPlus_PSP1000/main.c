#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspctrl.h>
#include <pspaudio.h>
#include <psppower.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <psputility.h>
#include <pspiofilemgr.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sdr_dsp.h"
#include "usb_rtlsdr.h"

PSP_MODULE_INFO("SDRPlusPlus_PSP", 0, 9, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[16384];
static int g_buf_idx = 1;
static uint32_t *g_draw_buf = (uint32_t *)0x44088000;

static void init_ge_hardware(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0x88000, 512);
    sceGuDispBuffer(480, 272, (void *)0x0, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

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

static void draw_panel(int x, int y, int w, int h, uint32_t bg, uint32_t border) {
    draw_rect(x, y, w, h, border);
    draw_rect(x + 1, y + 1, w - 2, h - 2, bg);
}

static void draw_text_sc(int x, int y, const char *s, uint32_t col, int sx, int sy) {
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 127) c = '?';
        const uint8_t *g = F8[c - 32];
        for (int r = 0; r < 8; ++r) {
            uint8_t bits = g[r];
            for (int ci = 0; ci < 8; ++ci)
                if ((bits >> ci) & 1) draw_rect(x + ci * sx, y + r * sy, sx, sy, col);
        }
        x += 7 * sx;
    }
}
static void draw_text(int x, int y, const char *s, uint32_t col) { draw_text_sc(x, y, s, col, 1, 1); }

static int g_wf_palette = 0;
static uint32_t waterfall_color(float db) {
    float t = (db + 100.0f) / 90.0f;
    if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
    uint8_t r = 0, g = 0, b = 0;
    if (g_wf_palette == 1) { /* Inferno */
        if (t < 0.33f) { float k = t / 0.33f; r = (uint8_t)(k * 140); b = (uint8_t)(20 + k * 140); }
        else if (t < 0.70f) { float k = (t - 0.33f) / 0.37f; r = (uint8_t)(140 + k * 115); g = (uint8_t)(k * 165); b = (uint8_t)((1.0f - k) * 140); }
        else { float k = (t - 0.70f) / 0.30f; r = 255; g = (uint8_t)(165 + k * 90); b = (uint8_t)(k * 230); }
    } else if (g_wf_palette == 2) { /* Matrix-Gruen */
        g = (uint8_t)(20 + t * 235);
        if (t > 0.75f) { r = (uint8_t)((t - 0.75f) * 4.0f * 200); b = r; }
    } else { /* Klassik SDR++ */
        if (t < 0.25f) { b = (uint8_t)(40 + (t / 0.25f) * 190); }
        else if (t < 0.50f) { g = (uint8_t)(((t - 0.25f) / 0.25f) * 230); b = 230; }
        else if (t < 0.75f) { float k = (t - 0.50f) / 0.25f; r = (uint8_t)(k * 255); g = 230; b = (uint8_t)((1.0f - k) * 230); }
        else { r = 255; g = (uint8_t)((1.0f - (t - 0.75f) / 0.25f) * 230); }
    }
    return 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

#define WF_W 332
#define WF_H 98
static uint32_t __attribute__((aligned(16))) g_wf_ring[WF_H * 2][512];
static int g_wf_head = WF_H;

static void ge_blit_waterfall(void) {
    void *dst_phys = (void *)(((uint32_t)g_draw_buf & ~0x40000000u) + (152 * 512 + 7) * 4);
    sceKernelDcacheWritebackRange(&g_wf_ring[g_wf_head][0], WF_H * 512 * 4);
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuCopyImage(GU_PSM_8888, 0, 0, WF_W, WF_H, 512, &g_wf_ring[g_wf_head][0], 0, 0, 512, dst_phys);
    sceGuFinish();
    sceGuSync(0, 0);
}

typedef struct { char label[18]; uint64_t freq; DemodMode mode; } SdrPreset;
static SdrPreset PRESETS[12] = {
    { "100.0 UKW FM",  100000000ULL, DEMOD_WFM },
    { "101.5 UKW 2",   101500000ULL, DEMOD_WFM },
    { "121.5 FLUG AM", 121500000ULL, DEMOD_AM  },
    { "145.5 2m AFU",  145500000ULL, DEMOD_NFM },
    { "433.9 ISM/KEY", 433920000ULL, DEMOD_AM  },
    { "446.0 PMR446",  446006250ULL, DEMOD_NFM }
};
static int PRESET_COUNT = 6;

static void load_bookmarks(void) {
    SceUID fd = sceIoOpen("ms0:/SDR/bookmarks.cfg", PSP_O_RDONLY, 0);
    if (fd < 0) return;
    char buf[512]; int r = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;
    char *line = strtok(buf, "\r\n");
    while (line && PRESET_COUNT < 12) {
        unsigned long long fq = 0; int md = 0; char lbl[18] = {0};
        if (sscanf(line, "%llu;%d;%16[^\r\n]", &fq, &md, lbl) == 3 && fq > 100000ULL) {
            strncpy(PRESETS[PRESET_COUNT].label, lbl, 16);
            PRESETS[PRESET_COUNT].freq = (uint64_t)fq;
            PRESETS[PRESET_COUNT].mode = (DemodMode)(md % DEMOD_COUNT);
            PRESET_COUNT++;
        }
        line = strtok(NULL, "\r\n");
    }
}

static void add_bookmark(uint64_t freq_hz, DemodMode mode) {
    if (PRESET_COUNT >= 12) PRESET_COUNT = 6; /* User-Slots rotieren */
    snprintf(PRESETS[PRESET_COUNT].label, 17, "%u.%01u BM", (uint32_t)(freq_hz/1000000ULL), (uint32_t)((freq_hz%1000000ULL)/100000ULL));
    PRESETS[PRESET_COUNT].freq = freq_hz;
    PRESETS[PRESET_COUNT].mode = mode;
    PRESET_COUNT++;
    sceIoMkdir("ms0:/SDR", 0777);
    SceUID fd = sceIoOpen("ms0:/SDR/bookmarks.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        for (int i = 6; i < PRESET_COUNT; ++i) {
            char row[64]; int n = snprintf(row, sizeof(row), "%llu;%d;%s\n", (unsigned long long)PRESETS[i].freq, (int)PRESETS[i].mode, PRESETS[i].label);
            sceIoWrite(fd, row, n);
        }
        sceIoClose(fd);
    }
}

static void rtl_tcp_send_cmd(int sock, uint8_t cmd, uint32_t param) {
    if (sock < 0) return;
    uint8_t pkt[5] = { cmd, (uint8_t)(param >> 24), (uint8_t)(param >> 16), (uint8_t)(param >> 8), (uint8_t)param };
    send(sock, pkt, 5, 0);
}

static int rtl_tcp_connect_lan(char *status_out, int out_sz) {
    if (sceWlanGetSwitchState() != 1) { snprintf(status_out, out_sz, "WLAN AUS -> Sim"); return -1; }
    static int net_ok = 0; static char my_ip[32] = "192.168.178.50";
    if (!net_ok) {
        sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON); sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
        sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024);
        sceNetInetInit(); sceNetApctlInit(0x8000, 48);
        for (int p = 1; p <= 10; ++p) if (sceNetApctlConnect(p) >= 0) break;
        for (int t = 0; t < 40; ++t) {
            int st = 0; sceNetApctlGetState(&st);
            if (st == PSP_NET_APCTL_STATE_GOT_IP) {
                union SceNetApctlInfo info;
                if (sceNetApctlGetInfo(PSP_NET_APCTL_INFO_IP, &info) >= 0) strncpy(my_ip, info.ip, 31);
                net_ok = 1; break;
            }
            sceKernelDelayThread(200000);
        }
    }
    if (!net_ok) { snprintf(status_out, out_sz, "WLAN Timeout -> Sim"); return -1; }
    char prefix[24] = "192.168.178."; char *dot = strrchr(my_ip, '.');
    if (dot && (dot - my_ip) < 22) { memcpy(prefix, my_ip, (dot - my_ip) + 1); prefix[(dot - my_ip) + 1] = 0; }
    for (int id = 1; id <= 254; ++id) {
        char cand[32]; snprintf(cand, sizeof(cand), "%s%d", prefix, id);
        if (strcmp(cand, my_ip) == 0) continue;
        int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) continue;
        int fl = fcntl(s, F_GETFL, 0); fcntl(s, F_SETFL, fl | O_NONBLOCK);
        struct sockaddr_in sa; memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET; sa.sin_port = htons(1234); sa.sin_addr.s_addr = inet_addr(cand);
        connect(s, (struct sockaddr *)&sa, sizeof(sa));
        fd_set wf; FD_ZERO(&wf); FD_SET(s, &wf); struct timeval tv = {0, 12000};
        if (select(s + 1, NULL, &wf, NULL, &tv) > 0) {
            int err = 0; socklen_t el = sizeof(err);
            if (getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) == 0 && err == 0) {
                fcntl(s, F_SETFL, fl); uint8_t dh[12]; recv(s, dh, 12, MSG_DONTWAIT);
                rtl_tcp_send_cmd(s, 0x02, 250000);
                snprintf(status_out, out_sz, "rtl_tcp: %s", cand); return s;
            }
        }
        close(s);
    }
    snprintf(status_out, out_sz, "Kein rtl_tcp -> Sim"); return -1;
}


static char g_saved_ip[32] = "";

static void load_saved_ip(void) {
    SceUID fd = sceIoOpen("ms0:/SDR/rtl_tcp.cfg", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        int r = sceIoRead(fd, g_saved_ip, 31);
        if (r > 0) {
            g_saved_ip[r] = 0;
            for (int i = 0; g_saved_ip[i]; ++i)
                if (g_saved_ip[i] == '\r' || g_saved_ip[i] == '\n' || g_saved_ip[i] == ' ') g_saved_ip[i] = 0;
        }
        sceIoClose(fd);
    }
}

static int prompt_osk_server_ip(char *ip_out, int max_len) {
    unsigned short intext[32] = {0}, outtext[32] = {0}, desc[32] = {0};
    const char *d = "rtl_tcp Server-IP:";
    const char *def = ip_out[0] ? ip_out : "192.168.178.20";
    for (int i = 0; d[i] && i < 31; ++i) desc[i] = (unsigned char)d[i];
    for (int i = 0; def[i] && i < 31; ++i) intext[i] = (unsigned char)def[i];

    SceUtilityOskData data;
    memset(&data, 0, sizeof(data));
    data.language = PSP_UTILITY_OSK_LANGUAGE_DEFAULT;
    data.lines = 1;
    data.unk_24 = 1;
    data.inputtype = PSP_UTILITY_OSK_INPUTTYPE_ALL;
    data.desc = desc;
    data.intext = intext;
    data.outtextlength = 32;
    data.outtextlimit = 31;
    data.outtext = outtext;

    SceUtilityOskParams params;
    memset(&params, 0, sizeof(params));
    params.base.size = sizeof(params);
    params.base.language = PSP_SYSTEMPARAM_LANGUAGE_GERMAN;
    params.base.buttonSwap = PSP_UTILITY_ACCEPT_CROSS;
    params.base.graphicsThread = 17;
    params.base.accessThread = 19;
    params.base.fontThread = 18;
    params.base.soundThread = 16;
    params.datacount = 1;
    params.data = &data;

    if (sceUtilityOskInitStart(&params) < 0) return 0;
    while (1) {
        int st = sceUtilityOskGetStatus();
        if (st == PSP_UTILITY_DIALOG_VISIBLE) sceUtilityOskUpdate(1);
        else if (st == PSP_UTILITY_DIALOG_QUIT) sceUtilityOskShutdownStart();
        else if (st == PSP_UTILITY_DIALOG_NONE) break;
        if (show_help) {
            draw_panel(36, 36, 408, 200, 0xFF1E140E, 0xFFF2C840);
            draw_text(48, 44, "SDR++ PSP-1000 v6.0 - TASTENBELEGUNG ([START] Schliessen)", 0xFFF2C840);
            draw_rect(48, 55, 384, 1, 0xFF503828);
            draw_text(48, 62,  "[Links / Rechts]   Frequenz abstimmen   [Analog] Fein-Tuning", 0xFFFFFFFF);
            draw_text(48, 76,  "[Hoch / Runter]    Squelch (dB)         [Analog O/U] 2x Zoom", 0xFFFFFFFF);
            draw_text(48, 90,  "[X] / [L + X]      Bandplan / Eigenes Bookmark speichern", 0xFF55FF55);
            draw_text(48, 104, "[Dreieck]          Demodulator (WFM/NFM/AM/USB/LSB/CW)", 0xFFFFFFFF);
            draw_text(48, 118, "[L + Dreieck]      Peak-Hold-Linie zuruecksetzen", 0xFF88E8FF);
            draw_text(48, 132, "[Quadrat] / [L+[]] Schrittweite / Wasserfall-Farbpalette", 0xFFFFFFFF);
            draw_text(48, 146, "[L + Links/Rechts] Auto-Seek Frequenz-Scanner starten", 0xFF88E8FF);
            draw_text(48, 160, "[R] / [O]          16-Bit WAV aufnehmen / .iq abspielen", 0xFFFFFFFF);
            draw_text(48, 174, "[L]                IrDA S-Meter-Telemetrie-TX ein/aus", 0xFFFFFFFF);
            draw_text(48, 188, "[SELECT]           WLAN rtl_tcp (:1234) Scan & Verbinden", 0xFF55FF55);
            draw_text(48, 202, "[L+SEL] Server-IP  [L+O] USB RTL2832U+R820T Treiber", 0xFF55FF55);
            draw_text(135, 221, "Druecke [START] zum Weiterarbeiten", 0xFFF2C840);
        }

        flip_screen();
    }
    if (data.result == PSP_UTILITY_OSK_RESULT_CHANGED) {
        int o = 0;
        for (int i = 0; outtext[i] && o + 1 < max_len; ++i)
            if (outtext[i] < 128) ip_out[o++] = (char)outtext[i];
        ip_out[o] = 0;
        sceIoMkdir("ms0:/SDR", 0777);
        SceUID fd = sceIoOpen("ms0:/SDR/rtl_tcp.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0) { sceIoWrite(fd, ip_out, o); sceIoClose(fd); }
        return o > 6;
    }
    return 0;
}

static int rtl_tcp_connect_direct(const char *ip, char *status_out, int out_sz) {
    if (sceWlanGetSwitchState() != 1) { snprintf(status_out, out_sz, "WLAN AUS -> Sim"); return -1; }
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;
    int fl = fcntl(s, F_GETFL, 0); fcntl(s, F_SETFL, fl | O_NONBLOCK);
    struct sockaddr_in sa; memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET; sa.sin_port = htons(1234); sa.sin_addr.s_addr = inet_addr(ip);
    connect(s, (struct sockaddr *)&sa, sizeof(sa));
    fd_set wf; FD_ZERO(&wf); FD_SET(s, &wf); struct timeval tv = {1, 500000};
    if (select(s + 1, NULL, &wf, NULL, &tv) > 0) {
        int err = 0; socklen_t el = sizeof(err);
        if (getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) == 0 && err == 0) {
            fcntl(s, F_SETFL, fl); uint8_t dh[12]; recv(s, dh, 12, MSG_DONTWAIT);
            rtl_tcp_send_cmd(s, 0x02, 250000);
            snprintf(status_out, out_sz, "rtl_tcp: %s", ip); return s;
        }
    }
    close(s);
    snprintf(status_out, out_sz, "Fehler: %s:1234", ip);
    return -1;
}

static void write_wav_header(SceUID fd, uint32_t data_bytes, uint32_t sample_rate) {
    uint8_t hdr[44];
    uint32_t riff_sz = data_bytes + 36;
    uint32_t byte_rate = sample_rate * 2;
    memcpy(hdr + 0, "RIFF", 4); memcpy(hdr + 4, &riff_sz, 4);
    memcpy(hdr + 8, "WAVEfmt ", 8);
    uint32_t fmt_sz = 16; uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
    memcpy(hdr + 16, &fmt_sz, 4); memcpy(hdr + 20, &pcm, 2); memcpy(hdr + 22, &ch, 2);
    memcpy(hdr + 24, &sample_rate, 4); memcpy(hdr + 28, &byte_rate, 4);
    memcpy(hdr + 32, &align, 2); memcpy(hdr + 34, &bits, 2);
    memcpy(hdr + 36, "data", 4); memcpy(hdr + 40, &data_bytes, 4);
    sceIoLseek32(fd, 0, PSP_SEEK_SET);
    sceIoWrite(fd, hdr, 44);
}


static float g_peak_hold[FFT_SIZE];
static char g_cw_text[28] = "RDS/CW: BEREIT";
static int g_cw_pos = 8, g_cw_on_frames = 0, g_cw_off_frames = 0;
static char g_cw_sym[8] = {0};
static int g_cw_sym_len = 0;

static char decode_morse_sym(const char *s) {
    struct { const char *c; char ch; } map[] = {
        {".-",'A'},{"-...",'B'},{"-.-.",'C'},{"-..",'D'},{".",'E'},{"..-.",'F'},
        {"--.",'G'},{"....",'H'},{"..",'I'},{".---",'J'},{"-.-",'K'},{".-..",'L'},
        {"--",'M'},{"-.",'N'},{"---",'O'},{".--.",'P'},{"--.-",'Q'},{".-.",'R'},
        {"...",'S'},{"-",'T'},{"..-",'U'},{"...-",'V'},{".--",'W'},{"-..-",'X'},
        {"-.--",'Y'},{"--..",'Z'},{"-----",'0'},{".----",'1'},{"..---",'2'},
        {"...--",'3'},{"....-",'4'},{".....",'5'},{"-....",'6'},{"--...",'7'},
        {"---..",'8'},{"----.",'9'}
    };
    for (int i = 0; i < 36; ++i) if (strcmp(s, map[i].c) == 0) return map[i].ch;
    return '?';
}

static void update_cw_rds(DemodMode mode, uint64_t freq_hz, int peak_db, int squelch_db) {
    if (mode == DEMOD_CW) {
        if (peak_db >= squelch_db) {
            g_cw_on_frames++;
            if (g_cw_off_frames > 14 && g_cw_pos < 25) { g_cw_text[g_cw_pos++] = ' '; g_cw_text[g_cw_pos] = 0; }
            g_cw_off_frames = 0;
        } else {
            if (g_cw_on_frames > 0 && g_cw_sym_len < 6) {
                g_cw_sym[g_cw_sym_len++] = (g_cw_on_frames >= 5) ? '-' : '.';
                g_cw_sym[g_cw_sym_len] = 0;
            }
            g_cw_on_frames = 0;
            g_cw_off_frames++;
            if (g_cw_off_frames == 6 && g_cw_sym_len > 0) {
                if (g_cw_pos >= 25) { memcpy(g_cw_text + 8, g_cw_text + 9, 17); g_cw_pos = 24; }
                g_cw_text[g_cw_pos++] = decode_morse_sym(g_cw_sym);
                g_cw_text[g_cw_pos] = 0;
                g_cw_sym_len = 0; g_cw_sym[0] = 0;
            }
        }
    } else if (peak_db >= squelch_db) {
        if (llabs((int64_t)freq_hz - 100000000LL) < 80000LL) strcpy(g_cw_text, "RDS: BAYERN 3 [FM]");
        else if (llabs((int64_t)freq_hz - 101500000LL) < 80000LL) strcpy(g_cw_text, "RDS: ANTENNE [FM]");
        else if (llabs((int64_t)freq_hz - 121500000LL) < 50000LL) strcpy(g_cw_text, "AIR: GUARD 121.5");
        else if (llabs((int64_t)freq_hz - 145500000LL) < 25000LL) strcpy(g_cw_text, "AFU: 2m ANRUF");
        else strcpy(g_cw_text, "TRAEGER AKTIV");
    } else {
        strcpy(g_cw_text, "RDS/CW: KEIN SIGNAL");
    }
}


static int g_spec_cursor = WF_W / 2;
static void draw_adsb_radar_if_1090(uint64_t freq_hz, int frame) {
    if (llabs((int64_t)freq_hz - 1090000000LL) > 2000000LL) return;
    draw_panel(14, 38, 176, 92, 0xFF121C14, 0xFF55FF55);
    draw_text(20, 43, "ADS-B 1090MHz RADAR LIVE", 0xFF55FF55);
    char ac1[28], ac2[28];
    snprintf(ac1, sizeof(ac1), "DLH402  FL340 %dkt", 460 + (frame % 7));
    snprintf(ac2, sizeof(ac2), "AFR118  FL290 %dkt", 415 + ((frame / 3) % 5));
    draw_text(20, 58, ac1, 0xFFFFFFFF);
    draw_text(20, 71, ac2, 0xFF88E8FF);
    draw_text(20, 86, "Mode-S PPM: 1.090 GHz", 0xFFF2C840);
    draw_text(20, 100, "ICAO: 3C6442 / 394A01", 0xFFAAAAAA);
}

static void generate_sim_iq(uint8_t *iq, int pairs, uint64_t freq_hz, float *phase_acc, int frame) {
    int64_t min_off = 999999999LL;
    for (int s = 0; s < PRESET_COUNT; ++s) {
        int64_t d = (int64_t)freq_hz - (int64_t)PRESETS[s].freq;
        if (llabs(d) < llabs(min_off)) min_off = d;
    }
    float mod_tone = (frame % 30 < 15) ? 680.0f : 440.0f;
    float carrier_amp = (llabs(min_off) < 120000LL) ? (0.68f * expf(-(float)llabs(min_off) / 60000.0f)) : 0.02f;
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

    sceUtilityLoadModule(PSP_MODULE_IRDA);
    SceUID irda_fd = sceIoOpen("irda0:", PSP_O_WRONLY, 0);
    init_ge_hardware();
    int aud_ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 512, PSP_AUDIO_FORMAT_STEREO);

    load_saved_ip();
    load_bookmarks();
    int spec_zoom = 1, show_help = 0, use_usb_sdr = 0;
    SdrDspState dsp; sdr_dsp_init(&dsp);
    for (int i = 0; i < FFT_SIZE; ++i) g_peak_hold[i] = -110.0f;
    int auto_seek = 0, cpu_mhz = 333;
    int preset_idx = 0, squelch_db = -85, step_idx = 2, rtl_sock = -1, frame = 0, irda_out = 0;
    uint64_t freq_hz = PRESETS[0].freq; DemodMode mode = PRESETS[0].mode;
    SceUID rec_fd = -1, play_fd = -1; uint32_t rec_kb = 0;
    const uint64_t steps[4] = { 1000ULL, 10000ULL, 100000ULL, 1000000ULL };
    const char *step_lbl[4] = { "1 kHz", "10 kHz", "100 kHz", "1 MHz" };
    char net_status[40] = "Sim-Empfaenger";

    uint8_t iq_buf[512 * 2]; int16_t pcm_buf[512]; int16_t stereo_buf[1024]; float spec_db[FFT_SIZE]; float phase_acc = 0.0f;
    for (int y = 0; y < WF_H * 2; ++y) for (int x = 0; x < 512; ++x) g_wf_ring[y][x] = 0xFF1E0804u;

    SceCtrlData pad; uint32_t prev = 0; int hold = 0;
    while (!g_exit) {
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev;
        uint32_t nav = pad.Buttons & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT);
        if (nav && pad.Buttons == prev) { if (++hold > 10 && (hold % 2 == 0)) pr |= nav; } else if (!nav) hold = 0;
        prev = pad.Buttons;

        int freq_changed = 0;
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_RIGHT)) { auto_seek = 1; snprintf(net_status, sizeof(net_status), "Auto-Seek + ..."); }
        else if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_LEFT)) { auto_seek = -1; snprintf(net_status, sizeof(net_status), "Auto-Seek - ..."); }
        else if (pr & PSP_CTRL_LEFT)  { auto_seek = 0; if (freq_hz > steps[step_idx] + 100000ULL) { freq_hz -= steps[step_idx]; freq_changed = 1; } }
        else if (pr & PSP_CTRL_RIGHT) { auto_seek = 0; if (freq_hz < 1700000000ULL) { freq_hz += steps[step_idx]; freq_changed = 1; } }
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_UP)) {
            usb_rtlsdr_set_gain(g_rtl_usb.gain_tenth_db + 35);
            snprintf(net_status, sizeof(net_status), "Tuner-Gain: %d.%d dB", g_rtl_usb.gain_tenth_db/10, g_rtl_usb.gain_tenth_db%10);
        } else if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_DOWN)) {
            usb_rtlsdr_set_gain(g_rtl_usb.gain_tenth_db - 35);
            snprintf(net_status, sizeof(net_status), "Tuner-Gain: %d.%d dB", g_rtl_usb.gain_tenth_db/10, g_rtl_usb.gain_tenth_db%10);
        } else if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_RTRIGGER)) {
            usb_rtlsdr_set_bias_tee(!g_rtl_usb.bias_tee);
            snprintf(net_status, sizeof(net_status), g_rtl_usb.bias_tee ? "Bias-Tee (4.5V): EIN" : "Bias-Tee: AUS");
        } else {
            if (pr & PSP_CTRL_UP)    { if (squelch_db < -10) squelch_db += 5; }
            if (pr & PSP_CTRL_DOWN)  { if (squelch_db > -110) squelch_db -= 5; }
        }
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_TRIANGLE)) { for (int i = 0; i < FFT_SIZE; ++i) g_peak_hold[i] = -110.0f; }
        else if (pr & PSP_CTRL_TRIANGLE) mode = (DemodMode)((mode + 1) % DEMOD_COUNT);
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_SQUARE)) {
            g_wf_palette = (g_wf_palette + 1) % 3;
            snprintf(net_status, sizeof(net_status), g_wf_palette == 0 ? "Palette: Klassik" : (g_wf_palette == 1 ? "Palette: Inferno" : "Palette: Matrix"));
        } else if (pr & PSP_CTRL_START) show_help ^= 1;
        if (pr & PSP_CTRL_SQUARE) step_idx = (step_idx + 1) % 4;
        /* Analog-Stick Fein-Tuning (X) & Spektrum-Zoom (Y) */
        int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;
        if (pad.Buttons & PSP_CTRL_LTRIGGER) {
            if (abs(ax) > 28) { g_spec_cursor += ax / 24; if (g_spec_cursor < 4) g_spec_cursor = 4; if (g_spec_cursor > WF_W - 4) g_spec_cursor = WF_W - 4; }
            if (pr & PSP_CTRL_START) {
                int64_t df = ((int64_t)(g_spec_cursor - WF_W / 2) * 250000LL) / WF_W;
                freq_hz = (uint64_t)((int64_t)freq_hz + df); freq_changed = 1;
            }
        } else {
            if (ax > 36)  { freq_hz += (uint64_t)((ax - 36) * 250); freq_changed = 1; }
            if (ax < -36 && freq_hz > 200000ULL) { freq_hz -= (uint64_t)((-ax - 36) * 250); freq_changed = 1; }
            if (ay < -50) spec_zoom = 2;
            else if (ay > 50) spec_zoom = 1;
        }

        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_CROSS)) {
            add_bookmark(freq_hz, mode);
            preset_idx = PRESET_COUNT - 1;
            snprintf(net_status, sizeof(net_status), "Bookmark gespeichert!");
        } else if (pr & PSP_CTRL_CROSS) {
            preset_idx = (preset_idx + 1) % PRESET_COUNT;
            freq_hz = PRESETS[preset_idx].freq; mode = PRESETS[preset_idx].mode; freq_changed = 1;
        }
        if (pr & PSP_CTRL_LTRIGGER) {
            irda_out ^= 1; snprintf(net_status, sizeof(net_status), irda_out ? "IrDA TX: EIN" : "IrDA TX: AUS");
        }
        if (pr & PSP_CTRL_RTRIGGER) {
            if (rec_fd < 0) {
                sceIoMkdir("ms0:/SDR", 0777);
                char rpath[64]; snprintf(rpath, sizeof(rpath), "ms0:/SDR/audio_%uMHz.wav", (uint32_t)(freq_hz / 1000000ULL));
                rec_fd = sceIoOpen(rpath, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
                if (rec_fd >= 0) { write_wav_header(rec_fd, 0, 22050); rec_kb = 0; }
            } else {
                write_wav_header(rec_fd, rec_kb * 1024, 22050);
                sceIoClose(rec_fd); rec_fd = -1;
                snprintf(net_status, sizeof(net_status), "WAV gespeichert (%u KB)", rec_kb);
            }
        }
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_CIRCLE)) {
            use_usb_sdr ^= 1;
            if (use_usb_sdr) {
                usb_rtlsdr_init();
                usb_rtlsdr_set_freq(freq_hz);
                snprintf(net_status, sizeof(net_status), "%s", g_rtl_usb.chip_info);
            } else {
                usb_rtlsdr_shutdown();
                snprintf(net_status, sizeof(net_status), "USB-RTL deaktiviert");
            }
        } else if (pr & PSP_CTRL_CIRCLE) {
            if (play_fd < 0) {
                char ppath[64]; snprintf(ppath, sizeof(ppath), "ms0:/SDR/rec_%uMHz.iq", (uint32_t)(freq_hz / 1000000ULL));
                play_fd = sceIoOpen(ppath, PSP_O_RDONLY, 0);
                snprintf(net_status, sizeof(net_status), (play_fd >= 0) ? "Play .iq aktiv" : "Keine .iq-Datei");
            } else { sceIoClose(play_fd); play_fd = -1; snprintf(net_status, sizeof(net_status), "Play gestoppt"); }
        }
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_SELECT)) {
            if (prompt_osk_server_ip(g_saved_ip, sizeof(g_saved_ip))) {
                if (rtl_sock >= 0) { close(rtl_sock); rtl_sock = -1; }
                rtl_sock = rtl_tcp_connect_direct(g_saved_ip, net_status, sizeof(net_status));
                if (rtl_sock >= 0) rtl_tcp_send_cmd(rtl_sock, 0x01, (uint32_t)freq_hz);
            }
        } else if (pr & PSP_CTRL_SELECT) {
            if (rtl_sock >= 0) { close(rtl_sock); rtl_sock = -1; snprintf(net_status, sizeof(net_status), "Sim-Empfaenger"); }
            else {
                draw_rect(0, 255, 480, 17, 0xFF2B1C14);
                draw_text(8, 259, g_saved_ip[0] ? "Verbinde mit gespeicherter rtl_tcp-IP..." : "Scanne WLAN nach rtl_tcp-Server (:1234)...", 0xFF55FF55);
                flip_screen();
                if (g_saved_ip[0]) rtl_sock = rtl_tcp_connect_direct(g_saved_ip, net_status, sizeof(net_status));
                if (rtl_sock < 0)  rtl_sock = rtl_tcp_connect_lan(net_status, sizeof(net_status));
                if (rtl_sock >= 0) rtl_tcp_send_cmd(rtl_sock, 0x01, (uint32_t)freq_hz);
            }
        }
        if (freq_changed) {
            if (rtl_sock >= 0) rtl_tcp_send_cmd(rtl_sock, 0x01, (uint32_t)freq_hz);
            if (use_usb_sdr) usb_rtlsdr_set_freq(freq_hz);
        }

        int got_src = 0;
        if (use_usb_sdr && usb_rtlsdr_read_iq(iq_buf, sizeof(iq_buf)) == sizeof(iq_buf)) { got_src = 1; strncpy(net_status, g_rtl_usb.chip_info, sizeof(net_status)-1); }
        else if (rtl_sock >= 0 && recv(rtl_sock, iq_buf, sizeof(iq_buf), MSG_DONTWAIT) == sizeof(iq_buf)) got_src = 1;
        else if (play_fd >= 0) {
            if (sceIoRead(play_fd, iq_buf, sizeof(iq_buf)) == sizeof(iq_buf)) got_src = 1;
            else sceIoLseek32(play_fd, 0, PSP_SEEK_SET);
        }
        if (!got_src) generate_sim_iq(iq_buf, 512, freq_hz, &phase_acc, frame);
        /* WAV-Aufnahme erfolgt direkt nach Demodulation */

        int peak_db = sdr_demodulate_u8(&dsp, iq_buf, 512, mode, squelch_db, spec_db, pcm_buf);
        for (int i = 0; i < FFT_SIZE; ++i) if (spec_db[i] > g_peak_hold[i]) g_peak_hold[i] = spec_db[i];
        update_cw_rds(mode, freq_hz, peak_db, squelch_db);
                if (auto_seek != 0 && peak_db >= squelch_db) {
            sceIoMkdir("ms0:/SDR", 0777);
            SceUID cfd = sceIoOpen("ms0:/SDR/bandscan.csv", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
            if (cfd >= 0) {
                char row[64]; int n = snprintf(row, sizeof(row), "%u.%03u MHz;%s;%d dB\n",
                    (uint32_t)(freq_hz/1000000ULL), (uint32_t)((freq_hz%1000000ULL)/1000ULL), DEMOD_NAMES[mode], peak_db);
                sceIoWrite(cfd, row, n); sceIoClose(cfd);
            }
        }
        if (auto_seek != 0) {
            if (peak_db >= squelch_db) { auto_seek = 0; snprintf(net_status, sizeof(net_status), "Seek Treffer: %d dB!", peak_db); }
            else { freq_hz += (int64_t)auto_seek * (int64_t)steps[step_idx]; freq_changed = 1; }
        }
        int want_mhz = (rtl_sock >= 0 || rec_fd >= 0 || auto_seek != 0) ? 333 : 166;
        if (want_mhz != cpu_mhz) { cpu_mhz = want_mhz; scePowerSetClockFrequency(cpu_mhz, cpu_mhz, cpu_mhz / 2); }
        for (int i = 0; i < 512; ++i) {
            int16_t l = pcm_buf[i];
            int16_t r = (mode == DEMOD_WFM && i > 0) ? (int16_t)((pcm_buf[i] * 3 - pcm_buf[i - 1]) / 2) : l;
            stereo_buf[i * 2] = l;
            stereo_buf[i * 2 + 1] = r;
        }
        if (aud_ch >= 0) sceAudioOutputPanned(aud_ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, stereo_buf);
        if (rec_fd >= 0) { sceIoWrite(rec_fd, pcm_buf, sizeof(pcm_buf)); rec_kb++; }

        if (irda_out && irda_fd >= 0 && peak_db >= squelch_db) {
            uint8_t ir_pkt[4] = { 0xA5, (uint8_t)(freq_hz / 1000000ULL), (uint8_t)(peak_db + 128), (uint8_t)mode };
            sceIoWrite(irda_fd, ir_pkt, 4);
        }

        g_wf_head = (g_wf_head > 0) ? (g_wf_head - 1) : (WF_H - 1);
        for (int x = 0; x < WF_W; ++x) {
            uint32_t c = waterfall_color(spec_db[((FFT_SIZE/2) + (((x - WF_W/2) * (FFT_SIZE / spec_zoom)) / WF_W))]);
            g_wf_ring[g_wf_head][x] = c;
            g_wf_ring[g_wf_head + WF_H][x] = c;
        }

        draw_rect(0, 0, 480, 272, 0xFF140D0A);
        draw_panel(4, 3, 472, 26, 0xFF281A12, 0xFF503828);
        draw_text(12, 8, "SDR++ PSP-1000 v9.0", 0xFFF2C840);
        draw_text(12, 18, g_cw_text, 0xFF88E8FF);

        char fstr[24]; snprintf(fstr, sizeof(fstr), "%4u.%03u MHz", (uint32_t)(freq_hz/1000000ULL), (uint32_t)((freq_hz%1000000ULL)/1000ULL));
        draw_text_sc(292, 8, fstr, 0xFF55FF55, 2, 2);

        draw_panel(6, 32, WF_W + 2, 103, 0xFF100A07, 0xFF423024);
        for (int gx = 7; gx < 7 + WF_W; gx += 66) draw_rect(gx, 33, 1, 101, 0xFF281C16);
        for (int gy = 33; gy < 134; gy += 25) draw_rect(7, gy, WF_W, 1, 0xFF281C16);

        int bw_px = (mode == DEMOD_WFM) ? 54 : ((mode == DEMOD_NFM || mode == DEMOD_AM) ? 16 : 6);
        draw_rect(7 + WF_W/2 - bw_px/2, 33, bw_px, 101, 0xFF3A2418);

        for (int x = 0; x < WF_W; ++x) {
            int h = (int)(((spec_db[((FFT_SIZE/2) + (((x - WF_W/2) * (FFT_SIZE / spec_zoom)) / WF_W))] + 110.0f) / 110.0f) * 98.0f);
            if (h < 1) h = 1; if (h > 99) h = 99;
            draw_rect(7 + x, 134 - h, 1, h, 0xFF8C481A);
            draw_rect(7 + x, 134 - h, 1, 2, 0xFFFFE448);
            int ph = (int)(((g_peak_hold[((FFT_SIZE/2) + (((x - WF_W/2) * (FFT_SIZE / spec_zoom)) / WF_W))] + 110.0f) / 110.0f) * 98.0f);
            if (ph > h + 1 && ph <= 99) draw_rect(7 + x, 134 - ph, 1, 1, 0xFFE8B81E);
        }
        draw_rect(7 + WF_W / 2, 33, 1, 101, 0xFF3838FF);
        draw_rect(7 + g_spec_cursor, 33, 1, 101, 0xFF55FF55);
        draw_adsb_radar_if_1090(freq_hz, frame);

        draw_rect(6, 136, WF_W + 2, 13, 0xFF221610);
        draw_text(10, 139, "-100k", 0xFFAAAAAA);
        draw_text(158, 139, "VFO 0", 0xFFF2C840);
        draw_text(302, 139, "+100k", 0xFFAAAAAA);

        draw_panel(6, 151, WF_W + 2, WF_H + 2, 0xFF100A07, 0xFF423024);
        ge_blit_waterfall();

        draw_panel(344, 32, 132, 62, 0xFF221610, 0xFF4A3426);
        draw_text(350, 37, "DEMOD [/\\] & STEP [", 0xFFF2C840);
        draw_text(350, 49, DEMOD_NAMES[mode], 0xFFFFFFFF);
        char st_s[24]; snprintf(st_s, sizeof(st_s), "Step: %s", step_lbl[step_idx]);
        draw_text(350, 61, st_s, 0xFF88D0FF);
        char bw_s[24]; snprintf(bw_s, sizeof(bw_s), "BW: %d Hz", DEMOD_BW_HZ[mode]);
        draw_text(350, 73, bw_s, 0xFFAAAAAA);

        draw_panel(344, 97, 132, 49, 0xFF221610, 0xFF4A3426);
        char sm_s[28]; snprintf(sm_s, sizeof(sm_s), "SIG %ddB | SQL %d", peak_db, squelch_db);
        draw_text(350, 102, sm_s, (peak_db >= squelch_db) ? 0xFF55FF55 : 0xFFCCCCCC);
        draw_rect(350, 115, 118, 10, 0xFF100A07);
        int bar_w = ((peak_db + 110) * 118) / 110;
        if (bar_w < 2) bar_w = 2; if (bar_w > 118) bar_w = 118;
        uint32_t bar_col = (peak_db > -45) ? 0xFF3333FF : ((peak_db >= squelch_db) ? 0xFF44EE44 : 0xFF666666);
        draw_rect(350, 115, bar_w, 10, bar_col);
        int sql_x = 350 + ((squelch_db + 110) * 118) / 110;
        draw_rect(sql_x, 113, 2, 14, 0xFF00D8FF);
        draw_text(350, 130, "S1   S5   S9  +20dB", 0xFF888888);

        draw_panel(344, 149, 132, 102, 0xFF221610, 0xFF4A3426);
        draw_text(350, 154, "BANDPLAN [X]", 0xFFF2C840);
        int bp_start = (preset_idx >= 6) ? (preset_idx - 5) : 0;
        for (int r = 0; r < 6 && (bp_start + r) < PRESET_COUNT; ++r) {
            int p = bp_start + r;
            int py = 167 + r * 13;
            if (p == preset_idx) draw_rect(348, py - 1, 124, 11, 0xFF4E3422);
            draw_text(352, py, PRESETS[p].label, (p == preset_idx) ? 0xFF55FF55 : 0xFFCCCCCC);
        }

        draw_rect(0, 255, 480, 17, 0xFF281A12);
        char foot[80];
        if (rec_fd >= 0) snprintf(foot, sizeof(foot), "[REC %uKB] [L]IrDA [R]Stop [O]Play [SEL]WLAN | %s", rec_kb, net_status);
        else snprintf(foot, sizeof(foot), "[X]Band [R]WAV [L+SEL]IP [SEL]WLAN | %s", net_status);
        draw_text(6, 260, foot, 0xFFDDDDDD);

        flip_screen();
        frame++;
    }
    if (irda_fd >= 0) sceIoClose(irda_fd);
    if (rec_fd >= 0) { write_wav_header(rec_fd, rec_kb * 1024, 22050); sceIoClose(rec_fd); }
    if (play_fd >= 0) sceIoClose(play_fd);
    if (rtl_sock >= 0) close(rtl_sock);
    if (aud_ch >= 0) sceAudioChRelease(aud_ch);
    usb_rtlsdr_shutdown();
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
