#ifndef PSP_IMGGEN_H
#define PSP_IMGGEN_H

#include <stddef.h>

int psp_imggen_try_generate(const char *prompt, char *reply_out, size_t max_len);
void psp_imggen_open_canvas(int initial_theme, char *reply_out, size_t max_len);

#endif
