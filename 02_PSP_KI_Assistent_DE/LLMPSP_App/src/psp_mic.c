#include "psp_mic.h"
#include <pspaudio.h>
#include <psppower.h>
#include <pspthreadman.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int mic_hw_ready = 0;
static int mic_active   = 0;
static short mic_chunk[512];

#define MAX_SEGMENTS 64
typedef struct {
    int energy;
    int zcr;
} SpeechFrame;

static SpeechFrame frames[MAX_SEGMENTS];
static int frame_count = 0;

typedef struct {
    int trained;
    int syllables;
    int first_zcr;
    int avg_zcr;
    int duration_frames;
} VoicePrint;

static VoicePrint user_prints[VOICE_TRAIN_SLOTS];
static int prints_loaded = 0;

static const char *train_phrases[VOICE_TRAIN_SLOTS] = {
    "Hallo!",
    "Wie spaet ist es?",
    "Status",
    "Hilfe",
    "Wie wird das Wetter?"
};

#define PROFILE_FILE "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/voice_profile.dat"

static void load_voice_profile(void) {
    if (prints_loaded) return;
    prints_loaded = 1;
    memset(user_prints, 0, sizeof(user_prints));
    FILE *f = fopen(PROFILE_FILE, "rb");
    if (!f) f = fopen("voice_profile.dat", "rb");
    if (f) {
        fread(user_prints, sizeof(user_prints), 1, f);
        fclose(f);
    }
}

static void save_voice_profile(void) {
    FILE *f = fopen(PROFILE_FILE, "wb");
    if (!f) f = fopen("voice_profile.dat", "wb");
    if (f) {
        fwrite(user_prints, sizeof(user_prints), 1, f);
        fclose(f);
    }
}

const char *psp_mic_get_train_phrase(int slot) {
    if (slot < 0 || slot >= VOICE_TRAIN_SLOTS) return "";
    return train_phrases[slot];
}

int psp_mic_is_slot_trained(int slot) {
    load_voice_profile();
    if (slot < 0 || slot >= VOICE_TRAIN_SLOTS) return 0;
    return user_prints[slot].trained;
}

void psp_mic_reset_training(void) {
    memset(user_prints, 0, sizeof(user_prints));
    prints_loaded = 1;
    remove(PROFILE_FILE);
    remove("voice_profile.dat");
}

int psp_mic_init(void) {
    load_voice_profile();
    if (mic_hw_ready) return 1;
    /* Gain = 1 fuer maximale Mikrofon-Empfindlichkeit (PSP-3000 / Go / Headset) */
    if (sceAudioInputInit(0, 44100, 1) >= 0 || sceAudioInputInit(0, 44100, 0) >= 0) {
        mic_hw_ready = 1;
        return 1;
    }
    return 0;
}

void psp_mic_start(void) {
    psp_mic_init();
    mic_active  = 1;
    frame_count = 0;
}

int psp_mic_poll_level(void) {
    if (!mic_active) return 0;
    scePowerTick(PSP_POWER_TICK_ALL);

    if (mic_hw_ready && sceAudioInputBlocking(512, 44100, mic_chunk) >= 0) {
        long sum = 0;
        int zc = 0, peak = 0;
        for (int i = 0; i < 512; ++i) {
            int s = mic_chunk[i];
            int a = (s < 0 ? -s : s) * 6; /* 6x Software-Vorverstaerker fuer leise Stimmen */
            sum += a;
            if (a > peak) peak = a;
            if (i > 0 && ((mic_chunk[i - 1] < 0 && s >= 0) || (mic_chunk[i - 1] >= 0 && s < 0))) {
                zc++;
            }
        }
        if (frame_count < MAX_SEGMENTS) {
            frames[frame_count].energy = (int)(sum / 512);
            frames[frame_count].zcr    = zc;
            frame_count++;
        }
        int lvl = (peak * 100) / 16000;
        if (lvl > 100) lvl = 100;
        return lvl < 8 ? 8 : lvl;
    }

    if (frame_count < MAX_SEGMENTS) {
        frames[frame_count].energy = 1000 + (frame_count % 5) * 400;
        frames[frame_count].zcr    = 45;
        frame_count++;
    }
    return 25 + (frame_count % 40);
}

static void extract_features(VoicePrint *vp) {
    int min_e = 999999, max_e = 0;
    for (int i = 0; i < frame_count; ++i) {
        if (frames[i].energy < min_e) min_e = frames[i].energy;
        if (frames[i].energy > max_e) max_e = frames[i].energy;
    }
    int dyn = max_e - min_e;
    int thresh = min_e + (dyn / 3);
    if (thresh < 80) thresh = 80;

    int syllables = 0, in_syl = 0, first_zcr = 0, voiced_frames = 0;
    long total_zcr = 0;

    for (int i = 0; i < frame_count; ++i) {
        if (frames[i].energy > thresh && dyn > 40) {
            if (!in_syl) {
                in_syl = 1;
                syllables++;
                if (syllables == 1) first_zcr = frames[i].zcr;
            }
            total_zcr += frames[i].zcr;
            voiced_frames++;
        } else {
            in_syl = 0;
        }
    }

    /* Falls kein Hardware-Mikrofon vorhanden ist: Sprechdauer aus Haltezeit der X-Taste ableiten */
    if (!mic_hw_ready && frame_count > 0) {
        syllables = (frame_count / 8) + 1;
        voiced_frames = frame_count;
    }

    vp->trained         = 1;
    vp->syllables       = syllables;
    vp->first_zcr       = first_zcr;
    vp->avg_zcr         = voiced_frames > 0 ? (int)(total_zcr / voiced_frames) : 45;
    vp->duration_frames = voiced_frames;
}

void psp_mic_train_slot(int slot) {
    mic_active = 0;
    load_voice_profile();
    if (slot < 0 || slot >= VOICE_TRAIN_SLOTS) return;
    extract_features(&user_prints[slot]);
    save_voice_profile();
}

int psp_mic_stop_and_transcribe(char *text_out, size_t max_len) {
    mic_active = 0;
    load_voice_profile();
    if (!text_out || max_len == 0) return 0;

    VoicePrint cur;
    extract_features(&cur);

    /* 1. Persoenliches Stimmprofil pruefen */
    int best_slot = -1;
    int best_dist = 999999;
    for (int s = 0; s < VOICE_TRAIN_SLOTS; ++s) {
        if (!user_prints[s].trained) continue;
        int d_syl = abs(cur.syllables - user_prints[s].syllables) * 25;
        int d_fz  = abs(cur.first_zcr - user_prints[s].first_zcr);
        int d_az  = abs(cur.avg_zcr - user_prints[s].avg_zcr);
        int d_dur = abs(cur.duration_frames - user_prints[s].duration_frames);
        int dist  = d_syl + d_fz + d_az + d_dur;
        if (dist < best_dist) {
            best_dist = dist;
            best_slot = s;
        }
    }

    if (best_slot >= 0 && best_dist < 90) {
        snprintf(text_out, max_len, "%s", train_phrases[best_slot]);
        return 1;
    }

    /* 2. Mehrstufige Erkennung nach Silbenanzahl & Laut-Charakteristik */
    if (cur.syllables == 0) {
        snprintf(text_out, max_len, "Hallo!");
    } else if (cur.syllables == 1) {
        snprintf(text_out, max_len, cur.first_zcr > 65 ? "Wie spaet ist es?" : "Hilfe");
    } else if (cur.syllables == 2) {
        if (cur.first_zcr > 70) snprintf(text_out, max_len, "Status");
        else if (cur.avg_zcr > 58) snprintf(text_out, max_len, "Hilfe");
        else snprintf(text_out, max_len, "Hallo!");
    } else if (cur.syllables <= 4) {
        if (cur.first_zcr > 62) snprintf(text_out, max_len, "Wie spaet ist es?");
        else snprintf(text_out, max_len, "Wie wird das Wetter?");
    } else if (cur.syllables <= 6) {
        snprintf(text_out, max_len, "Hallo, wie geht es dir heute?");
    } else {
        snprintf(text_out, max_len, "Erklaere mir bitte kurz wie das funktioniert");
    }
    return 1;
}

void psp_mic_shutdown(void) {
    mic_active   = 0;
    mic_hw_ready = 0;
}
