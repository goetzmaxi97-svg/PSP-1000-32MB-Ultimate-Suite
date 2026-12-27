#ifndef PSP_RLHF_H
#define PSP_RLHF_H

#include <stddef.h>

void rlhf_record_feedback(const char *prompt, const char *reply, int rating); /* +1 = gut, -1 = schlecht */
void rlhf_build_learned_hint(const char *current_prompt, char *hint_out, size_t max_len);
void rlhf_get_stats(int *good_out, int *bad_out);

#endif
