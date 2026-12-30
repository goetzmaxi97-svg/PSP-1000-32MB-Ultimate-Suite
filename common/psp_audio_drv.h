#ifndef PSP_AUDIO_DRV_H
#define PSP_AUDIO_DRV_H

#include <stdint.h>
#include <stddef.h>

int  psp_audio_drv_init(int sample_rate);
void psp_audio_drv_set_fx(int voice_eq_on, int stereo_wide_on);
void psp_audio_drv_beep(int freq_hz, int duration_ms);
void psp_audio_drv_write_mono(const int16_t *samples, size_t count);
void psp_audio_drv_write_stereo(const int16_t *lr_samples, size_t frames);
void psp_audio_drv_drain(void);
void psp_audio_drv_flush(void);
void psp_audio_drv_shutdown(void);

#endif
