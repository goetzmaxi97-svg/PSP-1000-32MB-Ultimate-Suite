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

PSP_MODULE_INFO("WaveOS_v3_HQ_2026", 0, 3, 0);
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
    int is_ki;
    int fav;
    int plays;
} Track;

static Track g_tracks[MAX_TRACKS];
static int g_view_idx[MAX_TRACKS];
static int g_count = 0, g_vcount = 0;
static int g_cur = 0, g_sel = 0, g_scroll = 0;
static int g_queue[MAX_QUEUE], g_qcount = 0;

static volatile int g_playing = 0, g_paused = 0, g_track_done = 0, g_exit = 0;
static volatile int g_seek_delta = 0, g_seek_abs_sec = -1;
static int g_repeat = 2; /* 0=Aus, 1=Titel, 2=Alle */
static int g_shuffle = 0;
static int g_view_mode = 0; /* 0=Alle, 1=Interpreten, 2=Favoriten/Top, 3=KI-Podcasts, 4=Theater */
static int g_bitperfect = 0; /* 0=48kHz SRC + 64Bit DSP + TPDF, 1=Bit-Perfect Wolfson Direct */
static int g_eq_preset = 0;
static int g_eq_bands[5] = { 0, 0, 0, 0, 0 };
static int g_ab_state = 0, g_ab_a = 0, g_ab_b = 0; /* 0=Aus, 1=A gesetzt, 2=A-B aktiv */
static int g_lcd_off = 0, g_hold = 0;
static int g_bars[16] = {0};
static int g_elapsed_sec = 0, g_total_sec = 0, g_sample_rate = 44100, g_bit_depth = 16;
static u32 g_rng = 0x20261227;

static const char *k_views[5] = {
    "Alle Titel", "Interpreten", "Favoriten & Top", "KI-Podcasts (TTS)", "Theater-Modus"
};
static const char *k_presets[5] = {
    "MusicBee Flat", "Warm Vinyl", "Deep Bass HQ", "Vocal / KI Clear", "Night Limiter"
};
static const int k_preset_vals[5][5] = {
    { 0,  0,  0,  0,  0},
    { 3,  2,  0, -1,  2},
    { 5,  3, -1,  1,  2},
    {-2,  0,  3,  4,  2},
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

static void scan_dir(const char *base, int depth, int is_ki_dir) {
    if (depth > 3 || g_count >= MAX_TRACKS) return;
    SceUID dfd = sceIoDopen(base);
    if (dfd < 0) return;
    SceIoDirent dir; memset(&dir, 0, sizeof(dir));
    while (sceIoDread(dfd, &dir) > 0 && g_count < MAX_TRACKS) {
        if (dir.d_name[0] != '.') {
            char full[256];
            if (snprintf(full, sizeof(full), "%s/%s", base, dir.d_name) < (int)sizeof(full)) {
                if (FIO_S_ISDIR(dir.d_stat.st_mode)) {
                    scan_dir(full, depth + 1, is_ki_dir);
                } else {
                    const char *ext = strrchr(dir.d_name, '.');
                    if (ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav"))) {
                        Track *t = &g_tracks[g_count++];
                        memset(t, 0, sizeof(Track));
                        strncpy(t->path, full, 255);
                        strncpy(t->title, dir.d_name, 47);
                        strcpy(t->artist, is_ki_dir ? "PSP KI-Assistent (TTS)" : "Unbekannt");
                        strcpy(t->album, is_ki_dir ? "KI-Podcasts 2026" : "Musik-Bibliothek");
                        t->is_wav = (!strcasecmp(ext, ".wav")) ? 1 : 0;
                        t->is_ki = is_ki_dir;
                        if (!t->is_wav && !is_ki_dir) read_id3v1(t);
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
        if (g_view_mode == 3 && !g_tracks[i].is_ki) continue;
        g_view_idx[g_vcount++] = i;
    }
    if (g_vcount == 0 && g_count > 0 && g_view_mode != 3) {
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

static void write_now_playing(const char *state) {
    SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_now.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    char buf[160];
    int n = (g_count > 0)
        ? snprintf(buf, sizeof(buf), "[%s] %s - %s (%02d:%02d)\n", state, g_tracks[g_cur].artist, g_tracks[g_cur].title, g_elapsed_sec / 60, g_elapsed_sec % 60)
        : snprintf(buf, sizeof(buf), "[STOP] Keine Titel geladen\n");
    if (n > 0) sceIoWrite(fd, buf, n);
    sceIoClose(fd);
}

static void send_track_to_ki(void) {
    if (g_count == 0) return;
    sceIoMkdir("ms0:/PSP/GAME/CAT_01_KI-Assistent", 0777);
    SceUID fd = sceIoOpen("ms0:/PSP/GAME/CAT_01_KI-Assistent/copilot_ctx.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    char prompt[220];
    int n = snprintf(prompt, sizeof(prompt), "WaveOS Musik-Kontext: Erzaehle mir kompakte Fakten und Hintergrundinfos zu '%s' von '%s'.", g_tracks[g_cur].title, g_tracks[g_cur].artist);
    if (n > 0) sceIoWrite(fd, prompt, n);
    sceIoClose(fd);
    sceIoSync("ms0:", 0);
}

static void save_state_and_db(void) {
    SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_db.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        for (int i = 0; i < g_count; ++i) {
            if (g_tracks[i].fav || g_tracks[i].plays > 0) {
                char line[300];
                int n = snprintf(line, sizeof(line), "%d|%d|%s\n", g_tracks[i].fav, g_tracks[i].plays, g_tracks[i].path);
                if (n > 0) sceIoWrite(fd, line, n);
            }
        }
        sceIoClose(fd);
    }
    if (g_count > 0) {
        SceUID rfd = sceIoOpen("ms0:/MUSIC/waveos_resume.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (rfd >= 0) {
            char rline[300];
            int rn = snprintf(rline, sizeof(rline), "%d|%s\n", g_elapsed_sec, g_tracks[g_cur].path);
            if (rn > 0) sceIoWrite(rfd, rline, rn);
            sceIoClose(rfd);
        }
    }
    sceIoSync("ms0:", 0);
}

static void load_state_and_db(void) {
    SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_db.txt", PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        static char buf[8192];
        int r = sceIoRead(fd, buf, sizeof(buf) - 1);
        sceIoClose(fd);
        if (r > 0) {
            buf[r] = 0;
            char *line = strtok(buf, "\r\n");
            while (line) {
                char *p1 = strchr(line, '|'), *p2 = p1 ? strchr(p1 + 1, '|') : NULL;
                if (p1 && p2) {
                    int fav = atoi(line), plays = atoi(p1 + 1);
                    for (int i = 0; i < g_count; ++i) {
                        if (strcmp(g_tracks[i].path, p2 + 1) == 0) { g_tracks[i].fav = fav; g_tracks[i].plays = plays; break; }
                    }
                }
                line = strtok(NULL, "\r\n");
            }
        }
    }
    SceUID rfd = sceIoOpen("ms0:/MUSIC/waveos_resume.txt", PSP_O_RDONLY, 0777);
    if (rfd >= 0) {
        char rbuf[300] = {0};
        int rr = sceIoRead(rfd, rbuf, sizeof(rbuf) - 1);
        sceIoClose(rfd);
        if (rr > 0) {
            char *sep = strchr(rbuf, '|');
            if (sep) {
                int sec = atoi(rbuf);
                char *nl = strpbrk(sep + 1, "\r\n");
                if (nl) *nl = 0;
                for (int i = 0; i < g_count; ++i) {
                    if (strcmp(g_tracks[i].path, sep + 1) == 0) { g_cur = i; g_seek_abs_sec = sec; break; }
                }
            }
        }
    }
}

static void apply_hq_dsp(short *pcm, int samples) {
    if (g_bitperfect) {
        for (int b = 0; b < 16; ++b) {
            int v = abs(pcm[(b * (samples / 16)) * 2]) >> 11;
            g_bars[b] = (g_bars[b] + (v > 12 ? 12 : v)) >> 1;
        }
        return;
    }
    static s64 lp1_l = 0, lp1_r = 0, lp2_l = 0, lp2_r = 0;
    s64 sub_g = g_eq_bands[0], low_g = g_eq_bands[1], mid_g = g_eq_bands[2], hi_g = g_eq_bands[3] + g_eq_bands[4];
    for (int i = 0; i < samples; ++i) {
        s64 l = (s64)pcm[i * 2] << 8;
        s64 r = (s64)pcm[i * 2 + 1] << 8;
        lp1_l = (lp1_l * 15 + l) >> 4; lp1_r = (lp1_r * 15 + r) >> 4;
        lp2_l = (lp2_l * 3 + l) >> 2;  lp2_r = (lp2_r * 3 + r) >> 2;
        s64 hi_l = l - lp2_l, hi_r = r - lp2_r;
        s64 mid_l = lp2_l - lp1_l, mid_r = lp2_r - lp1_r;
        l += ((lp1_l * sub_g) >> 4) + ((mid_l * (low_g + mid_g)) >> 5) + ((hi_l * hi_g) >> 5);
        r += ((lp1_r * sub_g) >> 4) + ((mid_r * (low_g + mid_g)) >> 5) + ((hi_r * hi_g) >> 5);

        g_rng = g_rng * 1664525U + 1013904223U;
        s64 d1 = (s64)(g_rng >> 24) - 128;
        g_rng = g_rng * 1664525U + 1013904223U;
        s64 d2 = (s64)(g_rng >> 24) - 128;
        l = (l + d1 + d2) >> 8;
        r = (r + d1 + d2) >> 8;

        if (l > 24000) l = 24000 + ((l - 24000) >> 2);
        else if (l < -24000) l = -24000 + ((l + 24000) >> 2);
        if (r > 24000) r = 24000 + ((r - 24000) >> 2);
        else if (r < -24000) r = -24000 + ((r + 24000) >> 2);

        if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
        if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
        pcm[i * 2] = (short)l; pcm[i * 2 + 1] = (short)r;
    }
    for (int b = 0; b < 16; ++b) {
        int v = abs(pcm[(b * (samples / 16)) * 2]) >> 11;
        g_bars[b] = (g_bars[b] + (v > 12 ? 12 : v)) >> 1;
    }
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

static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC);
    sceUtilityLoadModule(PSP_MODULE_AV_MP3);
    sceMp3InitResource();

    static unsigned char mp3_buf[16 * 1024] __attribute__((aligned(64)));
    static short pcm_buf[1152 * 2 * 2] __attribute__((aligned(64)));
    static unsigned char raw_wav[1024 * 8] __attribute__((aligned(64)));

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
            int fmt  = hdr[20] | (hdr[21] << 8);
            int ch   = hdr[22] | (hdr[23] << 8);
            int rate = hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | (hdr[27] << 24);
            int bits = hdr[34] | (hdr[35] << 8);
            if (rate <= 0) rate = 44100;
            if (ch <= 0) ch = 2;
            if (bits <= 0) bits = 16;
            g_sample_rate = rate; g_bit_depth = bits;

            int frame_bytes = ch * (bits / 8);
            SceOff data_bytes = sceIoLseek(fd, 0, PSP_SEEK_END) - 44;
            sceIoLseek(fd, 44, PSP_SEEK_SET);
            if (frame_bytes > 0) g_total_sec = (int)(data_bytes / (rate * frame_bytes));

            int use_src = (!g_bitperfect || (rate != 44100 && rate != 48000));
            int ach = -1;
            if (use_src) ach = sceAudioSRCChReserve(1024, rate, 2);
            else ach = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO);

            int total_smp = 0;
            if (g_seek_abs_sec > 0) {
                total_smp = g_seek_abs_sec * rate;
                g_seek_abs_sec = -1;
                sceIoLseek(fd, 44 + (SceOff)total_smp * frame_bytes, PSP_SEEK_SET);
            }

            while (g_playing && !g_exit && ach >= 0) {
                if (g_paused) { sceKernelDelayThread(20000); continue; }
                if (g_seek_delta != 0) {
                    total_smp += g_seek_delta * rate;
                    g_seek_delta = 0;
                    if (total_smp < 0) total_smp = 0;
                    sceIoLseek(fd, 44 + (SceOff)total_smp * frame_bytes, PSP_SEEK_SET);
                }
                if (g_ab_state == 2 && g_elapsed_sec >= g_ab_b && g_ab_b > g_ab_a) {
                    total_smp = g_ab_a * rate;
                    sceIoLseek(fd, 44 + (SceOff)total_smp * frame_bytes, PSP_SEEK_SET);
                }

                int need = 1024 * frame_bytes;
                int r = sceIoRead(fd, raw_wav, need);
                if (r < need) break;

                for (int i = 0; i < 1024; ++i) {
                    short sl = 0, sr = 0;
                    int off = i * frame_bytes;
                    if (bits == 16) {
                        sl = (short)(raw_wav[off] | (raw_wav[off + 1] << 8));
                        sr = (ch == 2) ? (short)(raw_wav[off + 2] | (raw_wav[off + 3] << 8)) : sl;
                    } else if (bits == 24) {
                        sl = (short)((raw_wav[off + 1] | (raw_wav[off + 2] << 8)));
                        sr = (ch == 2) ? (short)((raw_wav[off + 4] | (raw_wav[off + 5] << 8))) : sl;
                    } else if (bits == 32 && fmt == 3) {
                        float fl, fr;
                        memcpy(&fl, raw_wav + off, 4);
                        fr = (ch == 2) ? *(float *)(raw_wav + off + 4) : fl;
                        int il = (int)(fl * 32767.0f), ir = (int)(fr * 32767.0f);
                        sl = (short)(il > 32767 ? 32767 : (il < -32768 ? -32768 : il));
                        sr = (short)(ir > 32767 ? 32767 : (ir < -32768 ? -32768 : ir));
                    } else if (bits == 32) {
                        sl = (short)(raw_wav[off + 2] | (raw_wav[off + 3] << 8));
                        sr = (ch == 2) ? (short)(raw_wav[off + 6] | (raw_wav[off + 7] << 8)) : sl;
                    }
                    pcm_buf[i * 2] = sl;
                    pcm_buf[i * 2 + 1] = sr;
                }

                apply_hq_dsp(pcm_buf, 1024);
                if (use_src) sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, pcm_buf);
                else sceAudioOutputPannedBlocking(ach, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, pcm_buf);
                total_smp += 1024;
                g_elapsed_sec = total_smp / rate;
            }
            if (ach >= 0) {
                if (use_src) sceAudioSRCChRelease();
                else sceAudioChRelease(ach);
            }
        } else {
            g_bit_depth = 16;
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

                    int use_src = !g_bitperfect;
                    int ach = use_src
                        ? sceAudioSRCChReserve(1152, g_sample_rate, 2)
                        : sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1152, PSP_AUDIO_FORMAT_STEREO);

                    int total_smp = 0;
                    if (g_seek_abs_sec > 0) {
                        total_smp = g_seek_abs_sec * g_sample_rate;
                        g_seek_abs_sec = -1;
                    }
                    sceMp3SetLoopNum(handle, 0);
                    while (g_playing && !g_exit && ach >= 0) {
                        if (g_paused) { sceKernelDelayThread(20000); continue; }
                        if (g_seek_delta != 0) {
                            total_smp += g_seek_delta * g_sample_rate;
                            g_seek_delta = 0;
                            if (total_smp < 0) total_smp = 0;
                            sceMp3ResetPlayPosition(handle);
                        }
                        if (g_ab_state == 2 && g_elapsed_sec >= g_ab_b && g_ab_b > g_ab_a) {
                            total_smp = g_ab_a * g_sample_rate;
                            sceMp3ResetPlayPosition(handle);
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
                        apply_hq_dsp(out, smp);
                        if (use_src) sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, out);
                        else {
                            sceAudioSetChannelDataLen(ach, smp);
                            sceAudioOutputPannedBlocking(ach, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, out);
                        }
                        total_smp += smp;
                        g_elapsed_sec = total_smp / g_sample_rate;
                    }
                    if (ach >= 0) {
                        if (use_src) sceAudioSRCChRelease();
                        else sceAudioChRelease(ach);
                    }
                }
                sceMp3ReleaseMp3Handle(handle);
            }
        }
        sceIoClose(fd);
        if (g_playing && !g_exit) {
            t->plays++;
            save_state_and_db();
            g_track_done = 1;
        }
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
    scan_dir("ms0:/MUSIC", 0, 0);
    scan_dir("ms0:/PSP/GAME/CAT_01_KI-Assistent", 1, 1);
    load_state_and_db();
    rebuild_view();
    write_now_playing("STOP");

    int ath = sceKernelCreateThread("wave_aud", audio_thread, 0x12, 0x8000, 0, 0);
    if (ath >= 0) sceKernelStartThread(ath, 0, 0);

    SceCtrlData pad; u32 prev = 0;
    const char *rep_str[3] = { "AUS", "TITEL", "ALLE" };
    char toast[68] = "WaveOS v3.0 HQ bereit | [L+R] Ansicht | [SELECT+/\\] KI-Info";

    while (!g_exit) {
        if (g_track_done) {
            int qnext = pop_queue();
            if (qnext >= 0) g_cur = qnext;
            else if (g_repeat == 1) { /* selbes Lied */ }
            else if (g_shuffle && g_count > 1) g_cur = rand() % g_count;
            else if (g_cur + 1 < g_count) g_cur++;
            else if (g_repeat == 2 && g_count > 0) g_cur = 0;
            else g_playing = 0;
            g_ab_state = 0;
            g_track_done = 0;
            write_now_playing(g_playing ? "PLAY" : "STOP");
        }

        if (!g_lcd_off) {
            pspDebugScreenSetXY(0, 0);
            int bat = scePowerGetBatteryLifePercent();
            int mhz = scePowerGetCpuClockFrequency();
            printf("====================================================================\n");
            printf("  WAVEOS v3.0 HQ (MusicBee + KI) | Akku:%d%% | %dMHz | Q:%d\n", bat, mhz, g_qcount);
            printf("====================================================================\n");

            if (g_count > 0) {
                Track *cur = &g_tracks[g_cur];
                printf("  %s %-42.42s %02d:%02d / %02d:%02d\n",
                       g_playing ? (g_paused ? "[PAUSE]" : "[PLAY ]") : "[STOP ]",
                       cur->title, g_elapsed_sec / 60, g_elapsed_sec % 60, g_total_sec / 60, g_total_sec % 60);
                printf("  %-24.24s | %d-Bit/%dHz | %s\n",
                       cur->artist, g_bit_depth, g_sample_rate,
                       g_bitperfect ? "BIT-PERFECT DAC" : "48kHz SRC+TPDF");
            } else {
                printf("  Keine MP3/WAV-Dateien in ms0:/MUSIC/ gefunden.\n  Lege Musik in ms0:/MUSIC/ ab und starte WaveOS neu.\n");
            }

            if (g_view_mode == 4) {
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
                const char *ab_txt = (g_ab_state == 0) ? "AUS" : (g_ab_state == 1) ? "A gesetzt" : "A-B AKTIV";
                printf("  EQ:[%s] (%+d/%+d/%+d/%+d/%+d) | A-B:%s\n",
                       g_bitperfect ? "BYPASS" : k_presets[g_eq_preset],
                       g_eq_bands[0], g_eq_bands[1], g_eq_bands[2], g_eq_bands[3], g_eq_bands[4], ab_txt);
                printf("  Ansicht: %-26.26s | Rep:%s | Shuf:%s\n",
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
            printf(" [X]Play [O]Queue [[]Fav [/\\]EQ [L+R]View [START]A-B [SEL+/\\]KI [R]LCD\n");
        }

        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_RTRIGGER)) {
            g_view_mode = (g_view_mode + 1) % 5;
            if (g_view_mode < 4) rebuild_view();
            pspDebugScreenClear();
            snprintf(toast, sizeof(toast), "Ansicht: %s", k_views[g_view_mode]);
        } else if ((pad.Buttons & PSP_CTRL_SELECT) && (pr & PSP_CTRL_TRIANGLE)) {
            send_track_to_ki();
            snprintf(toast, sizeof(toast), "Song an KI-Assistent gesendet! ([L+R+NOTE] oeffnen)");
        } else if ((pad.Buttons & PSP_CTRL_SELECT) && (pr & PSP_CTRL_SQUARE)) {
            g_bitperfect = !g_bitperfect;
            snprintf(toast, sizeof(toast), "Audio-Pfad: %s", g_bitperfect ? "BIT-PERFECT DAC (Direct)" : "48kHz SRC + 64-Bit DSP + TPDF");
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
            if (pr & PSP_CTRL_LEFT && g_playing)  { g_seek_delta = -15; snprintf(toast, sizeof(toast), "Spule -15 Sek."); }
            if (pr & PSP_CTRL_RIGHT && g_playing) { g_seek_delta =  15; snprintf(toast, sizeof(toast), "Spule +15 Sek."); }
            if (pr & PSP_CTRL_CROSS && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                if (g_playing && g_cur == target) {
                    g_paused = !g_paused;
                    write_now_playing(g_paused ? "PAUSE" : "PLAY");
                } else {
                    g_cur = target; g_playing = 0; g_ab_state = 0;
                    sceKernelDelayThread(40000);
                    g_playing = 1; g_paused = 0;
                    write_now_playing("PLAY");
                }
                scePowerSetClockFrequency(133, 133, 66);
            }
            if (pr & PSP_CTRL_CIRCLE && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                enqueue_next(target);
                snprintf(toast, sizeof(toast), "Warteschlange (Platz %d): %.34s", g_qcount, g_tracks[target].title);
            }
            if (pr & PSP_CTRL_TRIANGLE && !(pad.Buttons & PSP_CTRL_SELECT)) {
                g_bitperfect = 0;
                g_eq_preset = (g_eq_preset + 1) % 5;
                for (int b = 0; b < 5; ++b) g_eq_bands[b] = k_preset_vals[g_eq_preset][b];
                snprintf(toast, sizeof(toast), "MusicBee HQ-EQ: %s", k_presets[g_eq_preset]);
            }
            if (pr & PSP_CTRL_SQUARE && !(pad.Buttons & PSP_CTRL_SELECT) && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                g_tracks[target].fav = !g_tracks[target].fav;
                save_state_and_db();
                snprintf(toast, sizeof(toast), "%s: %.40s", g_tracks[target].fav ? "Favorit gesetzt" : "Favorit entfernt", g_tracks[target].title);
            }
            if (pr & PSP_CTRL_SELECT) {
                if (!g_shuffle) { g_shuffle = 1; snprintf(toast, sizeof(toast), "Shuffle: AN"); }
                else { g_shuffle = 0; g_repeat = (g_repeat + 1) % 3; snprintf(toast, sizeof(toast), "Shuffle: AUS | Repeat: %s", rep_str[g_repeat]); }
            }
            if (pr & PSP_CTRL_START && g_playing) {
                if (g_ab_state == 0) { g_ab_a = g_elapsed_sec; g_ab_state = 1; snprintf(toast, sizeof(toast), "A-B Loop: Punkt A gesetzt (%02d:%02d)", g_ab_a / 60, g_ab_a % 60); }
                else if (g_ab_state == 1) { g_ab_b = g_elapsed_sec; g_ab_state = 2; snprintf(toast, sizeof(toast), "A-B Loop AKTIV (%02d:%02d -> %02d:%02d)", g_ab_a / 60, g_ab_a % 60, g_ab_b / 60, g_ab_b % 60); }
                else { g_ab_state = 0; snprintf(toast, sizeof(toast), "A-B Loop beendet"); }
            }
        }
        sceDisplayWaitVblankStart();
    }

    if (g_playing) save_state_and_db();
    g_playing = 0;
    write_now_playing("STOP");
    sceKernelDelayThread(60000);
    sceKernelExitGame();
    return 0;
}
