#ifndef GFX_H
#define GFX_H

#include <pspkernel.h>

#define SCREEN_WIDTH  480
#define SCREEN_HEIGHT 272

extern unsigned int COL_ORANGE;
extern unsigned int COL_DARK_ORG;
extern unsigned int COL_BLACK;
extern unsigned int COL_WHITE;

void gfx_init(void);
void gfx_toggle_theme(void);
void gfx_toggle_grid(void);
int  gfx_is_lcd_mode(void);

void gfx_clear(unsigned int color);
void gfx_swap_buffers(void);

void gfx_pixel(int x, int y, unsigned int color);
void gfx_rect(int x, int y, int w, int h, unsigned int color);
void gfx_rect_outline(int x, int y, int w, int h, unsigned int color);
void gfx_round_rect(int x, int y, int w, int h, unsigned int color);
void gfx_round_rect_outline(int x, int y, int w, int h, unsigned int color);

void gfx_text(int x, int y, const char* str, unsigned int fg, unsigned int bg, int scale);
void gfx_draw_icon(int x, int y, int icon_id, unsigned int color);
void gfx_draw_dolphin_sprite(int x, int y, int frame, int level);

#endif
