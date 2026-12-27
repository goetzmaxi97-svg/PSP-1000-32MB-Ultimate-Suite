#ifndef PSP_TTS_H
#define PSP_TTS_H

void psp_tts_init(void);
void psp_tts_speak(const char *text);
void psp_tts_beep(int freq_hz, int duration_ms);
float psp_tts_change_speed(float delta);
int psp_tts_toggle_voice(void);
int psp_tts_get_last_hits(void);
void psp_tts_get_diag(int *ch_out, int *words_out);
void psp_tts_shutdown(void);

#endif
