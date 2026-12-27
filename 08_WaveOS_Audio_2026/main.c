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

PSP_MODULE_INFO("WaveOS_MusicBee_2026", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(4096);

#define printf pspDebugScreenPrintf
#define MAX_TRACKS 256
#define MAX_QUEUE  32

typedef struct {
    char path[256];
    char title[48];
    char artist[36];
    char album[36];
    int is_wav;
    int fav;
    int plays;
} Track;

static Track g_tracks[MAX_TRACKS];
static int g_view_idx[MAX_TRACKS];
static int g_count = 0, g_vcount = 0;
static int g_cur = 0, g_sel = 0, g_scroll = 0;
static int g_queue[MAX_QUEUE], g_qcount = 0;

static volatile int g_playing = 0, g_paused = 0, g_track_done = 0, g_exit = 0;
static volatile int g_seek_delta = 0;
static int g_repeat = 2; /* 0=Aus, 1=Titel, 2=Alle */
static int g_shuffle = 0;
static int g_view_mode = 0; /* 0=Alle Titel, 1=Nach Interpret, 2=Favoriten & Top, 3=Theater-Modus */
static int g_eq_preset = 0;
static int g_eq_bands[5] = { 0, 0, 0, 0, 0 }; /* 60Hz, 230Hz, 910Hz, 4kHz, 14kHz (-6..+6 dB) */
static int g_autogain = 1;
static int g_sleep_min = 0;
static u64 g_sleep_end_tick = 0;
static int g_lcd_off = 0, g_hold = 0;
static int g_bars[16] = {0};
static int g_elapsed_sec = 0, g_total_sec = 0, g_sample_rate = 44100;

static const char *k_views[4] = { "Bibliothek: Alle Titel", "Bibliothek: Interpreten", "Auto-Playlist: Favoriten/Top", "MusicBee Theater-Modus" };
static const char *k_presets[5] = { "MusicBee Flat", "Warm Vinyl", "Deep Bass", "Acoustic Clear", "Auto-Gain Night" };
static const int k_preset_vals[5][5] = {
    { 0,  0,  0,  0,  0},
    { 3,  2,  0, -1,  2},
    { 5,  3, -1,  1,  2},
    {-1,  1,  3,  3,  2},
    { 2,  1,  2,  1, -1}
};

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

static void trim_pad(char *s, int len) {
    for (int i = len - 1; i >= 0 && (s[i] == ' ' || s[i] == 0); --i) s[i] = 0;
}

static void read_id3v1(Track *t) {
    SceUID fd = sceIoOpen(t->path, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    SceOff sz = sceIoLseek(fd, 0, PSP_SEEK_END);
    if (sz > 128) {
        sceIoLseek(fd, sz - 128, PSP_SEEK_SET);
        char tag[128];
        if (sceIoRead(fd, tag, 128) == 128 && memcmp(tag, "TAG", 3) == 0) {
            char tt[31]={0}, ta[31]={0}, tl[31]={0};
            memcpy(tt, tag + 3, 30); trim_pad(tt, 30);
            memcpy(ta, tag + 33, 30); trim_pad(ta, 30);
            memcpy(tl, tag + 63, 30); trim_pad(tl, 30);
            if (tt[0]) strncpy(t->title, tt, 47);
            if (ta[0]) strncpy(t->artist, ta, 35);
            if (tl[0]) strncpy(t->album, tl, 35);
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
            if (snprintf(full, sizeof(full), "%s/%s", base, dir.d_name) < (int)sizeof(full)) {
                if (FIO_S_ISDIR(dir.d_stat.st_mode)) {
                    scan_dir(full, depth + 1);
                } else {
                    const char *ext = strrchr(dir.d_name, '.');
                    if (ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav"))) {
                        Track *t = &g_tracks[g_count++];
                        memset(t, 0, sizeof(Track));
                        strncpy(t->path, full, 255);
                        strncpy(t->title, dir.d_name, 47);
                        strcpy(t->artist, "Unbekannt");
                        strcpy(t->album, "Single / Ordner");
                        t->is_wav = (!strcasecmp(ext, ".wav")) ? 1 : 0;
                        if (!t->is_wav) read_id3v1(t);
                    }
                }
            }
        }
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);
}

static void rebuild_view(void) {
    g_vcount = 0;
    for (int i = 0; i < g_count; ++i) {
        if (g_view_mode == 2 && !g_tracks[i].fav && g_tracks[i].plays == 0) continue;
        g_view_idx[g_vcount++] = i;
    }
    if (g_vcount == 0 && g_count > 0) {
        for (int i = 0; i < g_count; ++i) g_view_idx[g_vcount++] = i;
    }
    for (int i = 0; i < g_vcount - 1; ++i) {
        for (int j = i + 1; j < g_vcount; ++j) {
            Track *a = &g_tracks[g_view_idx[i]], *b = &g_tracks[g_view_idx[j]];
            int swap = 0;
            if (g_view_mode == 1) swap = strcasecmp(a->artist, b->artist) > 0;
            else if (g_view_mode == 2) swap = (b->fav * 100 + b->plays) > (a->fav * 100 + a->plays);
            else swap = strcasecmp(a->title, b->title) > 0;
            if (swap) { int tmp = g_view_idx[i]; g_view_idx[i] = g_view_idx[j]; g_view_idx[j] = tmp; }
        }
    }
    g_sel = 0; g_scroll = 0;
}

static void save_db(void) {
    SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_db.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    for (int i = 0; i < g_count; ++i) {
        if (g_tracks[i].fav || g_tracks[i].plays > 0) {
            char line[300];
            int n = snprintf(line, sizeof(line), "%d|%d|%s\n", g_tracks[i].fav, g_tracks[i].plays, g_tracks[i].path);
            if (n > 0) sceIoWrite(fd, line, n);
        }
    }
    sceIoClose(fd);
    sceIoSync("ms0:", 0);
}

static void load_db(void) {
    SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_db.txt", PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    static char buf[8192];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;
    char *line = strtok(buf, "\r\n");
    while (line) {
        int fav = 0, plays = 0;
        char *p1 = strchr(line, '|');
        char *p2 = p1 ? strchr(p1 + 1, '|') : NULL;
        if (p1 && p2) {
            fav = atoi(line); plays = atoi(p1 + 1);
            char *path = p2 + 1;
            for (int i = 0; i < g_count; ++i) {
                if (strcmp(g_tracks[i].path, path) == 0) {
                    g_tracks[i].fav = fav; g_tracks[i].plays = plays; break;
                }
            }
        }
        line = strtok(NULL, "\r\n");
    }
}

static void apply_dsp(short *pcm, int samples) {
    static int lp1_l = 0, lp1_r = 0, lp2_l = 0, lp2_r = 0;
    int sub_g = g_eq_bands[0], low_g = g_eq_bands[1], mid_g = g_eq_bands[2], hi_g = g_eq_bands[3] + g_eq_bands[4];
    for (int i = 0; i < samples; ++i) {
        int l = pcm[i * 2], r = pcm[i * 2 + 1];
        lp1_l = (lp1_l * 15 + l) >> 4; lp1_r = (lp1_r * 15 + r) >> 4;
        lp2_l = (lp2_l * 3 + l) >> 2;  lp2_r = (lp2_r * 3 + r) >> 2;
        int hi_l = l - lp2_l, hi_r = r - lp2_r;
        int mid_l = lp2_l - lp1_l, mid_r = lp2_r - lp1_r;
        l += ((lp1_l * sub_g) >> 4) + ((mid_l * (low_g + mid_g)) >> 5) + ((hi_l * hi_g) >> 5);
        r += ((lp1_r * sub_g) >> 4) + ((mid_r * (low_g + mid_g)) >> 5) + ((hi_r * hi_g) >> 5);
        if (g_autogain) {
            if (l > 22000) l = 22000 + ((l - 22000) >> 2);
            if (l < -22000) l = -22000 + ((l + 22000) >> 2);
            if (r > 22000) r = 22000 + ((r - 22000) >> 2);
            if (r < -22000) r = -22000 + ((r + 22000) >> 2);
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
        g_elapsed_sec = 0; g_total_sec = 0;
        SceUID fd = sceIoOpen(t->path, PSP_O_RDONLY, 0777);
        if (fd < 0) { g_playing = 0; continue; }

        if (t->is_wav) {
            unsigned char hdr[44];
            sceIoRead(fd, hdr, 44);
            int rate = hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | (hdr[27] << 24);
            int ch   = hdr[22] | (hdr[23] << 8);
            if (rate <= 0) rate = 44100;
            g_sample_rate = rate;
            SceOff data_bytes = sceIoLseek(fd, 0, PSP_SEEK_END) - 44;
            sceIoLseek(fd, 44, PSP_SEEK_SET);
            g_total_sec = (int)(data_bytes / (rate * (ch == 1 ? 2 : 4)));

            int ach = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, (ch == 1) ? PSP_AUDIO_FORMAT_MONO : PSP_AUDIO_FORMAT_STEREO);
            int total_smp = 0;
            while (g_playing && !g_exit) {
                if (g_paused) { sceKernelDelayThread(20000); continue; }
                if (g_seek_delta != 0) {
                    int delta_smp = g_seek_delta * rate;
                    g_seek_delta = 0;
                    total_smp += delta_smp;
                    if (total_smp < 0) total_smp = 0;
                    SceOff pos = 44 + (SceOff)total_smp * (ch == 1 ? 2 : 4);
                    sceIoLseek(fd, pos, PSP_SEEK_SET);
                }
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
            init.pcmBuf = (SceUChar8 *)pcm_buf;
            init.pcmBufSize = sizeof(pcm_buf);

            int handle = sceMp3ReserveMp3Handle(&init);
            if (handle >= 0) {
                SceInt32 to_read = 0, src_pos = 0;
                unsigned char *dst = NULL;
                if (sceMp3GetInfoToAddStreamData(handle, &dst, &to_read, &src_pos) >= 0 && to_read > 0) {
                    sceIoLseek(fd, src_pos, PSP_SEEK_SET);
                    int r = sceIoRead(fd, dst, to_read);
                    if (r > 0) sceMp3NotifyAddStreamData(handle, r);
                }
                if (sceMp3Init(handle) >= 0) {
                    int sr = sceMp3GetSamplingRate(handle);
                    int br = sceMp3GetBitRate(handle);
                    g_sample_rate = (sr > 0) ? sr : 44100;
                    if (br > 0) g_total_sec = (int)((fsize * 8) / (br * 1000));
                    int ach = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1152, PSP_AUDIO_FORMAT_STEREO);
                    int total_smp = 0;
                    sceMp3SetLoopNum(handle, 0);
                    while (g_playing && !g_exit) {
                        if (g_paused) { sceKernelDelayThread(20000); continue; }
                        if (g_seek_delta != 0) {
                            int target_smp = total_smp + g_seek_delta * g_sample_rate;
                            g_seek_delta = 0;
                            if (target_smp < 0) target_smp = 0;
                            if (sceMp3ResetPlayPosition(handle) >= 0) total_smp = target_smp;
                        }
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
                        g_elapsed_sec = total_smp / g_sample_rate;
                    }
                    sceAudioChRelease(ach);
                }
                sceMp3ReleaseMp3Handle(handle);
            }
        }
        sceIoClose(fd);
        if (g_playing && !g_exit) {
            t->plays++;
            save_db();
            g_track_done = 1;
        }
        while (g_track_done && g_playing && !g_exit) sceKernelDelayThread(10000);
    }
    sceMp3TermResource();
    return 0;
}

static void enqueue_next(int track_idx) {
    if (g_qcount >= MAX_QUEUE) return;
    g_queue[g_qcount++] = track_idx;
}

static int pop_queue(void) {
    if (g_qcount <= 0) return -1;
    int nxt = g_queue[0];
    for (int i = 1; i < g_qcount; ++i) g_queue[i - 1] = g_queue[i];
    g_qcount--;
    return nxt;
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
    load_db();
    rebuild_view();

    int ath = sceKernelCreateThread("wave_aud", audio_thread, 0x12, 0x8000, 0, 0);
    if (ath >= 0) sceKernelStartThread(ath, 0, 0);

    SceCtrlData pad; u32 prev = 0;
    const char *rep_str[3] = { "AUS", "TITEL", "ALLE" };
    char toast[68] = "MusicBee Engine bereit | [L+R] Ansicht | [O] Warteschlange";

    while (!g_exit) {
        if (g_track_done) {
            int qnext = pop_queue();
            if (qnext >= 0) g_cur = qnext;
            else if (g_repeat == 1) { /* selbes Lied */ }
            else if (g_shuffle && g_count > 1) g_cur = rand() % g_count;
            else if (g_cur + 1 < g_count) g_cur++;
            else if (g_repeat == 2 && g_count > 0) g_cur = 0;
            else g_playing = 0;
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
            printf("  WAVEOS v2.0 (MusicBee Edition)  |  Akku:%d%%  |  %d MHz  |  Q:%d\n", bat, mhz, g_qcount);
            printf("====================================================================\n");

            if (g_count > 0) {
                Track *cur = &g_tracks[g_cur];
                printf("  %s %-42.42s %02d:%02d / %02d:%02d\n",
                       g_playing ? (g_paused ? "[PAUSE]" : "[PLAY ]") : "[STOP ]",
                       cur->title, g_elapsed_sec / 60, g_elapsed_sec % 60, g_total_sec / 60, g_total_sec % 60);
                printf("  %-26.26s | %-20.20s | %dHz\n", cur->artist, cur->album, g_sample_rate);
            } else {
                printf("  Keine MP3/WAV-Dateien in ms0:/MUSIC/ gefunden.\n  Lege Musik in ms0:/MUSIC/ ab und starte WaveOS neu.\n");
            }

            if (g_view_mode == 3) {
                printf("--------------------------------------------------------------------\n");
                for (int row = 11; row >= 0; --row) {
                    printf("  ");
                    for (int b = 0; b < 16; ++b) printf("%s", (g_bars[b] > row) ? "### " : "    ");
                    printf("\n");
                }
                printf("  60Hz    230Hz   910Hz   4kHz    14kHz  | EQ: %s\n", k_presets[g_eq_preset]);
                if (g_qcount > 0) printf("  Als Naechstes (Queue): %-42.42s\n", g_tracks[g_queue[0]].title);
                else printf("  %s\n", toast);
            } else {
                printf("  EQ:[%s] (%+d/%+d/%+d/%+d/%+d dB) | AutoGain:%s\n",
                       k_presets[g_eq_preset], g_eq_bands[0], g_eq_bands[1], g_eq_bands[2], g_eq_bands[3], g_eq_bands[4],
                       g_autogain ? "AN" : "AUS");
                printf("  Ansicht: %-30.30s | Rep:%s | Shuf:%s\n",
                       k_views[g_view_mode], rep_str[g_repeat], g_shuffle ? "AN" : "AUS");
                printf("--------------------------------------------------------------------\n");

                int vis = 12;
                if (g_sel < g_scroll) g_scroll = g_sel;
                if (g_sel >= g_scroll + vis) g_scroll = g_sel - vis + 1;
                for (int i = 0; i < vis; ++i) {
                    int idx = g_scroll + i;
                    if (idx < g_vcount) {
                        Track *it = &g_tracks[g_view_idx[idx]];
                        if (g_view_mode == 1)
                            printf("%s%s %-22.22s - %-34.34s\n", (idx == g_sel) ? ">>" : "  ", it->fav ? "*" : " ", it->artist, it->title);
                        else
                            printf("%s%s %-49.49s [%2dx]\n", (idx == g_sel) ? ">>" : "  ", it->fav ? "*" : " ", it->title, it->plays);
                    } else printf("                                                                    \n");
                }
                printf("--------------------------------------------------------------------\n");
                printf(" %s\n", toast);
            }
            printf(" [X] Play | [O] Queue | [[] Fav | [/\\] 5-Band-EQ | [L+R] View | [R] LCD\n");
        }

        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_RTRIGGER)) {
            g_view_mode = (g_view_mode + 1) % 4;
            if (g_view_mode < 3) rebuild_view();
            pspDebugScreenClear();
            snprintf(toast, sizeof(toast), "Ansicht gewechselt: %s", k_views[g_view_mode]);
        } else if (pr & PSP_CTRL_LTRIGGER) {
            g_hold = !g_hold; pspDebugScreenClear();
            snprintf(toast, sizeof(toast), "Tastensperre (Hold): %s", g_hold ? "AKTIV" : "AUS");
        } else if (!g_hold) {
            if (pr & PSP_CTRL_RTRIGGER) {
                g_lcd_off = !g_lcd_off;
                pspDebugScreenClear();
            }
            if (pr & PSP_CTRL_UP && g_vcount > 0)   g_sel = (g_sel + g_vcount - 1) % g_vcount;
            if (pr & PSP_CTRL_DOWN && g_vcount > 0) g_sel = (g_sel + 1) % g_vcount;
            if (pr & PSP_CTRL_LEFT && g_playing)  { g_seek_delta = -10; snprintf(toast, sizeof(toast), "Spule -10 Sek."); }
            if (pr & PSP_CTRL_RIGHT && g_playing) { g_seek_delta =  10; snprintf(toast, sizeof(toast), "Spule +10 Sek."); }
            if (pr & PSP_CTRL_CROSS && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                if (g_playing && g_cur == target) g_paused = !g_paused;
                else { g_cur = target; g_playing = 0; sceKernelDelayThread(40000); g_playing = 1; g_paused = 0; }
                scePowerSetClockFrequency(133, 133, 66);
            }
            if (pr & PSP_CTRL_CIRCLE && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                enqueue_next(target);
                snprintf(toast, sizeof(toast), "In Warteschlange (Platz %d): %.32s", g_qcount, g_tracks[target].title);
            }
            if (pr & PSP_CTRL_TRIANGLE) {
                g_eq_preset = (g_eq_preset + 1) % 5;
                for (int b = 0; b < 5; ++b) g_eq_bands[b] = k_preset_vals[g_eq_preset][b];
                snprintf(toast, sizeof(toast), "MusicBee EQ-Profil: %s", k_presets[g_eq_preset]);
            }
            if (pr & PSP_CTRL_SQUARE && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                g_tracks[target].fav = !g_tracks[target].fav;
                save_db();
                snprintf(toast, sizeof(toast), "%s: %.40s", g_tracks[target].fav ? "Favorit gesetzt" : "Favorit entfernt", g_tracks[target].title);
            }
            if (pr & PSP_CTRL_SELECT) {
                if (!g_shuffle) { g_shuffle = 1; snprintf(toast, sizeof(toast), "Shuffle: AN"); }
                else { g_shuffle = 0; g_repeat = (g_repeat + 1) % 3; snprintf(toast, sizeof(toast), "Shuffle: AUS | Repeat: %s", rep_str[g_repeat]); }
            }
            if (pr & PSP_CTRL_START) {
                g_sleep_min = (g_sleep_min == 0) ? 15 : (g_sleep_min == 15) ? 30 : (g_sleep_min == 30) ? 60 : 0;
                if (g_sleep_min > 0) g_sleep_end_tick = sceKernelGetSystemTimeWide() + (u64)g_sleep_min * 60000000ULL;
                snprintf(toast, sizeof(toast), "Sleep-Timer: %d Min.", g_sleep_min);
            }
        }
        sceDisplayWaitVblankStart();
    }

    g_playing = 0;
    sceKernelDelayThread(60000);
    sceKernelExitGame();
    return 0;
}
