#ifndef PSP_SETTINGS_H
#define PSP_SETTINGS_H
#include <psptypes.h>

void settings_load(void);
void settings_open(void);
int  settings_is_open(void);
void settings_move(int dx, int dy);
void settings_close(void);
int  settings_press_x(void); /* 1 = Stimme gewechselt, 2 = Test-Ansage, 3 = NTP-Sync */
void settings_render(void);
void settings_get_theme_colors(u32 *bg_main, u32 *card_bg, u32 *key_bg, u32 *accent);

extern int cfg_auto_speak;
extern int cfg_cpu_powersave;
extern int cfg_analog_turbo;
extern int cfg_chat_log;
extern int cfg_max_tokens_idx;
extern int cfg_temp_idx;
extern int cfg_autocorrect;
extern int cfg_boot_chime;
extern int cfg_theme_idx;
extern int cfg_ui_scale;
extern int cfg_show_disclaimer;
extern int cfg_show_footer_bar;
extern int cfg_auto_caps;
extern int cfg_bat_volt_mode;
extern int cfg_default_engine;

extern int cfg_ram_mode;
extern int cfg_kb_height;
extern int cfg_line_space;
extern int cfg_bubble_width;
extern int cfg_audio_boost;
extern int cfg_key_gap;
extern int cfg_settings_spacious;
#endif
