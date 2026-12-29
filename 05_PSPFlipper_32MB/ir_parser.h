#ifndef IR_PARSER_H
#define IR_PARSER_H

#define BASE_DIR     "ms0:/PSP/GAME/05_PSPFlipper_32MB"
#define IR_FOLDER    "ms0:/PSP/GAME/05_PSPFlipper_32MB/ir"
#define LEARNED_FILE "ms0:/PSP/GAME/05_PSPFlipper_32MB/ir_learned.dat"
#define MAX_PROFILES 32

typedef struct {
    char name[32];
    char protocol[16];
    unsigned char payload[64];
    int length;
} IRProfile;

extern IRProfile ir_profiles[MAX_PROFILES];
extern int ir_profile_count;

void ir_storage_load_all(int force_reload);
int  ir_storage_save_learned(const IRProfile* p);

#endif
