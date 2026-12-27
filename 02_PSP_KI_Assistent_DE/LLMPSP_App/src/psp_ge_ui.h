#ifndef PSP_GE_UI_H
#define PSP_GE_UI_H

#include <psptypes.h>

void psp_ge_init(void);
void psp_ge_fill_rect(int x, int y, int w, int h, u32 abgr);
void psp_ge_grad_rect(int x, int y, int w, int h, u32 col_top, u32 col_bot);
void psp_ge_gemini_glow(int cx, int cy, int rx, int ry, u32 col_center, u32 col_edge);

#endif
