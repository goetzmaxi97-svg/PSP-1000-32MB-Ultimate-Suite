#include "psp_power_gov_drv.h"
#include <psppower.h>

static int g_cur_cpu = 0;

void psp_gov_set_turbo(void) {
    if (g_cur_cpu != 333) {
        scePowerSetClockFrequency(333, 333, 166);
        g_cur_cpu = 333;
    }
}

void psp_gov_set_idle(void) {
    int pct = scePowerGetBatteryLifePercent();
    int tmp = scePowerGetBatteryTemp();
    int want = ((pct > 0 && pct <= 15) || tmp >= 45) ? 133 : 166;
    if (g_cur_cpu != want) {
        scePowerSetClockFrequency(want, want, want / 2);
        g_cur_cpu = want;
    }
}

int psp_gov_battery_safe(void) {
    int pct = scePowerGetBatteryLifePercent();
    int tmp = scePowerGetBatteryTemp();
    if ((pct > 0 && pct <= 15) || tmp >= 45) return 0;
    return 1;
}
