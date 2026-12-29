#include "audio_synth.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <math.h>

#define AUDIO_SAMPLES 512

static volatile int g_audio_run  = 1;
static volatile int g_audio_mute = 0;
static volatile int g_audio_mode = 0;
static SceUID g_audio_thid       = -1;
static short __attribute__((aligned(64))) g_abuf[AUDIO_SAMPLES * 2];

static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, AUDIO_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
    if (ch < 0) return 0;

    float ph1 = 0.0f, ph2 = 0.0f, lfo = 0.0f, lp = 0.0f;
    while (g_audio_run) {
        if (g_audio_mute) {
            sceKernelDelayThread(100000); /* 0.0% CPU-Overhead bei Mute */
            continue;
        }
        float base = (g_audio_mode == 0) ? 55.0f : 110.0f;
        float dt = 1.0f / 44100.0f;
        for (int i = 0; i < AUDIO_SAMPLES; ++i) {
            lfo += 0.35f * dt;
            if (lfo > 6.283185f) lfo -= 6.283185f;
            float f1 = base + sinf(lfo) * (g_audio_mode == 0 ? 4.0f : 12.0f);
            float f2 = f1 * (g_audio_mode == 0 ? 1.498f : 1.5f);
            ph1 += f1 * dt; if (ph1 >= 1.0f) ph1 -= 1.0f;
            ph2 += f2 * dt; if (ph2 >= 1.0f) ph2 -= 1.0f;

            float saw = (ph1 * 2.0f - 1.0f) * 0.45f + sinf(ph2 * 6.283185f) * 0.45f;
            lp += 0.045f * (saw - lp);
            short s = (short)(lp * 5200.0f);
            g_abuf[i * 2 + 0] = s;
            g_abuf[i * 2 + 1] = (short)(lp * 4900.0f);
        }
        sceAudioOutputPannedBlocking(ch, 0x6000, 0x6000, g_abuf);
    }
    sceAudioChRelease(ch);
    return 0;
}

void audio_synth_init(void) {
    g_audio_run = 1;
    g_audio_thid = sceKernelCreateThread("3dmark_synth", audio_thread, 0x12, 0x1000, 0, NULL);
    if (g_audio_thid >= 0) sceKernelStartThread(g_audio_thid, 0, NULL);
}

void audio_synth_term(void) {
    g_audio_run = 0;
    if (g_audio_thid >= 0) {
        sceKernelWaitThreadEnd(g_audio_thid, NULL);
        g_audio_thid = -1;
    }
}

void audio_synth_set_mode(int mode) { g_audio_mode = mode; }
void audio_synth_toggle_mute(void)  { g_audio_mute ^= 1; }
int  audio_synth_is_muted(void)     { return g_audio_mute; }
