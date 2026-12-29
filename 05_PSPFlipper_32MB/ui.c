#include <psppower.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "sound.h"

#define XP_SAVE_FILE "ms0:/PSP/GAME/05_PSPFlipper_32MB/dolphin_xp.dat"

static int current_xp = 0;
static int xp_loaded = 0;

void ui_init(void) {
    if (xp_loaded) return;
    xp_loaded = 1;

    SceUID fd = sceIoOpen(XP_SAVE_FILE, PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        sceIoRead(fd, &current_xp, sizeof(int));
        sceIoClose(fd);
    }
}

void ui_add_xp(int amount) {
    ui_init();
    int old_level = ui_get_level();
    current_xp += amount;
    int new_level = ui_get_level();

    if (new_level > old_level) {
        sound_play(SFX_LEVELUP);
    }

    sceIoMkdir("ms0:/PSP/GAME/05_PSPFlipper_32MB", 0777);
    SceUID fd = sceIoOpen(XP_SAVE_FILE, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, &current_xp, sizeof(int));
        sceIoClose(fd);
    }
}

int ui_get_xp(void) {
    ui_init();
    return current_xp;
}

int ui_get_level(void) {
    int xp = ui_get_xp();
    if (xp >= 300) return 4;
    if (xp >= 150) return 3;
    if (xp >= 50)  return 2;
    return 1;
}

const char* ui_get_rank_title(void) {
    int lvl = ui_get_level();
    switch (lvl) {
        case 1: return "LVL 1: Rookie";
        case 2: return "LVL 2: Sniffer";
        case 3: return "LVL 3: Hacker";
        default: return "LVL 4: Master";
    }
}

void ui_draw_header(void) {
    int battery = scePowerGetBatteryLifePercent();
    if (battery < 0) battery = 100;

    gfx_rect(0, 0, SCREEN_WIDTH, 22, COL_ORANGE);

    char left_txt[64];
    snprintf(left_txt, sizeof(left_txt), "PSP-FLIPPER v1.0 | %s | %s",
        ui_get_rank_title(), sound_is_muted() ? "SFX:OFF" : "SFX:ON");
    gfx_text(8, 7, left_txt, COL_BLACK, 0, 1);

    int bx = 426, by = 5;
    gfx_rect_outline(bx, by, 38, 12, COL_BLACK);
    gfx_rect(bx + 38, by + 3, 3, 6, COL_BLACK);
    int fill_w = (battery * 34) / 100;
    if (fill_w > 0) {
        gfx_rect(bx + 2, by + 2, fill_w, 8, COL_BLACK);
    }
}
