#ifndef PSP_POWER_GOV_DRV_H
#define PSP_POWER_GOV_DRV_H

void psp_gov_set_turbo(void);   /* 333 / 166 MHz fuer KI-Inferenz & Audio-DSP */
void psp_gov_set_idle(void);    /* 166 / 83 MHz (oder 133 / 66 MHz bei <15% Akku) */
int  psp_gov_battery_safe(void);/* 1 = Akku & Temp OK, 0 = Sparmodus aktiv */

#endif
