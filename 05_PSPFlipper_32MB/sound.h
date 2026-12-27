#ifndef SOUND_H
#define SOUND_H

typedef enum {
    SFX_NONE = 0,
    SFX_CLICK,
    SFX_SELECT,
    SFX_IR_CHIRP,
    SFX_LEVELUP,
    SFX_ERROR
} SoundEffect;

void sound_init(void);
void sound_shutdown(void);
void sound_play(SoundEffect sfx);
void sound_play_tone(int freq_hz, int duration_ms);
void sound_play_dtmf(int f1_hz, int f2_hz, int duration_ms);
void sound_toggle_mute(void);
int  sound_is_muted(void);

#endif
