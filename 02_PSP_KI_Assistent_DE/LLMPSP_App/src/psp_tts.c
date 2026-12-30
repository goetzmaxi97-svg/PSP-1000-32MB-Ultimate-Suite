#include "psp_audio_drv.h"
#include "psp_settings.h"
#include "psp_tts.h"
#include <pspaudio.h>
#include <psppower.h>
#include <pspthreadman.h>
#include <pspiofilemgr.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define CHUNK_SAMPLES 1024

typedef struct __attribute__((packed)) {
    char word[24];
    unsigned int offset;
    unsigned int length;
} EdgeEntry;

static int audio_ch = -1;
static short pcm_buf[CHUNK_SAMPLES * 2];
static int buf_pos = 0;

static SceUID edge_fd[2] = { -1, -1 };
static unsigned int edge_count[2] = { 0, 0 };
static int edge_is_44k[2] = { 0, 0 };
static int voice_idx = 0;
static int last_spoken_hits = 0;
static int tts_rate = 160;

static void ensure_audio_ch(void) {
    if (audio_ch < 0) {
        audio_ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, CHUNK_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
    }
    if (audio_ch < 0) {
        for (int c = 0; c < 8; ++c) {
            audio_ch = sceAudioChReserve(c, CHUNK_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
            if (audio_ch >= 0) break;
        }
    }
}

static void push_pcm(short s) {
    if (audio_ch < 0) return;
    pcm_buf[buf_pos * 2]     = s;
    pcm_buf[buf_pos * 2 + 1] = s;
    buf_pos++;
    if (buf_pos >= CHUNK_SAMPLES) {
        scePowerTick(PSP_POWER_TICK_ALL);
        sceAudioOutputBlocking(audio_ch, PSP_AUDIO_VOLUME_MAX, pcm_buf);
        buf_pos = 0;
    }
}

static void flush_audio(void) {
    if (audio_ch < 0 || buf_pos == 0) return;
    while (buf_pos < CHUNK_SAMPLES) {
        pcm_buf[buf_pos * 2]     = 0;
        pcm_buf[buf_pos * 2 + 1] = 0;
        buf_pos++;
    }
    scePowerTick(PSP_POWER_TICK_ALL);
    sceAudioOutputBlocking(audio_ch, PSP_AUDIO_VOLUME_MAX, pcm_buf);
    buf_pos = 0;
}

static short soft_limit_sample(int x) {
    if (x > 26000) {
        int over = x - 26000;
        x = 26000 + (over >> 2);
        if (x > 32700) x = 32700;
    } else if (x < -26000) {
        int over = -26000 - x;
        x = -26000 - (over >> 2);
        if (x < -32700) x = -32700;
    }
    return (short)x;
}

static void play_pcm_hd(const short *samples, int count, int is_44k) {
    int gain_q8 = (cfg_audio_boost == 0) ? 256 : ((cfg_audio_boost == 1) ? 320 : 384);
    if (is_44k && tts_rate == 160) {
        /* 1:1 verlustfreie 44.100 Hz Hardware-Ausgabe ohne Resampling-Artefakte */
        for (int idx = 0; idx < count; ++idx) {
            int v = ((int)samples[idx] * gain_q8) >> 8;
            push_pcm(soft_limit_sample(v));
        }
        return;
    }
    int step_num = tts_rate;
    int step_den = is_44k ? 160 : 80;
    int pos_acc = 0;
    for (int idx = 0; idx < count; ++idx) {
        int v = ((int)samples[idx] * gain_q8) >> 8;
        short s = soft_limit_sample(v);
        pos_acc += step_den;
        while (pos_acc >= step_num) {
            push_pcm(s);
            pos_acc -= step_num;
        }
    }
}

static void play_22k_pcm_stream(const short *samples, int count) {
    static int prev = 0;
    int gain_q8 = (cfg_audio_boost == 0) ? 256 : ((cfg_audio_boost == 1) ? 372 : 512); /* 1.0x | 1.45x (+3dB) | 2.0x (+6dB) */
    for (int i = 0; i < count; i++) {
        int cur = ((int)samples[i] * gain_q8) >> 8;
        int mid = (prev + cur) >> 1;
        prev = cur;
        push_pcm(soft_limit_sample(mid));
        push_pcm(soft_limit_sample(cur));
    }
}

void psp_tts_beep(int freq_hz, int duration_ms) {
    ensure_audio_ch();
    if (audio_ch < 0) return;
    int total = (44100 * duration_ms) / 1000;
    float ph = 0.0f;
    for (int i = 0; i < total; i++) {
        ph += (6.283185f * (float)freq_hz) / 44100.0f;
        if (ph > 6.283185f) ph -= 6.283185f;
        push_pcm((short)(sinf(ph) * 16000.0f));
    }
    flush_audio();
}

static void load_one_bank(int slot, const char *filename) {
    if (edge_fd[slot] >= 0) return;
    const char *dirs[3] = {
        ".",
        "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE",
        "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE"
    };
    char path[160];
    for (int i = 0; i < 3; ++i) {
        if (i == 0) snprintf(path, sizeof(path), "%s", filename);
        else snprintf(path, sizeof(path), "%s/%s", dirs[i], filename);

        SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
        if (fd >= 0) {
            char magic[4];
            unsigned int cnt = 0;
            if (sceIoRead(fd, magic, 4) == 4 &&
                (memcmp(magic, "EDG1", 4) == 0 || memcmp(magic, "EDG2", 4) == 0) &&
                sceIoRead(fd, &cnt, 4) == 4 && cnt > 0 && cnt <= 50000) {
                edge_fd[slot] = fd;
                edge_count[slot] = cnt;
                edge_is_44k[slot] = (memcmp(magic, "EDG2", 4) == 0) ? 1 : 0;
                return;
            }
            sceIoClose(fd);
        }
    }
}

static void init_edge_banks(void) {
    int inactive = 1 - voice_idx;
    if (edge_fd[inactive] >= 0) { sceIoClose(edge_fd[inactive]); edge_fd[inactive] = -1; edge_count[inactive] = 0; }
    load_one_bank(voice_idx, voice_idx == 0 ? "voice_edge.bin" : "voice_edge_m.bin");
}

static int g_prosody_rate = 160;

static int is_short_func_word(const char *w) {
    static const char *FW[] = {
        "ich","du","er","sie","es","wir","ihr","bin","bist","ist","sind","hat","haben",
        "der","die","das","den","dem","des","ein","eine","einen","einem","einer",
        "und","oder","aber","auch","noch","nur","schon","sehr","so","wie","was","wer",
        "in","im","an","am","auf","aus","bei","mit","nach","von","vom","zu","zum","zur","fuer"
    };
    for (size_t i = 0; i < sizeof(FW)/sizeof(FW[0]); ++i)
        if (strcmp(w, FW[i]) == 0) return 1;
    return 0;
}

static int play_edge_token(int slot, const char *tok) {
    if (edge_fd[slot] < 0 || edge_count[slot] == 0) return 0;
    int lo = 0, hi = (int)edge_count[slot] - 1;
    EdgeEntry ent;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        sceIoLseek(edge_fd[slot], 8 + (SceOff)mid * sizeof(EdgeEntry), PSP_SEEK_SET);
        if (sceIoRead(edge_fd[slot], &ent, sizeof(EdgeEntry)) != sizeof(EdgeEntry)) break;
        ent.word[23] = '\0';
        int cmp = strcmp(tok, ent.word);
        if (cmp == 0) {
            unsigned int rem = ent.length;
            if (rem < 64 || rem > 400000) return 1;
            if (sceIoLseek(edge_fd[slot], ent.offset, PSP_SEEK_SET) < 0) return 0;
            static short tmp[512];
            unsigned int total_bytes = rem;
            while (rem > 0) {
                unsigned int to_read = rem > sizeof(tmp) ? sizeof(tmp) : rem;
                int r = sceIoRead(edge_fd[slot], tmp, to_read);
                if (r <= 1) break;
                int ns = r / 2;
                /* Sanftes 4ms Fade-In am Wortanfang gegen Knacken */
                if (rem == total_bytes) {
                    int fade = ns < 90 ? ns : 90;
                    for (int k = 0; k < fade; ++k) tmp[k] = (short)((tmp[k] * k) / fade);
                }
                /* Sanftes 4ms Fade-Out am Wortende fuer weiche Uebergaenge */
                if (rem <= (unsigned int)r) {
                    int fade = ns < 90 ? ns : 90;
                    for (int k = 0; k < fade; ++k) {
                        int idx = ns - 1 - k;
                        tmp[idx] = (short)((tmp[idx] * k) / fade);
                    }
                }
                int saved_rate = tts_rate;
                tts_rate = is_short_func_word(tok) ? (g_prosody_rate - 9) : g_prosody_rate;
                play_pcm_hd(tmp, ns, edge_is_44k[slot]);
                tts_rate = saved_rate;
                rem -= (unsigned int)r;
            }
            /* fluessiger Wortuebergang ohne Pause */
            return 1;
        }
        if (cmp < 0) hi = mid - 1;
        else lo = mid + 1;
    }
    return 0;
}

static void normalize_de_ascii(const char *in, char *out, size_t max_len) {
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 4 < max_len; ++i) {
        unsigned char c = (unsigned char)in[i];
        unsigned char n = (unsigned char)in[i + 1];
        if (c == 0xC3 && n) {
            if (n == 0xA4 || n == 0x84) { out[o++] = 'a'; out[o++] = 'e'; i++; continue; }
            if (n == 0xB6 || n == 0x96) { out[o++] = 'o'; out[o++] = 'e'; i++; continue; }
            if (n == 0xBC || n == 0x9C) { out[o++] = 'u'; out[o++] = 'e'; i++; continue; }
            if (n == 0x9F)              { out[o++] = 's'; out[o++] = 's'; i++; continue; }
        }
        out[o++] = (char)c;
    }
    out[o] = '\0';
}

void psp_tts_init(void) {
    ensure_audio_ch();
    init_edge_banks();
    psp_tts_beep(520, 80);
    psp_tts_beep(780, 100);
}

static const char *tens_word_de(int tens) {
    switch (tens) {
        case 20: return "zwanzig";
        case 30: return "dreissig";
        case 40: return "vierzig";
        case 50: return "fuenfzig";
        case 60: return "sechzig";
        case 70: return "siebzig";
        case 80: return "achtzig";
        case 90: return "neunzig";
        default: return NULL;
    }
}

static int play_edge_with_stem(int vidx, const char *tok) {
    if (play_edge_token(vidx, tok)) return 1;
    size_t len = strlen(tok);
    if (len < 5) return 0;
    char stem[24];
    snprintf(stem, sizeof(stem), "%s", tok);
    const char *suf[] = { "ern", "em", "en", "er", "es", "e", "s", "n" };
    for (int i = 0; i < 8; ++i) {
        size_t sl = strlen(suf[i]);
        if (len > sl + 3 && strcmp(stem + len - sl, suf[i]) == 0) {
            stem[len - sl] = '\0';
            if (play_edge_token(vidx, stem)) return 1;
            snprintf(stem, sizeof(stem), "%s", tok);
        }
    }
    return 0;
}

static int speak_number_de(int vidx, int n, int is_ein_uhr, int after_uhr) {
    (void)after_uhr;
    static const char *W0_19[20] = {
        "null", "eins", "zwei", "drei", "vier", "fuenf", "sechs", "sieben", "acht", "neun",
        "zehn", "elf", "zwoelf", "dreizehn", "vierzehn", "fuenfzehn", "sechzehn", "siebzehn", "achtzehn", "neunzehn"
    };
    if (n < 0 || n > 99) {
        char b[16];
        snprintf(b, sizeof(b), "%d", n);
        return play_edge_token(vidx, b);
    }
    if (n == 1 && is_ein_uhr) {
        if (play_edge_token(vidx, "ein")) return 1;
        return play_edge_token(vidx, "eins");
    }
    if (n < 20) {
        if (play_edge_token(vidx, W0_19[n])) return 1;
        char b[8]; snprintf(b, sizeof(b), "%d", n);
        return play_edge_token(vidx, b);
    }
    int ones = n % 10;
    int tens = (n / 10) * 10;
    const char *tw = tens_word_de(tens);
    int hits = 0;
    if (ones == 0) {
        if (tw && play_edge_token(vidx, tw)) return 1;
    } else {
        const char *ow = (ones == 1) ? "ein" : W0_19[ones];
        if (play_edge_token(vidx, ow)) hits++;
        if (play_edge_token(vidx, "und")) hits++;
        if (tw && play_edge_token(vidx, tw)) hits++;
        if (hits > 0) return hits;
    }
    char b[8]; snprintf(b, sizeof(b), "%d", n);
    return play_edge_token(vidx, b);
}

void psp_tts_speak(const char *raw_text) {
    last_spoken_hits = 0;
    if (!raw_text || !raw_text[0]) return;
    ensure_audio_ch();
    if (audio_ch < 0) return;
    init_edge_banks();

    static char norm[1024];
    normalize_de_ascii(raw_text, norm, sizeof(norm));

    static char clean_norm[1400];
    size_t co = 0;
    for (size_t k = 0; norm[k] && co + 14 < sizeof(clean_norm); ++k) {
        if (k >= 1 && isdigit((unsigned char)norm[k-1]) && isalpha((unsigned char)norm[k])) {
            clean_norm[co++] = ' ';
        }
        if (norm[k] == '%') { memcpy(clean_norm + co, " prozent ", 9); co += 9; continue; }
        if (norm[k] == '=') { memcpy(clean_norm + co, " gleich ", 8); co += 8; continue; }
        if (norm[k] == '+') { memcpy(clean_norm + co, " und ", 5); co += 5; continue; }
        if (norm[k] == '*' && k >= 1 && isdigit((unsigned char)norm[k-1])) { memcpy(clean_norm + co, " mal ", 5); co += 5; continue; }
        if (norm[k] == '(' || norm[k] == ')') { clean_norm[co++] = ','; clean_norm[co++] = ' '; continue; }
        if (norm[k] == '.' && k >= 1 && isdigit((unsigned char)norm[k-1]) && isdigit((unsigned char)norm[k+1])) {
            continue; /* Tausenderpunkt in 12.742 ueberspringen */
        }
        if (norm[k] == ':' && k >= 1 && isdigit((unsigned char)norm[k-1]) && isdigit((unsigned char)norm[k+1])) {
            memcpy(clean_norm + co, " uhr ", 5); co += 5; continue;
        }
        if (norm[k] == '-' && k >= 1 && isdigit((unsigned char)norm[k-1]) && isdigit((unsigned char)norm[k+1])) {
            memcpy(clean_norm + co, " bis ", 5); co += 5; continue;
        }
        if (norm[k] == ',' && k >= 1 && isdigit((unsigned char)norm[k-1]) && isdigit((unsigned char)norm[k+1])) {
            memcpy(clean_norm + co, " komma ", 7); co += 7; continue;
        }
        if (norm[k] == '0' && isdigit((unsigned char)norm[k+1]) && (k == 0 || !isdigit((unsigned char)norm[k-1]))) {
            continue;
        }
        clean_norm[co++] = norm[k];
    }
    clean_norm[co] = '\0';

    /* Falls es eine Uhrzeit-Ansage ist ("Es ist 6 Uhr 38 am ..."), alles ab " am " abschneiden! */
    char low_chk[64];
    for (int i = 0; i < 63 && clean_norm[i]; ++i) { low_chk[i] = (char)tolower((unsigned char)clean_norm[i]); low_chk[i+1] = '\0'; }
    if (strstr(low_chk, "es ist ") && strstr(low_chk, " uhr")) {
        char *am_pos = strstr(clean_norm, " am ");
        if (!am_pos) am_pos = strstr(clean_norm, " AM ");
        if (am_pos) *am_pos = '\0';
    }

    char tok[24];
    size_t ti = 0;
    for (size_t i = 0; ; i++) {
        unsigned char c = (unsigned char)clean_norm[i];
        if (isalnum(c)) {
            if (ti + 1 < sizeof(tok)) tok[ti++] = (char)tolower(c);
        } else {
            if (ti > 0) {
                tok[ti] = '\0';
                int all_dig = 1;
                for (size_t d = 0; tok[d]; ++d) if (!isdigit((unsigned char)tok[d])) all_dig = 0;
                if (all_dig && ti <= 5) {
                    int val = atoi(tok);
                    int is_ein = (val == 1 && strncmp(clean_norm + i, " uhr", 4) == 0);
                    int after_uhr = (i >= ti + 5 && strncmp(clean_norm + i - ti - 5, " uhr ", 5) == 0);
                    last_spoken_hits += speak_number_de(voice_idx, val, is_ein, after_uhr);
                } else {
                    if (strcmp(tok, "v") == 0) { if (play_edge_token(voice_idx, "volt")) last_spoken_hits++; } else if (strcmp(tok, "ghz") == 0) { if (play_edge_token(voice_idx, "gigahertz") || play_edge_token(voice_idx, "hertz")) last_spoken_hits++; }
                else if (strcmp(tok, "mhz") == 0) { if (play_edge_token(voice_idx, "megahertz") || play_edge_token(voice_idx, "hertz")) last_spoken_hits++; }
                else if (strcmp(tok, "hz") == 0) { if (play_edge_token(voice_idx, "hertz")) last_spoken_hits++; }
                else if (strcmp(tok, "mv") == 0) { if (play_edge_token(voice_idx, "millivolt") || play_edge_token(voice_idx, "volt")) last_spoken_hits++; }
                else if (strcmp(tok, "ma") == 0) { if (play_edge_token(voice_idx, "milliampere") || play_edge_token(voice_idx, "ampere")) last_spoken_hits++; }
                else if (strcmp(tok, "mw") == 0) { if (play_edge_token(voice_idx, "milliwatt") || play_edge_token(voice_idx, "watt")) last_spoken_hits++; }
                else if (strcmp(tok, "kw") == 0) { if (play_edge_token(voice_idx, "kilowatt") || play_edge_token(voice_idx, "watt")) last_spoken_hits++; }
                else if (strcmp(tok, "khz") == 0) { if (play_edge_token(voice_idx, "kilohertz") || play_edge_token(voice_idx, "hertz")) last_spoken_hits++; }
                else if (strcmp(tok, "km") == 0) { if (play_edge_token(voice_idx, "kilometer") || play_edge_token(voice_idx, "km")) last_spoken_hits++; }
                else if (strcmp(tok, "kb") == 0) { if (play_edge_token(voice_idx, "kilobyte") || play_edge_token(voice_idx, "kb")) last_spoken_hits++; }
                else if (strcmp(tok, "mb") == 0) { if (play_edge_token(voice_idx, "megabyte") || play_edge_token(voice_idx, "mb")) last_spoken_hits++; }
                else if (strcmp(tok, "gb") == 0) { if (play_edge_token(voice_idx, "gigabyte") || play_edge_token(voice_idx, "gb")) last_spoken_hits++; }
                else if (strcmp(tok, "tb") == 0) { if (play_edge_token(voice_idx, "terabyte") || play_edge_token(voice_idx, "tb")) last_spoken_hits++; }
                else if (strcmp(tok, "db") == 0 || strcmp(tok, "dbi") == 0 || strcmp(tok, "dbm") == 0) { if (play_edge_token(voice_idx, "dezibel")) last_spoken_hits++; }
                else if (strcmp(tok, "fps") == 0) { if (play_edge_token(voice_idx, "bilder") && play_edge_token(voice_idx, "pro") && play_edge_token(voice_idx, "sekunde")) last_spoken_hits += 3; }
                else if (strcmp(tok, "cpu") == 0) { if (play_edge_token(voice_idx, "prozessor") || play_edge_token(voice_idx, "cpu")) last_spoken_hits++; }
                else if (strcmp(tok, "ram") == 0) { if (play_edge_token(voice_idx, "arbeitsspeicher") || play_edge_token(voice_idx, "ram")) last_spoken_hits++; }
                else if (strcmp(tok, "ca") == 0) { if (play_edge_token(voice_idx, "circa")) last_spoken_hits++; }
                else if (strcmp(tok, "bzw") == 0) { if (play_edge_token(voice_idx, "beziehungsweise")) last_spoken_hits++; }
                else if (play_edge_with_stem(voice_idx, tok)) last_spoken_hits++;
                }
                ti = 0;
            }
            if (c == '?') { g_prosody_rate = tts_rate - 8; for (int p = 0; p < 9500; p++) push_pcm(0); g_prosody_rate = tts_rate; }
            else if (c == '.' || c == '!') { g_prosody_rate = tts_rate + 7; for (int p = 0; p < 11500; p++) push_pcm(0); g_prosody_rate = tts_rate; }
            else if (c == ',') { for (int p = 0; p < 4800; p++) push_pcm(0); }
            if (c == '\0') break;
        }
    }
    flush_audio();
}

int psp_tts_get_last_hits(void) { return last_spoken_hits; }

void psp_tts_get_diag(int *ch_out, int *words_out) {
    if (ch_out) *ch_out = audio_ch;
    if (words_out) *words_out = (int)edge_count[voice_idx];
}

float psp_tts_change_speed(float delta) {
    tts_rate += (int)(delta * 100.0f);
    if (tts_rate < 100) tts_rate = 100;
    if (tts_rate > 280) tts_rate = 280;
    return (float)tts_rate / 160.0f;
}

int psp_tts_toggle_voice(void) {
    voice_idx = (voice_idx + 1) % 2;
    init_edge_banks();
    return voice_idx;
}

void psp_tts_shutdown(void) {
    for (int s = 0; s < 2; s++) {
        if (edge_fd[s] >= 0) { sceIoClose(edge_fd[s]); edge_fd[s] = -1; edge_count[s] = 0; }
    }
    if (audio_ch >= 0) { sceAudioChRelease(audio_ch); audio_ch = -1; }
}
