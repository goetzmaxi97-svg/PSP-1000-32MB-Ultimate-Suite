#ifndef PSP_HW_EXT_H
#define PSP_HW_EXT_H

#include <stddef.h>

int  psp_hw_try_command(const char *low_prompt, char *out_buf, size_t max_len);
void psp_hw_shutdown(void);

#endif
