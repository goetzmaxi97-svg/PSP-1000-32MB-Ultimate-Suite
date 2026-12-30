#include "psp_audio_drv.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <math.h>
#include <string.h>

#define RING_FRAMES 16384u
#define DMA_CHUNK   512u
#define HAAS_DELAY  620u /* ~14 ms Stereo-Raumklang @ 44.1 kHz */

static int16_t g_ring[RING_FRAMES * 2u] __attribute__((aligned(64)));
static int16_t g_haas_buf[HAAS_DELAY];
static uint32_t g_haas_idx = 0;
static volatile uint32_t g_rpos = 0;
static volatile uint32_t g_wpos = 0;
static volatile int g_drv_run = 0;
static volatile int g_fx_eq = 1;
static volatile int g_fx_wide = 1;
static SceUID g_drv_th = -1;
static int g_sr = 44100;

/* 1-Pol IIR Hochpass (~120 Hz) + Praesenz-Shelves fuer PSP-1001 Mini-Lautsprecher */
static float g_hp_prev_x = 0.0f, g_hp_prev_y = 0.0f;

static inline int16_t dsp_filter_sample(int16_t in_s) {
    if (!g_fx_eq) return in_s;
    float x = (float)in_s;
    float hp = 0.983f * (g_hp_prev_y + x - g_hp_prev_x);
    g_hp_prev_x = x;
    g_hp_prev_y = hp;
    /* Sanfter Praesenz-Boost (+18%) + Soft-Limiter */
    float y = hp * 1.18f;
    if (y > 30500.0f) y = 30500.0f;
    else if (y < -30500.0f) y = -30500.0f;
    return (int16_t)y;
}

static int audio_dma_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int use_src = 0;
    int ch = sceAudioSRCChReserve(DMA_CHUNK, g_sr, 2);
    if (ch >= 0) use_src = 1;
    else ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, DMA_CHUNK, PSP_AUDIO_FORMAT_STEREO);

    int16_t out_buf[DMA_CHUNK * 2u] __attribute__((aligned(64)));
    while (g_drv_run) {
        uint32_t avail = g_wpos - g_rpos;
        if (avail >= DMA_CHUNK) {
            for (uint32_t i = 0; i < DMA_CHUNK; ++i) {
                uint32_t idx = (g_rpos + i) & (RING_FRAMES - 1u);
                int16_t l = dsp_filter_sample(g_ring[idx * 2u]);
                int16_t r = dsp_filter_sample(g_ring[idx * 2u + 1u]);
                if (g_fx_wide) {
                    int16_t delayed = g_haas_buf[g_haas_idx];
                    g_haas_buf[g_haas_idx] = r;
                    g_haas_idx = (g_haas_idx + 1u) % HAAS_DELAY;
                    int32_t r_mix = ((int32_t)r * 3 + (int32_t)delayed) / 4;
                    if (r_mix > 30500) r_mix = 30500; else if (r_mix < -30500) r_mix = -30500;
                    r = (int16_t)r_mix;
                }
                out_buf[i * 2u]      = l;
                out_buf[i * 2u + 1u] = r;
            }
            g_rpos += DMA_CHUNK;
            if (use_src) sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, out_buf);
            else if (ch >= 0) sceAudioOutputPannedBlocking(ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, out_buf);
            else sceKernelDelayThread(10000);
        } else {
            sceKernelDelayThread(2500);
        }
    }
    if (use_src) sceAudioSRCChRelease();
    else if (ch >= 0) sceAudioChRelease(ch);
    return 0;
}

int psp_audio_drv_init(int sample_rate) {
    if (g_drv_run) return 0;
    g_sr = (sample_rate > 8000) ? sample_rate : 44100;
    g_rpos = 0; g_wpos = 0; g_haas_idx = 0;
    g_hp_prev_x = 0.0f; g_hp_prev_y = 0.0f;
    memset(g_ring, 0, sizeof(g_ring));
    memset(g_haas_buf, 0, sizeof(g_haas_buf));
    g_drv_run = 1;
    g_drv_th = sceKernelCreateThread("psp_audio_dma_drv", audio_dma_thread, 0x16, 0x4000, PSP_THREAD_ATTR_USER, NULL);
    if (g_drv_th >= 0) {
        sceKernelStartThread(g_drv_th, 0, NULL);
        return 0;
    }
    g_drv_run = 0;
    return -1;
}

void psp_audio_drv_set_fx(int voice_eq_on, int stereo_wide_on) {
    g_fx_eq = voice_eq_on ? 1 : 0;
    g_fx_wide = stereo_wide_on ? 1 : 0;
}

void psp_audio_drv_beep(int freq_hz, int duration_ms) {
    if (!g_drv_run || freq_hz <= 0 || duration_ms <= 0) return;
    int total = (g_sr * duration_ms) / 1000;
    int16_t chunk[256];
    int pos = 0;
    while (pos < total) {
        int n = (total - pos > 256) ? 256 : (total - pos);
        for (int i = 0; i < n; ++i) {
            float env = 1.0f;
            int k = pos + i;
            if (k < 120) env = (float)k / 120.0f;
            else if (total - k < 120) env = (float)(total - k) / 120.0f;
            chunk[i] = (int16_t)(12000.0f * env * sinf(6.2831853f * (float)freq_hz * (float)k / (float)g_sr));
        }
        psp_audio_drv_write_mono(chunk, (size_t)n);
        pos += n;
    }
}

void psp_audio_drv_write_mono(const int16_t *samples, size_t count) {
    if (!g_drv_run || !samples) return;
    for (size_t i = 0; i < count; ++i) {
        while ((g_wpos - g_rpos) >= (RING_FRAMES - 8u) && g_drv_run) sceKernelDelayThread(1500);
        uint32_t idx = g_wpos & (RING_FRAMES - 1u);
        g_ring[idx * 2u] = samples[i];
        g_ring[idx * 2u + 1u] = samples[i];
        g_wpos++;
    }
}

void psp_audio_drv_write_stereo(const int16_t *lr_samples, size_t frames) {
    if (!g_drv_run || !lr_samples) return;
    for (size_t i = 0; i < frames; ++i) {
        while ((g_wpos - g_rpos) >= (RING_FRAMES - 8u) && g_drv_run) sceKernelDelayThread(1500);
        uint32_t idx = g_wpos & (RING_FRAMES - 1u);
        g_ring[idx * 2u] = lr_samples[i * 2u];
        g_ring[idx * 2u + 1u] = lr_samples[i * 2u + 1u];
        g_wpos++;
    }
}

void psp_audio_drv_drain(void) {
    while ((g_wpos - g_rpos) >= DMA_CHUNK && g_drv_run) sceKernelDelayThread(3000);
}

void psp_audio_drv_flush(void) { g_rpos = g_wpos; }

void psp_audio_drv_shutdown(void) {
    if (!g_drv_run) return;
    g_drv_run = 0;
    if (g_drv_th >= 0) {
        sceKernelWaitThreadEnd(g_drv_th, NULL);
        sceKernelDeleteThread(g_drv_th);
        g_drv_th = -1;
    }
}
