#ifndef PSP_CALC_UI_H
#define PSP_CALC_UI_H

void psp_calc_open(void);
void psp_history_viewer_open(void);
int  psp_tool_modal_is_open(void);
void psp_tool_modal_move(int dx, int dy);
int  psp_tool_modal_press_x(char *speak_out, int max_len);
void psp_tool_modal_close(void);
void psp_tool_modal_render(void);

#endif
