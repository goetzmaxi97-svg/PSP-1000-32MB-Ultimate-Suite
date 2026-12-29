#ifndef AUDIO_SYNTH_H
#define AUDIO_SYNTH_H

void audio_synth_init(void);
void audio_synth_term(void);
void audio_synth_set_mode(int mode); /* 0 = Fire Strike Drone, 1 = Time Spy Pad */
void audio_synth_toggle_mute(void);
int  audio_synth_is_muted(void);

#endif
