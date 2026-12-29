#ifndef GU_CORE_H
#define GU_CORE_H

#include <pspkernel.h>
#include <pspgu.h>
#include <pspgum.h>

#define FB_WIDTH      512
#define SCR_WIDTH     480
#define SCR_HEIGHT    272

/* Exaktes 2.097.152 Byte (2 MB) eDRAM-Layout der PSP-1001 */
#define DRAW_BUF      0x000000
#define DISP_BUF      0x088000
#define Z_BUF         0x110000
#define BLOOM_BUF     0x154000
#define SHADOW_BUF    0x158400
#define TEX_POOL_VRAM 0x160400

/* 3DMark Farbpalette (RGB565 fuer 16-Bit eDRAM) */
#define COL565_BG        0x18A2u /* #141619 Anthrazit */
#define COL565_GRID      0x2104u /* #1E2226 Carbon-Gitter */
#define COL565_PANEL     0x2924u /* #20242A Karten-Panel */
#define COL565_BORDER    0x41E6u /* #353B45 Rahmen */
#define COL565_FIRESTRK  0x02BFu /* #FF5500 Fire Strike Orange (BGR565) */
#define COL565_TIMESPY   0xFD40u /* #00A8FF Time Spy Cyan (BGR565) */
#define COL565_GREEN     0x3666u /* #34D399 Valid / Passed */
#define COL565_RED       0x223Eu /* #F43F5E Failed */
#define COL565_YELLOW    0x1EEFu /* #FACC15 Frametime Gelb */
#define COL565_WHITE     0xFFFFu
#define COL565_GRAY      0xAD55u

extern unsigned int __attribute__((aligned(64))) g_gu_list[524288];
extern void *g_current_fb_offset;

void gu_core_init(void);
void gu_core_term(void);
void gu_core_swap_buffers(void);
void gu_core_apply_bloom(void);
void gu_core_begin_env_map(void *env_tex_vram);
void gu_core_end_env_map(void);
void gu_core_draw_rect(int x, int y, int w, int h, unsigned short col565);
void gu_core_draw_panel(int x, int y, int w, int h, unsigned short fill, unsigned short border);
void gu_core_draw_carbon_bg(void);
void gu_core_draw_text(int x, int y, unsigned short col565, int scale, const char *str);
int  gu_core_save_bmp_screenshot(const char *path);

#endif
