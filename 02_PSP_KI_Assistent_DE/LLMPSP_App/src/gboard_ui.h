#ifndef GBOARD_UI_H
#define GBOARD_UI_H

#include <psptypes.h>
#include <stddef.h>

void gboard_init(void);
void gboard_move(int dx, int dy);
void gboard_toggle_shift(void);
void gboard_toggle_mode(int mode);
void gboard_toggle_plus_menu(void);
int gboard_is_plus_open(void);
void gboard_toggle_side_menu(void);
int gboard_is_side_open(void);
int gboard_is_top_menu_selected(void);
void gboard_set_models(const char names[][48], int count, int active);
const char *gboard_get_selected_model(void);
void gboard_update_suggestions(const char *prompt);
int gboard_press_current(char *prompt, size_t max_len);
int gboard_is_mic_focused(void);
void gboard_set_ptt_recording(int active, int level, int hw_ok);
int gboard_is_hidden(void);
int gboard_get_chat_icon_sel(void);
int gboard_get_engine_mode(void);
void gboard_mark_dirty(void);
void gboard_render(const char *current_prompt);
void gboard_render_emojis_in_text(int x, int y, const char *line, u32 fg, u32 bg);

void gboard_set_hidden(int hidden);
int gboard_open_sony_osk(char *prompt_buf, size_t max_len);
#endif
