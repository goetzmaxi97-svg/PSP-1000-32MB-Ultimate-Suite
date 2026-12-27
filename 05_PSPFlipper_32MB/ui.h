#ifndef UI_H
#define UI_H

#include "gfx.h"

#define COLOR_ORANGE COL_ORANGE
#define COLOR_BLACK  COL_BLACK

void ui_init(void);
void ui_add_xp(int amount);
int  ui_get_level(void);
int  ui_get_xp(void);
const char* ui_get_rank_title(void);

void ui_draw_header(void);

#endif
