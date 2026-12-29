#ifndef AUDIO_SYNTH_H
#define AUDIO_SYNTH_H

void audio_synth_init(void);
void audio_synth_term(void);
void audio_synth_set_suite(int suite);
void audio_synth_toggle_mute(void);
int  audio_synth_is_muted(void);
void audio_synth_trigger_clash(void);

#endif
