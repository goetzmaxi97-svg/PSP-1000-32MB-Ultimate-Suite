#ifndef PSP_EXPLORER_H
#define PSP_EXPLORER_H

#include <stddef.h>

void explorer_open(int filter_images_only, const char *start_dir);
int  explorer_is_open(void);
void explorer_move(int dx, int dy);
void explorer_go_up(void);
int  explorer_press_x(char *out_prompt, size_t max_len);
void explorer_render(void);

#endif
