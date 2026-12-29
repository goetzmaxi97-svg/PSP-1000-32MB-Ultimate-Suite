#include "audio_synth.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <math.h>

static int g_audio_ch = -1;
static SceUID g_audio_thid = -1;
static volatile int g_running = 0;
static volatile int g_muted = 0;
static volatile int g_suite = 0;
static volatile int g_clash_env = 0;
static short __attribute__((aligned(64))) g_buf[2][1024][2];

void audio_synth_trigger_clash(void) {
    if (!g_muted) g_clash_env = 14000;
}

static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    unsigned int phase = 0;
    unsigned int rng = 0x12345678u;
    int buf_idx = 0;
    const unsigned int bass_fs[8] = { 110, 110, 131, 147, 110, 110, 165, 147 };
    const unsigned int bass_ts[8] = { 98,  110, 131, 147, 165, 147, 131, 110 };
    const unsigned int bass_pr[8] = { 82,  98,  123, 147, 165, 147, 123, 98  };

    while (g_running) {
        short (*out)[2] = g_buf[buf_idx];
        for (int i = 0; i != 1024; ++i) {
            if (g_muted) {
                out[i][0] = out[i][1] = 0;
                continue;
            }
            unsigned int step = (phase / 5512u) & 7u;
            unsigned int bfreq = (g_suite == 0) ? bass_fs[step] : ((g_suite == 1) ? bass_ts[step] : bass_pr[step]);
            int bass = (int)(((phase * bfreq) / 44100u) & 1u) ? 2600 : -2600;
            unsigned int afreq = bfreq * ((step & 1u) ? 3u : 4u);
            int arp = (int)(((phase * afreq) / 44100u) & 1u) ? 1400 : -1400;
            unsigned int beat_pos = phase % 11025u;
            int kick = (beat_pos < 1800u) ? (int)(sinf((float)beat_pos * 0.045f) * (float)(1800u - beat_pos) * 2.2f) : 0;

            int clash = 0;
            if (g_clash_env > 0) {
                rng = rng * 1664525u + 1013904223u;
                int noise = (int)((rng >> 16) & 0x7FFFu) - 16384;
                int ring = (int)(sinf((float)phase * 0.38f) * 8000.0f);
                clash = ((noise + ring) * g_clash_env) >> 14;
                g_clash_env -= 1;
            }
            int mix = bass + arp + kick + clash;
            if (mix > 28000) mix = 28000;
            if (mix < -28000) mix = -28000;
            out[i][0] = (short)mix;
            out[i][1] = (short)mix;
            phase++;
        }
        sceAudioOutputPannedBlocking(g_audio_ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, out);
        buf_idx ^= 1;
    }
    return 0;
}

void audio_synth_init(void) {
    g_audio_ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO);
    if (g_audio_ch >= 0) {
        g_running = 1;
        g_audio_thid = sceKernelCreateThread("3dmark_audio", audio_thread, 0x12, 0x4000, 0, NULL);
        if (g_audio_thid >= 0) sceKernelStartThread(g_audio_thid, 0, NULL);
    }
}

void audio_synth_term(void) {
    g_running = 0;
    if (g_audio_thid >= 0) { sceKernelWaitThreadEnd(g_audio_thid, NULL); sceKernelDeleteThread(g_audio_thid); g_audio_thid = -1; }
    if (g_audio_ch >= 0) { sceAudioChRelease(g_audio_ch); g_audio_ch = -1; }
}

void audio_synth_set_suite(int suite) { g_suite = suite; }
void audio_synth_toggle_mute(void) { g_muted = !g_muted; }
int  audio_synth_is_muted(void) { return g_muted; }
