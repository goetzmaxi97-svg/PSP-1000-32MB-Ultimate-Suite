#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspaudio.h>
#include <pspmp3.h>
#include <pspatrac3.h>
#include <psphprm.h>
#include <pspjpeg.h>
#include <psputility.h>
#include <psppower.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

PSP_MODULE_INFO("WaveOS_v4_Ultimate_2026", 0, 4, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(4096);

#define printf pspDebugScreenPrintf
#define MAX_TRACKS 256
#define MAX_QUEUE  32
#define MAX_LRC    96
#define MAX_M3U    16

typedef struct {
    char path[256];
    char title[48];
    char artist[36];
    char album[36];
    u32 audio_offset;
    int fmt_type; /* 0=MP3, 1=WAV, 2=AT3 */
    int is_ki;
    int fav;
    int plays;
} Track;

typedef struct {
    int time_sec;
    char text[64];
} LrcLine;

static Track g_tracks[MAX_TRACKS];
static int g_view_idx[MAX_TRACKS];
static int g_count = 0, g_vcount = 0;
static int g_cur = 0, g_sel = 0, g_scroll = 0;
static int g_queue[MAX_QUEUE], g_qcount = 0;

static char g_m3u_files[MAX_M3U][256];
static char g_m3u_names[MAX_M3U][40];
static int g_m3u_count = 0, g_m3u_sel = 0;

static LrcLine g_lrc[MAX_LRC];
static int g_lrc_count = 0;

static volatile int g_playing = 0, g_paused = 0, g_track_done = 0, g_exit = 0;
static volatile int g_seek_delta = 0, g_seek_abs_sec = -1;
static volatile int g_fade_vol = 32768, g_fade_dir = 0; /* 0=stabil, -1=fade out */

static int g_repeat = 2; /* 0=Aus, 1=Titel, 2=Alle */
static int g_shuffle = 0;
static int g_view_mode = 0; /* 0=Alle, 1=Interpreten, 2=Alben, 3=M3U-Playlists, 4=Favoriten/Top, 5=KI-Podcasts, 6=Theater+Lyrics */
static int g_bitperfect = 0;
static int g_eq_preset = 0;
static int g_fx_mode = 0;
static const char *k_fx_names[5] = { "Spatial: Aus", "Atmos HRTF (HP)", "Virtual 7.1 (HP)", "Atmos 3D (Speaker)", "Wide Stage (Speaker)" };
static int g_eq_bands[5] = { 0, 0, 0, 0, 0 };
static int g_ab_state = 0, g_ab_a = 0, g_ab_b = 0;
static int g_sleep_min = 0;
static u64 g_sleep_end_tick = 0;
static int g_lcd_off = 0, g_hold = 0;
static int g_bars[16] = {0};
static int g_elapsed_sec = 0, g_total_sec = 0, g_sample_rate = 44100, g_bit_depth = 16;
static u32 g_rng = 0x20261227;

static const char *k_views[7] = {
    "Alle Titel", "Interpreten", "Alben-Ansicht", "M3U-Playlisten", "Favoriten & Top", "KI-Podcasts (TTS)", "Theater + Lyrics"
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

static void extract_id3_text(const unsigned char *src, int len, char *dst, int max_dst) {
    if (len <= 1) return;
    int enc = src[0];
    int out = 0;
    if (enc == 1 || enc == 2) {
        int start = (len >= 3 && ((src[1]==0xFF && src[2]==0xFE) || (src[1]==0xFE && src[2]==0xFF))) ? 3 : 1;
        for (int i = start; i + 1 < len && out < max_dst - 1; i += 2) {
            unsigned char c = (src[1] == 0xFE) ? src[i + 1] : src[i];
            if (c >= 32 && c < 127) dst[out++] = (char)c;
        }
    } else {
        for (int i = 1; i < len && out < max_dst - 1; ++i) {
            if (src[i] >= 32 && src[i] < 127) dst[out++] = (char)src[i];
        }
    }
    dst[out] = 0;
}

static void read_tags(Track *t) {
    SceUID fd = sceIoOpen(t->path, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    SceOff sz = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);

    unsigned char hdr[10];
    if (sceIoRead(fd, hdr, 10) == 10 && memcmp(hdr, "ID3", 3) == 0) {
        u32 tag_sz = ((hdr[6] & 0x7F) << 21) | ((hdr[7] & 0x7F) << 14) | ((hdr[8] & 0x7F) << 7) | (hdr[9] & 0x7F);
        t->audio_offset = 10 + tag_sz;
        u32 read_lim = (tag_sz > 4096) ? 4096 : tag_sz;
        unsigned char *buf = (unsigned char *)malloc(read_lim);
        if (buf) {
            int r = sceIoRead(fd, buf, read_lim);
            int pos = 0;
            while (pos + 10 < r) {
                if (buf[pos] == 0) break;
                u32 fsz = (hdr[3] == 4)
                    ? (((buf[pos+4]&0x7F)<<21)|((buf[pos+5]&0x7F)<<14)|((buf[pos+6]&0x7F)<<7)|(buf[pos+7]&0x7F))
                    : ((buf[pos+4]<<24)|(buf[pos+5]<<16)|(buf[pos+6]<<8)|buf[pos+7]);
                if (fsz == 0 || pos + 10 + (int)fsz > r) break;
                if (memcmp(buf + pos, "TIT2", 4) == 0) extract_id3_text(buf + pos + 10, fsz, t->title, 48);
                else if (memcmp(buf + pos, "TPE1", 4) == 0) extract_id3_text(buf + pos + 10, fsz, t->artist, 36);
                else if (memcmp(buf + pos, "TALB", 4) == 0) extract_id3_text(buf + pos + 10, fsz, t->album, 36);
                pos += 10 + fsz;
            }
            free(buf);
        }
    }

    if (sz > 128 && (strcmp(t->artist, "Unbekannt") == 0 || strcmp(t->album, "Musik-Bibliothek") == 0)) {
        sceIoLseek(fd, sz - 128, PSP_SEEK_SET);
        char tag[128];
        if (sceIoRead(fd, tag, 128) == 128 && memcmp(tag, "TAG", 3) == 0) {
            char tt[31]={0}, ta[31]={0}, tl[31]={0};
            memcpy(tt, tag + 3, 30); trim_pad(tt, 30);
            memcpy(ta, tag + 33, 30); trim_pad(ta, 30);
            memcpy(tl, tag + 63, 30); trim_pad(tl, 30);
            if (tt[0] && strstr(t->title, ".mp3")) strncpy(t->title, tt, 47);
            if (ta[0] && strcmp(t->artist, "Unbekannt") == 0) strncpy(t->artist, ta, 35);
            if (tl[0] && strcmp(t->album, "Musik-Bibliothek") == 0) strncpy(t->album, tl, 35);
        }
    }
    sceIoClose(fd);
}

static u32 g_cover_rgba[128 * 128] __attribute__((aligned(64)));
static int g_has_cover = 0;

static void load_cover_art(const char *audio_path) {
    g_has_cover = 0;
    char cand[3][256];
    strncpy(cand[0], audio_path, 255); cand[0][255] = 0;
    char *dot = strrchr(cand[0], '.');
    if (dot) strcpy(dot, ".jpg");

    strncpy(cand[1], audio_path, 255); cand[1][255] = 0;
    char *sl = strrchr(cand[1], '/');
    if (sl) strcpy(sl + 1, "cover.jpg");

    strncpy(cand[2], audio_path, 255); cand[2][255] = 0;
    sl = strrchr(cand[2], '/');
    if (sl) strcpy(sl + 1, "folder.jpg");

    for (int c = 0; c < 3; ++c) {
        SceUID fd = sceIoOpen(cand[c], PSP_O_RDONLY, 0777);
        if (fd < 0) continue;
        SceOff sz = sceIoLseek(fd, 0, PSP_SEEK_END);
        sceIoLseek(fd, 0, PSP_SEEK_SET);
        if (sz > 64 && sz <= 256 * 1024) {
            unsigned char *jbuf = (unsigned char *)malloc((size_t)sz);
            if (jbuf) {
                int rd = sceIoRead(fd, jbuf, (SceSize)sz);
                if (rd > 64 && sceJpegInitMJpeg() >= 0) {
                    if (sceJpegCreateMJpeg(128, 128) >= 0) {
                        if (sceJpegDecodeMJpeg(jbuf, rd, (u8 *)g_cover_rgba, 0) >= 0) {
                            g_has_cover = 1;
                        }
                        sceJpegDeleteMJpeg();
                    }
                    sceJpegFinishMJpeg();
                }
                free(jbuf);
            }
        }
        sceIoClose(fd);
        if (g_has_cover) break;
    }
}

static void draw_cover_vram(int ox, int oy) {
    if (!g_has_cover) return;
    u32 *vram = (u32 *)0x44000000;
    for (int y = 0; y < 128; ++y) {
        u32 *dst = vram + (oy + y) * 512 + ox;
        u32 *src = g_cover_rgba + y * 128;
        for (int x = 0; x < 128; ++x) dst[x] = src[x] | 0xFF000000;
    }
}

static void load_lrc_for_track(const char *audio_path) {
    g_lrc_count = 0;
    char lrc_path[256];
    strncpy(lrc_path, audio_path, 255); lrc_path[255] = 0;
    char *dot = strrchr(lrc_path, '.');
    if (!dot) return;
    strcpy(dot, ".lrc");

    SceUID fd = sceIoOpen(lrc_path, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    static char buf[8192];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;

    char *line = strtok(buf, "\r\n");
    while (line && g_lrc_count < MAX_LRC) {
        if (line[0] == '[' && line[1] >= '0' && line[1] <= '9') {
            int mm = atoi(line + 1);
            char *col = strchr(line, ':');
            char *rb  = strchr(line, ']');
            if (col && rb && rb > col) {
                int ss = atoi(col + 1);
                g_lrc[g_lrc_count].time_sec = mm * 60 + ss;
                strncpy(g_lrc[g_lrc_count].text, rb + 1, 63);
                g_lrc[g_lrc_count].text[63] = 0;
                g_lrc_count++;
            }
        }
        line = strtok(NULL, "\r\n");
    }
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
                    if (ext && (!strcasecmp(ext, ".m3u") || !strcasecmp(ext, ".m3u8")) && g_m3u_count < MAX_M3U) {
                        strncpy(g_m3u_files[g_m3u_count], full, 255);
                        strncpy(g_m3u_names[g_m3u_count], dir.d_name, 39);
                        g_m3u_count++;
                    } else if (ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav") || !strcasecmp(ext, ".at3"))) {
                        Track *t = &g_tracks[g_count++];
                        memset(t, 0, sizeof(Track));
                        strncpy(t->path, full, 255);
                        strncpy(t->title, dir.d_name, 47);
                        strcpy(t->artist, is_ki_dir ? "PSP KI-Assistent (TTS)" : "Unbekannt");
                        strcpy(t->album, is_ki_dir ? "KI-Podcasts 2026" : "Musik-Bibliothek");
                        t->fmt_type = (!strcasecmp(ext, ".wav")) ? 1 : (!strcasecmp(ext, ".at3")) ? 2 : 0;
                        t->is_ki = is_ki_dir;
                        if (t->fmt_type == 0 && !is_ki_dir) read_tags(t);
                    }
                }
            }
        }
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);
}

static void load_m3u_playlist(const char *m3u_path) {
    g_vcount = 0;
    SceUID fd = sceIoOpen(m3u_path, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    static char buf[8192];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;

    char *line = strtok(buf, "\r\n");
    while (line && g_vcount < MAX_TRACKS) {
        if (line[0] && line[0] != '#') {
            for (int i = 0; i < g_count; ++i) {
                if (strcasecmp(g_tracks[i].path, line) == 0 || strstr(g_tracks[i].path, line) != NULL) {
                    g_view_idx[g_vcount++] = i;
                    break;
                }
            }
        }
        line = strtok(NULL, "\r\n");
    }
    g_sel = 0; g_scroll = 0;
}

static void rebuild_view(void) {
    if (g_view_mode == 3) {
        if (g_m3u_count > 0) load_m3u_playlist(g_m3u_files[g_m3u_sel]);
        else g_vcount = 0;
        return;
    }
    g_vcount = 0;
    for (int i = 0; i < g_count; ++i) {
        if (g_view_mode == 4 && !g_tracks[i].fav && g_tracks[i].plays == 0) continue;
        if (g_view_mode == 5 && !g_tracks[i].is_ki) continue;
        g_view_idx[g_vcount++] = i;
    }
    if (g_vcount == 0 && g_count > 0 && g_view_mode != 5) {
        for (int i = 0; i < g_count; ++i) g_view_idx[g_vcount++] = i;
    }
    for (int i = 0; i < g_vcount - 1; ++i) {
        for (int j = i + 1; j < g_vcount; ++j) {
            Track *a = &g_tracks[g_view_idx[i]], *b = &g_tracks[g_view_idx[j]];
            int swap = 0;
            if (g_view_mode == 1) swap = strcasecmp(a->artist, b->artist) > 0;
            else if (g_view_mode == 2) swap = strcasecmp(a->album, b->album) > 0;
            else if (g_view_mode == 4) swap = (b->fav * 100 + b->plays) > (a->fav * 100 + a->plays);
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
    int n = snprintf(prompt, sizeof(prompt), "WaveOS Musik-Kontext: Erzaehle mir kompakte Fakten und Hintergrundinfos zu '%s' von '%s' (Album: %s).",
                     g_tracks[g_cur].title, g_tracks[g_cur].artist, g_tracks[g_cur].album);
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

typedef struct {
    double b0, b1, b2, a1, a2;
    double x1l, x2l, y1l, y2l;
    double x1r, x2r, y1r, y2r;
} Biquad;

static Biquad g_bq[5];
static int g_bq_dirty = 1;

static void update_biquads(double fs) {
    static const double freqs[5] = { 60.0, 230.0, 910.0, 4000.0, 14000.0 };
    if (fs <= 8000.0) fs = 44100.0;
    for (int i = 0; i < 5; ++i) {
        double db = (double)g_eq_bands[i];
        double A  = pow(10.0, db / 40.0);
        double w0 = 2.0 * 3.14159265358979323846 * freqs[i] / fs;
        double cw = cos(w0), sw = sin(w0);
        double alpha = sw / (2.0 * 1.15);
        double b0, b1, b2, a0, a1, a2;
        if (i == 0) {
            double sq = 2.0 * sqrt(A) * alpha;
            b0 = A * ((A + 1.0) - (A - 1.0) * cw + sq);
            b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cw);
            b2 = A * ((A + 1.0) - (A - 1.0) * cw - sq);
            a0 = (A + 1.0) + (A - 1.0) * cw + sq;
            a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cw);
            a2 = (A + 1.0) + (A - 1.0) * cw - sq;
        } else if (i == 4) {
            double sq = 2.0 * sqrt(A) * alpha;
            b0 = A * ((A + 1.0) + (A - 1.0) * cw + sq);
            b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
            b2 = A * ((A + 1.0) + (A - 1.0) * cw - sq);
            a0 = (A + 1.0) - (A - 1.0) * cw + sq;
            a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw);
            a2 = (A + 1.0) - (A - 1.0) * cw - sq;
        } else {
            b0 = 1.0 + alpha * A; b1 = -2.0 * cw; b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A; a1 = -2.0 * cw; a2 = 1.0 - alpha / A;
        }
        g_bq[i].b0 = b0 / a0; g_bq[i].b1 = b1 / a0; g_bq[i].b2 = b2 / a0;
        g_bq[i].a1 = a1 / a0; g_bq[i].a2 = a2 / a0;
    }
    g_bq_dirty = 0;
}

static void apply_hq_dsp(short *pcm, int samples) {
    static short dly_l[4096] = {0}, dly_r[4096] = {0};
    static int dly_pos = 0;
    static double env = 0.0, lp_sub = 0.0;
    if (g_bq_dirty) update_biquads((double)g_sample_rate);

    for (int i = 0; i < samples; ++i) {
        if (g_fade_dir < 0 && g_fade_vol > 0) {
            g_fade_vol -= 1;
            if (g_fade_vol < 0) g_fade_vol = 0;
        }
        if (g_bitperfect && g_fade_vol >= 32768) continue;

        double l = (double)pcm[i * 2], r = (double)pcm[i * 2 + 1];
        if (!g_bitperfect) {
            for (int b = 0; b < 5; ++b) {
                if (g_eq_bands[b] == 0) continue;
                Biquad *q = &g_bq[b];
                double yl = q->b0 * l + q->b1 * q->x1l + q->b2 * q->x2l - q->a1 * q->y1l - q->a2 * q->y2l;
                q->x2l = q->x1l; q->x1l = l; q->y2l = q->y1l; q->y1l = yl; l = yl;
                double yr = q->b0 * r + q->b1 * q->x1r + q->b2 * q->x2r - q->a1 * q->y1r - q->a2 * q->y2r;
                q->x2r = q->x1r; q->x1r = r; q->y2r = q->y1r; q->y1r = yr; r = yr;
            }
            if (g_fx_mode > 0) {
                double mid = 0.5 * (l + r), side = 0.5 * (l - r);
                if (g_fx_mode == 1) {
                    int itd = (dly_pos - 21) & 4095, ap1 = (dly_pos - 347) & 4095, ap2 = (dly_pos - 113) & 4095;
                    l = mid + 1.28 * side + 0.18 * dly_r[itd] + 0.22 * dly_r[ap1] - 0.14 * dly_l[ap2];
                    r = mid - 1.28 * side + 0.18 * dly_l[itd] + 0.22 * dly_l[ap1] - 0.14 * dly_r[ap2];
                } else if (g_fx_mode == 2) {
                    int s1 = (dly_pos - 587) & 4095, s2 = (dly_pos - 1277) & 4095;
                    l = mid + 1.48 * side + 0.16 * (dly_l[s1] - dly_r[s2]);
                    r = mid - 1.48 * side + 0.16 * (dly_r[s1] - dly_l[s2]);
                } else if (g_fx_mode == 3) {
                    int xt = (dly_pos - 15) & 4095;
                    lp_sub = 0.94 * lp_sub + 0.06 * mid;
                    double harm = (lp_sub * fabs(lp_sub)) / 65536.0;
                    l = mid + 1.65 * side - 0.30 * dly_r[xt] + 0.28 * harm;
                    r = mid - 1.65 * side - 0.30 * dly_l[xt] + 0.28 * harm;
                } else if (g_fx_mode == 4) {
                    int xt = (dly_pos - 12) & 4095;
                    l = 1.15 * mid + 1.45 * side - 0.24 * dly_r[xt];
                    r = 1.15 * mid - 1.45 * side - 0.24 * dly_l[xt];
                }
            }
            double pk = fabs(l) > fabs(r) ? fabs(l) : fabs(r);
            env = (pk > env) ? (0.92 * env + 0.08 * pk) : (0.9992 * env + 0.0008 * pk);
            if (env > 25000.0) {
                double gain = (25000.0 + 0.25 * (env - 25000.0)) / env;
                l *= gain; r *= gain;
            }
            g_rng = g_rng * 1664525U + 1013904223U;
            double d1 = ((double)(g_rng >> 24) - 128.0) / 256.0;
            g_rng = g_rng * 1664525U + 1013904223U;
            double d2 = ((double)(g_rng >> 24) - 128.0) / 256.0;
            l += d1 + d2; r += d1 + d2;
        }
        dly_l[dly_pos] = (short)(l > 32767.0 ? 32767.0 : (l < -32768.0 ? -32768.0 : l));
        dly_r[dly_pos] = (short)(r > 32767.0 ? 32767.0 : (r < -32768.0 ? -32768.0 : r));
        dly_pos = (dly_pos + 1) & 4095;

        l = (l * (double)g_fade_vol) / 32768.0;
        r = (r * (double)g_fade_vol) / 32768.0;
        if (l > 32767.0) l = 32767.0; else if (l < -32768.0) l = -32768.0;
        if (r > 32767.0) r = 32767.0; else if (r < -32768.0) r = -32768.0;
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
    sceUtilityLoadModule(PSP_MODULE_AV_ATRAC3PLUS);
    sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC);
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
        load_lrc_for_track(t->path);
        load_cover_art(t->path);
        g_track_done = 0;
        g_elapsed_sec = 0; g_total_sec = 0;
        g_fade_vol = 32768; g_fade_dir = 0;

        SceUID fd = sceIoOpen(t->path, PSP_O_RDONLY, 0777);
        if (fd < 0) { g_playing = 0; continue; }

        if (t->fmt_type == 1) {
            unsigned char hdr[44];
            sceIoRead(fd, hdr, 44);
            int fmt  = hdr[20] | (hdr[21] << 8);
            int ch   = hdr[22] | (hdr[23] << 8);
            int rate = hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | (hdr[27] << 24);
            int bits = hdr[34] | (hdr[35] << 8);
            if (rate <= 0) rate = 44100;
            if (ch <= 0) ch = 2;
            if (bits <= 0) bits = 16;
            g_sample_rate = rate; g_bq_dirty = 1; g_bit_depth = bits;

            int frame_bytes = ch * (bits / 8);
            SceOff data_bytes = sceIoLseek(fd, 0, PSP_SEEK_END) - 44;
            sceIoLseek(fd, 44, PSP_SEEK_SET);
            if (frame_bytes > 0) g_total_sec = (int)(data_bytes / (rate * frame_bytes));

            int use_src = (!g_bitperfect || (rate != 44100 && rate != 48000));
            int ach = use_src ? sceAudioSRCChReserve(1024, rate, 2)
                              : sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO);

            int total_smp = 0;
            if (g_seek_abs_sec > 0) {
                total_smp = g_seek_abs_sec * rate;
                g_seek_abs_sec = -1;
                sceIoLseek(fd, 44 + (SceOff)total_smp * frame_bytes, PSP_SEEK_SET);
            }

            while (g_playing && !g_exit && ach >= 0) {
                if (g_fade_dir < 0 && g_fade_vol == 0) { g_playing = 0; break; }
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
                        sl = (short)(raw_wav[off + 1] | (raw_wav[off + 2] << 8));
                        sr = (ch == 2) ? (short)(raw_wav[off + 4] | (raw_wav[off + 5] << 8)) : sl;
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
                    pcm_buf[i * 2] = sl; pcm_buf[i * 2 + 1] = sr;
                }

                apply_hq_dsp(pcm_buf, 1024);
                if (use_src) sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, pcm_buf);
                else sceAudioOutputPannedBlocking(ach, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, pcm_buf);
                total_smp += 1024;
                g_elapsed_sec = total_smp / rate;
            }
            if (ach >= 0) { if (use_src) sceAudioSRCChRelease(); else sceAudioChRelease(ach); }
        }
        else {
            g_bit_depth = 16;
            SceOff fsize = sceIoLseek(fd, 0, PSP_SEEK_END);
            u32 start_off = (t->audio_offset < (u32)fsize) ? t->audio_offset : 0;
            u32 stream_len = (u32)fsize - start_off;
            int br_kbps = 128;

            if (g_seek_abs_sec > 0) {
                g_seek_delta = g_seek_abs_sec;
                g_seek_abs_sec = -1;
            }

            while (g_playing && !g_exit) {
                u32 seek_byte = start_off;
                if (g_seek_delta != 0) {
                    int target_sec = g_elapsed_sec + g_seek_delta;
                    g_seek_delta = 0;
                    if (target_sec < 0) target_sec = 0;
                    g_elapsed_sec = target_sec;
                    u32 byte_off = (u32)(((u64)target_sec * br_kbps * 1000ULL) / 8ULL);
                    if (byte_off >= stream_len) break;
                    seek_byte = start_off + byte_off;
                }

                sceIoLseek(fd, seek_byte, PSP_SEEK_SET);
                SceMp3InitArg init;
                memset(&init, 0, sizeof(init));
                init.mp3StreamStart = seek_byte;
                init.mp3StreamEnd = (u32)fsize;
                init.mp3Buf = mp3_buf;
                init.mp3BufSize = sizeof(mp3_buf);
                init.pcmBuf = (SceUChar8 *)pcm_buf;
                init.pcmBufSize = sizeof(pcm_buf);

                int handle = sceMp3ReserveMp3Handle(&init);
                if (handle < 0) { g_playing = 0; break; }

                SceInt32 to_read = 0, src_pos = 0;
                unsigned char *dst = NULL;
                if (sceMp3GetInfoToAddStreamData(handle, &dst, &to_read, &src_pos) >= 0 && to_read > 0) {
                    sceIoLseek(fd, src_pos, PSP_SEEK_SET);
                    int r = sceIoRead(fd, dst, to_read);
                    if (r > 0) sceMp3NotifyAddStreamData(handle, r);
                }

                int reopen_for_seek = 0;
                if (sceMp3Init(handle) >= 0) {
                    int sr = sceMp3GetSamplingRate(handle);
                    int br = sceMp3GetBitRate(handle);
                    if (sr > 0) g_sample_rate = sr; g_bq_dirty = 1;
                    if (br > 0) br_kbps = br;
                    g_total_sec = (int)(((u64)stream_len * 8ULL) / (br_kbps * 1000ULL));

                    int use_src = !g_bitperfect;
                    int ach = use_src ? sceAudioSRCChReserve(1152, g_sample_rate, 2)
                                      : sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1152, PSP_AUDIO_FORMAT_STEREO);
                    int total_smp = g_elapsed_sec * g_sample_rate;
                    sceMp3SetLoopNum(handle, 0);

                    while (g_playing && !g_exit && ach >= 0) {
                        if (g_fade_dir < 0 && g_fade_vol == 0) { g_playing = 0; break; }
                        if (g_paused) { sceKernelDelayThread(20000); continue; }
                        if (g_seek_delta != 0) { reopen_for_seek = 1; break; }
                        if (g_ab_state == 2 && g_elapsed_sec >= g_ab_b && g_ab_b > g_ab_a) {
                            g_seek_delta = g_ab_a - g_elapsed_sec;
                            reopen_for_seek = 1; break;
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
                    if (ach >= 0) { if (use_src) sceAudioSRCChRelease(); else sceAudioChRelease(ach); }
                }
                sceMp3ReleaseMp3Handle(handle);
                if (!reopen_for_seek) break;
            }
        }
        sceIoClose(fd);
        if (g_playing && !g_exit && g_fade_dir == 0) {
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
    pspDebugScreenSetBackColor(0xFF140F0Cu);
    pspDebugScreenSetTextColor(0xFFF8FAFCu);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    int last_hp = sceHprmIsHeadphoneExist();
    g_fx_mode = last_hp ? 1 : 3;
    u32 prev_rmt = 0;
    int jog_cd = 0;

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
    char toast[68] = "WaveOS v4.0 Ultimate | [L+R] Ansicht | [SEL+START] Sleep";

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
        if (g_sleep_min > 0 && sceKernelGetSystemTimeWide() >= g_sleep_end_tick) {
            g_sleep_min = 0; g_fade_dir = -1;
            sceKernelDelayThread(800000);
            g_playing = 0;
            scePowerRequestSuspend();
        }

        if (!g_lcd_off) {
            pspDebugScreenSetXY(0, 0);
            int bat = scePowerGetBatteryLifePercent();
            int mhz = scePowerGetCpuClockFrequency();
            printf("====================================================================\n");
            printf("  WAVEOS v4.0 (MusicBee + Lyrics) | Akku:%d%% | %dMHz | Q:%d\n", bat, mhz, g_qcount);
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

            if (g_view_mode == 6) {
                printf("--------------------------------------------------------------------\n");
                for (int row = 9; row >= 0; --row) {
                    printf("  ");
                    for (int b = 0; b < 16; ++b) printf("%s", (g_bars[b] > row) ? "### " : "    ");
                    printf("\n");
                }
                int lrc_idx = -1;
                for (int i = 0; i < g_lrc_count; ++i) {
                    if (g_lrc[i].time_sec <= g_elapsed_sec) lrc_idx = i;
                }
                if (lrc_idx >= 0) {
                    printf("  >> %-62.62s\n", g_lrc[lrc_idx].text);
                    printf("     %-62.62s\n", (lrc_idx + 1 < g_lrc_count) ? g_lrc[lrc_idx + 1].text : "");
                    if (g_has_cover) draw_cover_vram(336, 56);
                } else {
                    printf("  [Keine .lrc-Lyrics - lege <Song>.lrc / cover.jpg in ms0:/MUSIC]\n");
                if (g_has_cover) draw_cover_vram(336, 56);
                    printf("  %s\n", toast);
                }
            } else {
                const char *ab_txt = (g_ab_state == 0) ? "AUS" : (g_ab_state == 1) ? "A gesetzt" : "A-B AKTIV";
                printf("  EQ:[%s] | %s | A-B:%s | Slp:%d\n",
                       g_bitperfect ? "BYPASS" : k_presets[g_eq_preset], k_fx_names[g_fx_mode], ab_txt, g_sleep_min);
                if (g_view_mode == 3 && g_m3u_count > 0)
                    printf("  Playlist (%d/%d): %-28.28s | Rep:%s\n", g_m3u_sel + 1, g_m3u_count, g_m3u_names[g_m3u_sel], rep_str[g_repeat]);
                else
                    printf("  Ansicht: %-26.26s | Rep:%s | Shuf:%s\n", k_views[g_view_mode], rep_str[g_repeat], g_shuffle ? "AN" : "AUS");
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
                        else if (g_view_mode == 2)
                            printf("%s%s %-22.22s - %-34.34s\n", (idx == g_sel) ? ">>" : "  ", it->fav ? "*" : " ", it->album, it->title);
                        else
                            printf("%s%s %-49.49s [%2dx]\n", (idx == g_sel) ? ">>" : "  ", it->fav ? "*" : " ", it->title, it->plays);
                    } else printf("                                                                    \n");
                }
                printf("--------------------------------------------------------------------\n");
                printf(" %s\n", toast);
            }
            printf(" [X]Play [O]Queue [[]Fav [/\\]EQ [L+R]View [SEL+ST]Sleep [SEL+/\\]KI\n");
        }

        int cur_hp = sceHprmIsHeadphoneExist();
        if (cur_hp != last_hp) {
            last_hp = cur_hp;
            g_bitperfect = 0;
            if (!cur_hp) {
                g_fx_mode = 3; /* Atmos 3D (PSP-Speaker) */
                if (g_playing && !g_paused) { g_paused = 1; write_now_playing("PAUSE"); }
                snprintf(toast, sizeof(toast), "Kopfhoerer abgezogen -> Auto-Pause & Atmos PSP-Speaker");
            } else {
                g_fx_mode = 1; /* Atmos HRTF (Kopfhoerer) */
                snprintf(toast, sizeof(toast), "Kopfhoerer erkannt -> Atmos HRTF (Kopfhoerer) aktiv");
            }
        }

        u32 rmt_cur = 0;
        if (sceHprmIsRemoteExist()) sceHprmPeekCurrentKey(&rmt_cur);
        u32 rmt_pr = rmt_cur & ~prev_rmt; prev_rmt = rmt_cur;
        if (rmt_pr & PSP_HPRM_PLAYPAUSE && g_vcount > 0) {
            if (g_playing) { g_paused = !g_paused; write_now_playing(g_paused ? "PAUSE" : "PLAY"); }
            else { g_cur = g_view_idx[g_sel]; g_playing = 1; g_paused = 0; write_now_playing("PLAY"); }
            snprintf(toast, sizeof(toast), "HP-Remote: %s", g_paused ? "Pause" : "Wiedergabe");
        }
        if ((rmt_pr & PSP_HPRM_FORWARD) && g_playing)  { g_seek_delta =  15; snprintf(toast, sizeof(toast), "HP-Remote: +15 Sek."); }
        if ((rmt_pr & PSP_HPRM_BACK) && g_playing)     { g_seek_delta = -15; snprintf(toast, sizeof(toast), "HP-Remote: -15 Sek."); }

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_NOTE) {
            g_bitperfect = 0;
            g_fx_mode = (g_fx_mode + 1) % 5;
            snprintf(toast, sizeof(toast), "[NOTE] 3D Spatial: %s", k_fx_names[g_fx_mode]);
        }
        if (jog_cd > 0) jog_cd--;
        if (!g_hold && g_playing && jog_cd == 0) {
            int dx = (int)pad.Lx - 128;
            if (dx > 45 || dx < -45) {
                int step = (abs(dx) > 105) ? 45 : (abs(dx) > 75) ? 20 : 5;
                g_seek_delta = (dx > 0) ? step : -step;
                jog_cd = 14;
                snprintf(toast, sizeof(toast), "Jog-Wheel: %+d Sek.", g_seek_delta);
            }
        }

        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_RTRIGGER)) {
            g_view_mode = (g_view_mode + 1) % 7;
            if (g_view_mode < 6) rebuild_view();
            pspDebugScreenClear();
            snprintf(toast, sizeof(toast), "Ansicht: %s", k_views[g_view_mode]);
        } else if ((pad.Buttons & PSP_CTRL_SELECT) && (pr & PSP_CTRL_TRIANGLE)) {
            send_track_to_ki();
            snprintf(toast, sizeof(toast), "Song an KI-Assistent gesendet! ([L+R+NOTE] oeffnen)");
        } else if ((pad.Buttons & PSP_CTRL_SELECT) && (pr & PSP_CTRL_CIRCLE)) {
            g_bitperfect = 0;
            g_fx_mode = (g_fx_mode + 1) % 5;
            snprintf(toast, sizeof(toast), "3D Spatial Audio: %s", k_fx_names[g_fx_mode]);
        } else if ((pad.Buttons & PSP_CTRL_SELECT) && (pr & PSP_CTRL_SQUARE)) {
            g_bitperfect = !g_bitperfect;
            snprintf(toast, sizeof(toast), "Audio-Pfad: %s", g_bitperfect ? "BIT-PERFECT DAC (Direct)" : "48kHz SRC + 64-Bit DSP + TPDF");
        } else if ((pad.Buttons & PSP_CTRL_SELECT) && (pr & PSP_CTRL_START)) {
            g_sleep_min = (g_sleep_min == 0) ? 15 : (g_sleep_min == 15) ? 30 : (g_sleep_min == 30) ? 60 : 0;
            if (g_sleep_min > 0) g_sleep_end_tick = sceKernelGetSystemTimeWide() + (u64)g_sleep_min * 60000000ULL;
            snprintf(toast, sizeof(toast), "Sleep-Timer: %d Min. (Soft-Fade-Out)", g_sleep_min);
        } else if ((pad.Buttons & PSP_CTRL_SELECT) && (pr & PSP_CTRL_RIGHT) && g_view_mode == 3 && g_m3u_count > 0) {
            g_m3u_sel = (g_m3u_sel + 1) % g_m3u_count;
            rebuild_view();
            snprintf(toast, sizeof(toast), "M3U-Playlist: %s", g_m3u_names[g_m3u_sel]);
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
            if (pr & PSP_CTRL_LEFT && g_playing && !(pad.Buttons & PSP_CTRL_SELECT))  { g_seek_delta = -15; snprintf(toast, sizeof(toast), "Spule -15 Sek."); }
            if (pr & PSP_CTRL_RIGHT && g_playing && !(pad.Buttons & PSP_CTRL_SELECT)) { g_seek_delta =  15; snprintf(toast, sizeof(toast), "Spule +15 Sek."); }
            if (pr & PSP_CTRL_CROSS && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                if (g_playing && g_cur == target) {
                    if (!g_paused) {
                        g_fade_dir = -1; sceKernelDelayThread(350000);
                        g_paused = 1; g_fade_dir = 0; g_fade_vol = 32768;
                    } else {
                        g_paused = 0;
                    }
                    write_now_playing(g_paused ? "PAUSE" : "PLAY");
                } else {
                    if (g_playing) { g_fade_dir = -1; sceKernelDelayThread(350000); }
                    g_cur = target; g_playing = 0; g_ab_state = 0;
                    sceKernelDelayThread(40000);
                    g_playing = 1; g_paused = 0;
                    write_now_playing("PLAY");
                }
                scePowerSetClockFrequency(133, 133, 66);
            }
            if (pr & PSP_CTRL_CIRCLE && !(pad.Buttons & PSP_CTRL_SELECT) && g_vcount > 0) {
                int target = g_view_idx[g_sel];
                enqueue_next(target);
                snprintf(toast, sizeof(toast), "Warteschlange (Platz %d): %.34s", g_qcount, g_tracks[target].title);
            }
            if (pr & PSP_CTRL_TRIANGLE && !(pad.Buttons & PSP_CTRL_SELECT)) {
                g_bitperfect = 0;
                g_eq_preset = (g_eq_preset + 1) % 5;
                for (int b = 0; b < 5; ++b) g_eq_bands[b] = k_preset_vals[g_eq_preset][b];
                g_bq_dirty = 1;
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
            if (pr & PSP_CTRL_START && g_playing && !(pad.Buttons & PSP_CTRL_SELECT)) {
                if (g_ab_state == 0) { g_ab_a = g_elapsed_sec; g_ab_state = 1; snprintf(toast, sizeof(toast), "A-B Loop: Punkt A gesetzt (%02d:%02d)", g_ab_a / 60, g_ab_a % 60); }
                else if (g_ab_state == 1) { g_ab_b = g_elapsed_sec; g_ab_state = 2; snprintf(toast, sizeof(toast), "A-B Loop AKTIV (%02d:%02d -> %02d:%02d)", g_ab_a / 60, g_ab_a % 60, g_ab_b / 60, g_ab_b % 60); }
                else { g_ab_state = 0; snprintf(toast, sizeof(toast), "A-B Loop beendet"); }
            }
        }
        sceDisplayWaitVblankStart();
    }

    if (g_playing) {
        g_fade_dir = -1; sceKernelDelayThread(400000);
        save_state_and_db();
    }
    g_playing = 0;
    write_now_playing("STOP");
    sceKernelDelayThread(60000);
    sceKernelExitGame();
    return 0;
}
