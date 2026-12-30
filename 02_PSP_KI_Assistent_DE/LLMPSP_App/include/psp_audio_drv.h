#ifndef PSP_AUDIO_DRV_H
#define PSP_AUDIO_DRV_H

#include <stdint.h>
#include <stddef.h>

/* Initialisiert den 44.100 Hz Stereo-DMA-Ringpuffer-Treiber */
int  psp_audio_drv_init(int sample_rate);
/* Schreibt Mono- oder Stereo-16-Bit-PCM-Daten asynchron in den Ringpuffer */
void psp_audio_drv_write_mono(const int16_t *samples, size_t count);
void psp_audio_drv_write_stereo(const int16_t *lr_samples, size_t frames);
/* Wartet bis der Ringpuffer abgespielt wurde oder leert ihn sofort */
void psp_audio_drv_drain(void);
void psp_audio_drv_flush(void);
void psp_audio_drv_shutdown(void);

#endif
