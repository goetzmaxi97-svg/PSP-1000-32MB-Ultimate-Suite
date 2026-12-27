#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspaudio.h>
#include <pspmp3.h>
#include <psputility.h>
#include <psppower.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

PSP_MODULE_INFO("WaveOS_2026", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(4096);

#define printf pspDebugScreenPrintf
#define MAX_TRACKS 256

typedef struct {
    char path[256];
    char title[64];
    char artist[48];
    int is_wav;
    int fav;
} Track;

static Track g_tracks[MAX_TRACKS];
static int g_count = 0, g_cur = 0, g_sel = 0, g_scroll = 0;
static volatile int g_playing = 0, g_paused = 0, g_track_done = 0, g_exit = 0;
static int g_repeat = 2; /* 0=Aus, 1=Titel, 2=Alle */
static int g_shuffle = 0;
static int g_eq_mode = 0; /* 0=Flat, 1=BassBoost, 2=Spatial, 3=Vocal, 4=NightLimiter */
static int g_sleep_min = 0;
static u64 g_sleep_end_tick = 0;
static int g_lcd_off = 0, g_hold = 0;
static int g_bars[16] = {0};
static int g_elapsed_sec = 0;

static const char *k_eq_names[5] = {
    "Flat (Studio)", "Bass Boost 2026", "Spatial Surround", "Vocal Clear", "Night Limiter"
};

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

static void read_id3v1(Track *t) {
    SceUID fd = sceIoOpen(t->path, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    SceOff sz = sceIoLseek(fd, 0, PSP_SEEK_END);
    if (sz > 128) {
        sceIoLseek(fd, sz - 128, PSP_SEEK_SET);
        char tag[128];
        if (sceIoRead(fd, tag, 128) == 128 && memcmp(tag, "TAG", 3) == 0) {
            char tmp_t[31] = {0}, tmp_a[31] = {0};
            memcpy(tmp_t, tag + 3, 30);
            memcpy(tmp_a, tag + 33, 30);
            for (int i = 29; i >= 0 && (tmp_t[i] == ' ' || tmp_t[i] == 0); --i) tmp_t[i] = 0;
            for (int i = 29; i >= 0 && (tmp_a[i] == ' ' || tmp_a[i] == 0); --i) tmp_a[i] = 0;
            if (tmp_t[0]) strncpy(t->title, tmp_t, 63);
            if (tmp_a[0]) strncpy(t->artist, tmp_a, 47);
        }
    }
    sceIoClose(fd);
}

static void scan_dir(const char *base, int depth) {
    if (depth > 3 || g_count >= MAX_TRACKS) return;
    SceUID dfd = sceIoDopen(base);
    if (dfd < 0) return;
    SceIoDirent dir; memset(&dir, 0, sizeof(dir));
    while (sceIoDread(dfd, &dir) > 0 && g_count < MAX_TRACKS) {
        if (dir.d_name[0] != '.') {
            char full[256];
            snprintf(full, sizeof(full), "%s/%s", base, dir.d_name);
            if (FIO_S_ISDIR(dir.d_stat.st_mode)) {
                scan_dir(full, depth + 1);
            } else {
                const char *ext = strrchr(dir.d_name, '.');
                if (ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav"))) {
                    Track *t = &g_tracks[g_count++];
                    memset(t, 0, sizeof(Track));
                    strncpy(t->path, full, 255);
                    strncpy(t->title, dir.d_name, 63);
                    strcpy(t->artist, "Unbekannt");
                    t->is_wav = (!strcasecmp(ext, ".wav")) ? 1 : 0;
                    if (!t->is_wav) read_id3v1(t);
                }
            }
        }
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);
}

static void apply_dsp(short *pcm, int samples) {
    static int lp_l = 0, lp_r = 0;
    for (int i = 0; i < samples; ++i) {
        int l = pcm[i * 2], r = pcm[i * 2 + 1];
        if (g_eq_mode == 1) { /* Bass Boost */
            lp_l = (lp_l * 7 + l) >> 3;
            lp_r = (lp_r * 7 + r) >> 3;
            l += lp_l >> 1; r += lp_r >> 1;
        } else if (g_eq_mode == 2) { /* Spatial Surround */
            int mid = (l + r) >> 1, side = (l - r) >> 1;
            side = (side * 3) >> 1;
            l = mid + side; r = mid - side;
        } else if (g_eq_mode == 3) { /* Vocal Clear */
            int mid = (l + r) >> 1;
            l = (l + mid) >> 1; r = (r + mid) >> 1;
        } else if (g_eq_mode == 4) { /* Night Limiter */
            if (l > 12000) l = 12000 + ((l - 12000) >> 2);
            if (l < -12000) l = -12000 + ((l + 12000) >> 2);
            if (r > 12000) r = 12000 + ((r - 12000) >> 2);
            if (r < -12000) r = -12000 + ((r + 12000) >> 2);
        }
        if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
        if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
        pcm[i * 2] = (short)l; pcm[i * 2 + 1] = (short)r;
    }
    for (int b = 0; b < 16; ++b) {
        int idx = (b * (samples / 16)) * 2;
        int v = abs(pcm[idx]) >> 11;
        if (v > 12) v = 12;
        g_bars[b] = (g_bars[b] + v) >> 1;
    }
}

static void save_favorites(void) {
    SceUID fd = sceIoOpen("ms0:/MUSIC/favorites.m3u", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    sceIoWrite(fd, "#EXTM3U\n", 8);
    for (int i = 0; i < g_count; ++i) {
        if (g_tracks[i].fav) {
            sceIoWrite(fd, g_tracks[i].path, strlen(g_tracks[i].path));
            sceIoWrite(fd, "\n", 1);
        }
    }
    sceIoClose(fd);
    sceIoSync("ms0:", 0);
}

static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC);
    sceUtilityLoadModule(PSP_MODULE_AV_MP3);
    sceMp3InitResource();

    static unsigned char mp3_buf[16 * 1024] __attribute__((aligned(64)));
    static short pcm_buf[1152 * 2 * 2] __attribute__((aligned(64)));

    while (!g_exit) {
        if (!g_playing || g_count == 0) {
            sceKernelDelayThread(30000);
            continue;
        }
        Track *t = &g_tracks[g_cur];
        g_track_done = 0;
        g_elapsed_sec = 0;
        SceUID fd = sceIoOpen(t->path, PSP_O_RDONLY, 0777);
        if (fd < 0) { g_playing = 0; continue; }

        if (t->is_wav) {
            unsigned char hdr[44];
            sceIoRead(fd, hdr, 44);
            int rate = hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | (hdr[27] << 24);
            int ch   = hdr[22] | (hdr[23] << 8);
            if (rate <= 0) rate = 44100;
            int ach = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, (ch == 1) ? PSP_AUDIO_FORMAT_MONO : PSP_AUDIO_FORMAT_STEREO);
            int total_smp = 0;
            while (g_playing && !g_exit) {
                if (g_paused) { sceKernelDelayThread(20000); continue; }
                int bytes = (ch == 1) ? 2048 : 4096;
                int r = sceIoRead(fd, pcm_buf, bytes);
                if (r < bytes) break;
                if (ch == 2) apply_dsp(pcm_buf, 1024);
                sceAudioOutputPannedBlocking(ach, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, pcm_buf);
                total_smp += 1024;
                g_elapsed_sec = total_smp / rate;
            }
            sceAudioChRelease(ach);
        } else {
            SceOff fsize = sceIoLseek(fd, 0, PSP_SEEK_END);
            sceIoLseek(fd, 0, PSP_SEEK_SET);
            SceMp3InitArg init;
            memset(&init, 0, sizeof(init));
            init.mp3StreamEnd = (u32)fsize;
            init.mp3Buf = mp3_buf;
            init.mp3BufSize = sizeof(mp3_buf);
            init.pcmBuf = pcm_buf;
            init.pcmBufSize = sizeof(pcm_buf);

            int handle = sceMp3ReserveMp3Handle(&init);
            if (handle >= 0) {
                int to_read = 0, src_pos = 0;
                unsigned char *dst = NULL;
                if (sceMp3GetInfoToAddStreamData(handle, &dst, &to_read, &src_pos) >= 0 && to_read > 0) {
                    sceIoLseek(fd, src_pos, PSP_SEEK_SET);
                    int r = sceIoRead(fd, dst, to_read);
                    if (r > 0) sceMp3NotifyAddStreamData(handle, r);
                }
                if (sceMp3Init(handle) >= 0) {
                    int sr = sceMp3GetSamplingRate(handle);
                    int ach = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1152, PSP_AUDIO_FORMAT_STEREO);
                    int total_smp = 0;
                    sceMp3SetLoopNum(handle, 0);
                    while (g_playing && !g_exit) {
                        if (g_paused) { sceKernelDelayThread(20000); continue; }
                        if (sceMp3CheckStreamDataNeeded(handle) > 0) {
                            if (sceMp3GetInfoToAddStreamData(handle, &dst, &to_read, &src_pos) >= 0 && to_read > 0) {
                                sceIoLseek(fd, src_pos, PSP_SEEK_SET);
                                int r = sceIoRead(fd, dst, to_read);
                                if (r > 0) sceMp3NotifyAddStreamData(handle, r);
                            }
                        }
                        short *out = NULL;
                        int dec = sceMp3Decode(handle, &out);
                        if (dec <= 0) break;
                        int smp = dec / 4;
                        apply_dsp(out, smp);
                        sceAudioSetChannelDataLen(ach, smp);
                        sceAudioOutputPannedBlocking(ach, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, out);
                        total_smp += smp;
                        if (sr > 0) g_elapsed_sec = total_smp / sr;
                    }
                    sceAudioChRelease(ach);
                }
                sceMp3ReleaseMp3Handle(handle);
            }
        }
        sceIoClose(fd);
        if (g_playing && !g_exit) g_track_done = 1;
        while (g_track_done && g_playing && !g_exit) sceKernelDelayThread(10000);
    }
    sceMp3TermResource();
    return 0;
}

int main(void) {
    int th = sceKernelCreateThread("wave_cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);

    sceIoMkdir("ms0:/MUSIC", 0777);
    scan_dir("ms0:/MUSIC", 0);
    if (g_count == 0) scan_dir("ms0:/PSP/GAME/CAT_01_KI-Assistent", 1);

    int ath = sceKernelCreateThread("wave_aud", audio_thread, 0x12, 0x8000, 0, 0);
    if (ath >= 0) sceKernelStartThread(ath, 0, 0);

    SceCtrlData pad; u32 prev = 0;
    const char *rep_str[3] = { "AUS", "TITEL", "ALLE" };

    while (!g_exit) {
        if (g_track_done) {
            if (g_repeat == 1) { /* selbes Lied */ }
            else if (g_shuffle && g_count > 1) g_cur = rand() % g_count;
            else if (g_cur + 1 < g_count) g_cur++;
            else if (g_repeat == 2 && g_count > 0) g_cur = 0;
            else g_playing = 0;
            g_sel = g_cur;
            g_track_done = 0;
        }
        if (g_sleep_min > 0 && sceKernelGetSystemTimeWide() >= g_sleep_end_tick) {
            g_playing = 0; g_sleep_min = 0;
            scePowerRequestSuspend();
        }

        if (!g_lcd_off) {
            pspDebugScreenSetXY(0, 0);
            int bat = scePowerGetBatteryLifePercent();
            int mhz = scePowerGetCpuClockFrequency();
            printf("====================================================================\n");
            printf("  WAVEOS // 2026 AUDIO ENGINE   |   Akku: %d%%   |   Takt: %d MHz\n", bat, mhz);
            printf("====================================================================\n");
            if (g_count > 0) {
                Track *cur = &g_tracks[g_cur];
                printf("  %s %-46.46s [%02d:%02d]\n",
                       g_playing ? (g_paused ? "[PAUSE]" : "[PLAY ]") : "[STOP ]",
                       cur->title, g_elapsed_sec / 60, g_elapsed_sec % 60);
                printf("  Artist: %-34.34s DSP: %s\n", cur->artist, k_eq_names[g_eq_mode]);
            } else {
                printf("  Keine MP3/WAV-Dateien in ms0:/MUSIC/ gefunden.\n  Lege Musik in ms0:/MUSIC/ ab und starte WaveOS neu.\n");
            }
            printf("  [");
            for (int b = 0; b < 16; ++b) {
                for (int k = 0; k < 4; ++k) printf("%c", (g_bars[b] > b % 3) ? '#' : '.');
            }
            printf("]\n");
            printf("  Shuffle:%s | Repeat:%s | Sleep:%d Min | Hold:%s\n",
                   g_shuffle ? "AN" : "AUS", rep_str[g_repeat], g_sleep_min, g_hold ? "AN" : "AUS");
            printf("--------------------------------------------------------------------\n");

            int vis = 13;
            if (g_sel < g_scroll) g_scroll = g_sel;
            if (g_sel >= g_scroll + vis) g_scroll = g_sel - vis + 1;
            for (int i = 0; i < vis; ++i) {
                int idx = g_scroll + i;
                if (idx < g_count) {
                    printf("%s%s %02d. %-54.54s\n",
                           (idx == g_sel) ? ">>" : "  ",
                           g_tracks[idx].fav ? "*" : " ",
                           idx + 1, g_tracks[idx].title);
                } else printf("                                                                    \n");
            }
            printf("--------------------------------------------------------------------\n");
            printf(" [X] Play/Pause | [/\\] DSP | [[] Fav | [SELECT] Shuffle/Rep | [R] LCD\n");
        }

        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_LTRIGGER) { g_hold = !g_hold; pspDebugScreenClear(); }
        if (!g_hold) {
            if (pr & PSP_CTRL_RTRIGGER) {
                g_lcd_off = !g_lcd_off;
                if (g_lcd_off) sceDisplaySetBrightness(0);
                else { sceDisplaySetBrightness(68); pspDebugScreenClear(); }
            }
            if (pr & PSP_CTRL_UP && g_count > 0)   g_sel = (g_sel + g_count - 1) % g_count;
            if (pr & PSP_CTRL_DOWN && g_count > 0) g_sel = (g_sel + 1) % g_count;
            if (pr & PSP_CTRL_LEFT && g_count > 0) {
                g_cur = (g_cur + g_count - 1) % g_count; g_sel = g_cur;
                g_playing = 0; sceKernelDelayThread(40000); g_playing = 1; g_paused = 0;
            }
            if (pr & PSP_CTRL_RIGHT && g_count > 0) {
                g_cur = (g_cur + 1) % g_count; g_sel = g_cur;
                g_playing = 0; sceKernelDelayThread(40000); g_playing = 1; g_paused = 0;
            }
            if (pr & PSP_CTRL_CROSS && g_count > 0) {
                if (g_playing && g_cur == g_sel) g_paused = !g_paused;
                else { g_cur = g_sel; g_playing = 0; sceKernelDelayThread(40000); g_playing = 1; g_paused = 0; }
                scePowerSetClockFrequency(133, 133, 66);
            }
            if (pr & PSP_CTRL_TRIANGLE) g_eq_mode = (g_eq_mode + 1) % 5;
            if (pr & PSP_CTRL_SQUARE && g_count > 0) { g_tracks[g_sel].fav = !g_tracks[g_sel].fav; save_favorites(); }
            if (pr & PSP_CTRL_SELECT) {
                if (!g_shuffle) g_shuffle = 1;
                else { g_shuffle = 0; g_repeat = (g_repeat + 1) % 3; }
            }
            if (pr & PSP_CTRL_START) {
                g_sleep_min = (g_sleep_min == 0) ? 15 : (g_sleep_min == 15) ? 30 : (g_sleep_min == 30) ? 60 : 0;
                if (g_sleep_min > 0) g_sleep_end_tick = sceKernelGetSystemTimeWide() + (u64)g_sleep_min * 60000000ULL;
            }
        }
        sceDisplayWaitVblankStart();
    }

    g_playing = 0;
    if (g_lcd_off) sceDisplaySetBrightness(68);
    sceKernelDelayThread(60000);
    sceKernelExitGame();
    return 0;
}
