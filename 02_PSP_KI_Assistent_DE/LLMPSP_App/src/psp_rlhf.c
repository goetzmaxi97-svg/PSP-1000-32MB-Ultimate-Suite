#include "psp_rlhf.h"
#include <stdio.h>
#include <string.h>

#define RLHF_FILE "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/ai_feedback.dat"

void rlhf_record_feedback(const char *prompt, const char *reply, int rating) {
    if (!prompt || !reply || !prompt[0] || !reply[0]) return;
    FILE *f = fopen(RLHF_FILE, "ab");
    if (!f) f = fopen("ai_feedback.dat", "ab");
    if (!f) return;

    char p_clean[120], r_clean[160];
    snprintf(p_clean, sizeof(p_clean), "%s", prompt);
    snprintf(r_clean, sizeof(r_clean), "%s", reply);
    for (int i = 0; p_clean[i]; ++i) if (p_clean[i] == '\n' || p_clean[i] == '|') p_clean[i] = ' ';
    for (int i = 0; r_clean[i]; ++i) if (r_clean[i] == '\n' || r_clean[i] == '|') r_clean[i] = ' ';

    fprintf(f, "%d|%s|%s\n", rating > 0 ? 1 : -1, p_clean, r_clean);
    fclose(f);
}

void rlhf_get_stats(int *good_out, int *bad_out) {
    int g = 0, b = 0;
    FILE *f = fopen(RLHF_FILE, "rb");
    if (!f) f = fopen("ai_feedback.dat", "rb");
    if (f) {
        char line[320];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "1|", 2) == 0) g++;
            else if (strncmp(line, "-1|", 3) == 0) b++;
        }
        fclose(f);
    }
    if (good_out) *good_out = g;
    if (bad_out) *bad_out = b;
}

void rlhf_build_learned_hint(const char *current_prompt, char *hint_out, size_t max_len) {
    hint_out[0] = '\0';
    FILE *f = fopen(RLHF_FILE, "rb");
    if (!f) f = fopen("ai_feedback.dat", "rb");
    if (!f) return;

    char best_good[140] = "";
    char last_bad[140] = "";
    char line[320];

    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = '\0';

        if (strncmp(line, "1|", 2) == 0) {
            char *sep = strchr(line + 2, '|');
            if (sep) {
                *sep = '\0';
                const char *saved_p = line + 2;
                const char *saved_r = sep + 1;
                if (strstr(current_prompt, saved_p) || strstr(saved_p, current_prompt) || best_good[0] == '\0') {
                    snprintf(best_good, sizeof(best_good), "%s", saved_r);
                }
            }
        } else if (strncmp(line, "-1|", 3) == 0) {
            char *sep = strchr(line + 3, '|');
            if (sep) {
                snprintf(last_bad, sizeof(last_bad), "%s", sep + 1);
            }
        }
    }
    fclose(f);

    if (best_good[0] != '\0' && last_bad[0] != '\0') {
        snprintf(hint_out, max_len, "Orientiere dich an diesem guten Stil: '%.70s'. Vermeide: '%.50s'. ", best_good, last_bad);
    } else if (best_good[0] != '\0') {
        snprintf(hint_out, max_len, "Nutze diesen bewaehrten guten Antwortstil: '%.90s'. ", best_good);
    } else if (last_bad[0] != '\0') {
        snprintf(hint_out, max_len, "Vermeide diesen schlechten Antwortstil: '%.90s'. ", last_bad);
    }
}
