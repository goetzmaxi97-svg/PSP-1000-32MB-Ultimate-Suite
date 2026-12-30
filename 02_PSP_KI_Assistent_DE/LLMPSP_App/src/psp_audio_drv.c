#include "psp_audio_drv.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <string.h>

#define RING_FRAMES 16384u /* 16384 Stereo-Frames = 64 KB (~371 ms Puffer @ 44.1 kHz) */
#define DMA_CHUNK   512u

static int16_t g_ring[RING_FRAMES * 2u] __attribute__((aligned(64)));
static volatile uint32_t g_rpos = 0;
static volatile uint32_t g_wpos = 0;
static volatile int g_drv_run = 0;
static SceUID g_drv_th = -1;
static int g_sr = 44100;

static int audio_dma_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int use_src = 0;
    int ch = sceAudioSRCChReserve(DMA_CHUNK, g_sr, 2);
    if (ch >= 0) {
        use_src = 1;
    } else {
        ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, DMA_CHUNK, PSP_AUDIO_FORMAT_STEREO);
    }

    int16_t out_buf[DMA_CHUNK * 2u] __attribute__((aligned(64)));
    while (g_drv_run) {
        uint32_t avail = g_wpos - g_rpos;
        if (avail >= DMA_CHUNK) {
            for (uint32_t i = 0; i < DMA_CHUNK; ++i) {
                uint32_t idx = (g_rpos + i) & (RING_FRAMES - 1u);
                int32_t l = g_ring[idx * 2u];
                int32_t r = g_ring[idx * 2u + 1u];
                /* Sanfter Soft-Limiter gegen Uebersteuerung auf PSP-Lautsprechern */
                if (l > 30000) l = 30000; else if (l < -30000) l = -30000;
                if (r > 30000) r = 30000; else if (r < -30000) r = -30000;
                out_buf[i * 2u]      = (int16_t)l;
                out_buf[i * 2u + 1u] = (int16_t)r;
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
    g_rpos = 0;
    g_wpos = 0;
    memset(g_ring, 0, sizeof(g_ring));
    g_drv_run = 1;
    g_drv_th = sceKernelCreateThread("psp_audio_dma_drv", audio_dma_thread, 0x16, 0x4000, PSP_THREAD_ATTR_USER, NULL);
    if (g_drv_th >= 0) {
        sceKernelStartThread(g_drv_th, 0, NULL);
        return 0;
    }
    g_drv_run = 0;
    return -1;
}

void psp_audio_drv_write_mono(const int16_t *samples, size_t count) {
    if (!g_drv_run || !samples) return;
    for (size_t i = 0; i < count; ++i) {
        while ((g_wpos - g_rpos) >= (RING_FRAMES - 8u) && g_drv_run) {
            sceKernelDelayThread(1500);
        }
        uint32_t idx = g_wpos & (RING_FRAMES - 1u);
        int16_t s = samples[i];
        g_ring[idx * 2u]      = s;
        g_ring[idx * 2u + 1u] = s;
        g_wpos++;
    }
}

void psp_audio_drv_write_stereo(const int16_t *lr_samples, size_t frames) {
    if (!g_drv_run || !lr_samples) return;
    for (size_t i = 0; i < frames; ++i) {
        while ((g_wpos - g_rpos) >= (RING_FRAMES - 8u) && g_drv_run) {
            sceKernelDelayThread(1500);
        }
        uint32_t idx = g_wpos & (RING_FRAMES - 1u);
        g_ring[idx * 2u]      = lr_samples[i * 2u];
        g_ring[idx * 2u + 1u] = lr_samples[i * 2u + 1u];
        g_wpos++;
    }
}

void psp_audio_drv_drain(void) {
    while ((g_wpos - g_rpos) >= DMA_CHUNK && g_drv_run) {
        sceKernelDelayThread(3000);
    }
}

void psp_audio_drv_flush(void) {
    g_rpos = g_wpos;
}

void psp_audio_drv_shutdown(void) {
    if (!g_drv_run) return;
    g_drv_run = 0;
    if (g_drv_th >= 0) {
        sceKernelWaitThreadEnd(g_drv_th, NULL);
        sceKernelDeleteThread(g_drv_th);
        g_drv_th = -1;
    }
}
