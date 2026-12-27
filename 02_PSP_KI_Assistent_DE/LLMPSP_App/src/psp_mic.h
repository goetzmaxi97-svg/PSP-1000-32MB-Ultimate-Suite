#ifndef PSP_MIC_H
#define PSP_MIC_H

#include <stddef.h>

#define VOICE_TRAIN_SLOTS 5

int  psp_mic_init(void);
void psp_mic_start(void);
int  psp_mic_poll_level(void);
int  psp_mic_stop_and_transcribe(char *text_out, size_t max_len);
void psp_mic_train_slot(int slot); /* Speichert aufgenommenes Muster in Slot 0..4 */
int  psp_mic_is_slot_trained(int slot);
const char *psp_mic_get_train_phrase(int slot);
void psp_mic_reset_training(void);
void psp_mic_shutdown(void);

#endif
