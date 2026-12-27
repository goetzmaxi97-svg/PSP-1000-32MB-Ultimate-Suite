#include <pspkernel.h>
#include <pspaudio.h>
#include <string.h>
#include "sound.h"

#define SAMPLE_RATE 44100
#define SAMPLES_PER_BUF 1024

static int audio_ch = -1;
static SceUID sound_thid = -1;
static volatile int sound_running = 0;
static volatile SoundEffect pending_sfx = SFX_NONE;
static int muted = 0;

static void play_dual_tone_internal(int f1_hz, int f2_hz, int duration_ms, short amplitude) {
    if (audio_ch < 0 || muted || f1_hz <= 0 || !sound_running) {
        sceKernelDelayThread(duration_ms * 1000);
        return;
    }

    static short audio_buf[SAMPLES_PER_BUF * 2] __attribute__((aligned(64)));

    int total_samples = (SAMPLE_RATE * duration_ms) / 1000;
    int period1 = SAMPLE_RATE / f1_hz;
    if (period1 < 2) period1 = 2;

    int period2 = (f2_hz > 0) ? (SAMPLE_RATE / f2_hz) : 0;
    if (f2_hz > 0 && period2 < 2) period2 = 2;

    int phase1 = 0;
    int phase2 = 0;
    int samples_written = 0;

    while (samples_written < total_samples && sound_running) {
        int chunk = total_samples - samples_written;
        if (chunk > SAMPLES_PER_BUF) chunk = SAMPLES_PER_BUF;

        for (int i = 0; i < chunk; i++) {
            int s1 = (phase1 < (period1 / 2)) ? amplitude : -amplitude;
            if (period2 > 0) {
                int s2 = (phase2 < (period2 / 2)) ? amplitude : -amplitude;
                s1 = (s1 + s2) / 2;
            }

            audio_buf[i * 2]     = (short)s1;
            audio_buf[i * 2 + 1] = (short)s1;

            phase1++;
            if (phase1 >= period1) phase1 = 0;

            if (period2 > 0) {
                phase2++;
                if (phase2 >= period2) phase2 = 0;
            }
        }

        for (int i = chunk; i < SAMPLES_PER_BUF; i++) {
            audio_buf[i * 2]     = 0;
            audio_buf[i * 2 + 1] = 0;
        }

        sceAudioOutputBlocking(audio_ch, PSP_AUDIO_VOLUME_MAX, audio_buf);
        samples_written += chunk;
    }
}

static int sound_thread_func(SceSize args, void *argp) {
    while (sound_running) {
        SoundEffect sfx = pending_sfx;
        if (sfx != SFX_NONE) {
            pending_sfx = SFX_NONE;

            switch (sfx) {
                case SFX_CLICK:
                    play_dual_tone_internal(1200, 0, 18, 4500);
                    break;
                case SFX_SELECT:
                    play_dual_tone_internal(900, 0, 35, 5500);
                    play_dual_tone_internal(1450, 0, 55, 5500);
                    break;
                case SFX_IR_CHIRP:
                    for (int f = 1600; f <= 2600; f += 250) {
                        play_dual_tone_internal(f, 0, 16, 5000);
                    }
                    break;
                case SFX_LEVELUP:
                    play_dual_tone_internal(523, 0, 80, 6500);
                    play_dual_tone_internal(659, 0, 80, 6500);
                    play_dual_tone_internal(784, 0, 80, 6500);
                    play_dual_tone_internal(1046, 0, 180, 7000);
                    break;
                case SFX_ERROR:
                    play_dual_tone_internal(220, 0, 90, 6500);
                    sceKernelDelayThread(40000);
                    play_dual_tone_internal(160, 0, 140, 6500);
                    break;
                default:
                    break;
            }
        }
        sceKernelDelayThread(10000);
    }
    return 0;
}

void sound_init(void) {
    if (audio_ch >= 0) return;

    audio_ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, SAMPLES_PER_BUF, PSP_AUDIO_FORMAT_STEREO);
    if (audio_ch >= 0) {
        sound_running = 1;
        sound_thid = sceKernelCreateThread("flipper_sfx", sound_thread_func, 0x18, 0x4000, 0, 0);
        if (sound_thid >= 0) {
            sceKernelStartThread(sound_thid, 0, 0);
        }
    }
}

void sound_shutdown(void) {
    sound_running = 0;
    pending_sfx = SFX_NONE;
    if (sound_thid >= 0) {
        sceKernelWaitThreadEnd(sound_thid, NULL);
        sceKernelDeleteThread(sound_thid);
        sound_thid = -1;
    }
    if (audio_ch >= 0) {
        sceAudioChRelease(audio_ch);
        audio_ch = -1;
    }
}

void sound_play(SoundEffect sfx) {
    if (!muted && sound_running) {
        pending_sfx = sfx;
    }
}

void sound_play_tone(int freq_hz, int duration_ms) {
    play_dual_tone_internal(freq_hz, 0, duration_ms, 7000);
}

void sound_play_dtmf(int f1_hz, int f2_hz, int duration_ms) {
    play_dual_tone_internal(f1_hz, f2_hz, duration_ms, 7000);
}

void sound_toggle_mute(void) {
    muted = !muted;
    if (!muted) {
        sound_play(SFX_CLICK);
    }
}

int sound_is_muted(void) {
    return muted;
}
