#include "psp_knowledge.h"
#include <pspiofilemgr.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

typedef struct __attribute__((packed)) {
    char keys[64];
    unsigned int offset;
    unsigned int length;
} KnowledgeEntry;

#define MAX_WDB_CACHE 160
static KnowledgeEntry wdb_cache[MAX_WDB_CACHE];
static unsigned int wdb_count = 0;
static SceUID wdb_fd = -1;
static int wdb_init_done = 0;

static void ensure_wdb_index(void) {
    if (wdb_init_done) return;
    wdb_init_done = 1;

    const char *paths[3] = {
        "wissen.bin",
        "ms0:/PSP/GAME/CAT_01_KI-Assistent/wissen.bin",
        "ms0:/PSP/GAME/CAT_01_KI-Assistent/wissen.bin"
    };
    for (int i = 0; i < 3; ++i) {
        wdb_fd = sceIoOpen(paths[i], PSP_O_RDONLY, 0777);
        if (wdb_fd >= 0) break;
    }
    if (wdb_fd < 0) return;

    char magic[4];
    unsigned int cnt = 0;
    if (sceIoRead(wdb_fd, magic, 4) != 4 || memcmp(magic, "WDB1", 4) != 0 ||
        sceIoRead(wdb_fd, &cnt, 4) != 4 || cnt == 0) {
        sceIoClose(wdb_fd);
        wdb_fd = -1;
        return;
    }
    if (cnt > MAX_WDB_CACHE) cnt = MAX_WDB_CACHE;
    if (sceIoRead(wdb_fd, wdb_cache, cnt * sizeof(KnowledgeEntry)) == (int)(cnt * sizeof(KnowledgeEntry))) {
        for (unsigned int i = 0; i < cnt; ++i) wdb_cache[i].keys[63] = '\0';
        wdb_count = cnt;
    } else {
        sceIoClose(wdb_fd);
        wdb_fd = -1;
    }
}

static void to_lower_ascii(const char *in, char *out, size_t max_len) {
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 3 < max_len; ++i) {
        unsigned char c = (unsigned char)in[i];
        unsigned char n = (unsigned char)in[i + 1];
        if (c == 0xC3 && n) {
            if (n == 0xA4 || n == 0x84) { out[o++] = 'a'; out[o++] = 'e'; i++; continue; }
            if (n == 0xB6 || n == 0x96) { out[o++] = 'o'; out[o++] = 'e'; i++; continue; }
            if (n == 0xBC || n == 0x9C) { out[o++] = 'u'; out[o++] = 'e'; i++; continue; }
            if (n == 0x9F)              { out[o++] = 's'; out[o++] = 's'; i++; continue; }
        }
        out[o++] = (char)tolower(c);
    }
    out[o] = '\0';
}

static int search_wissen_bin(const char *query, char *out, size_t max_len, int min_score) {
    if (!query || !query[0] || !out || max_len < 16) return 0;
    ensure_wdb_index();
    if (wdb_fd < 0 || wdb_count == 0) return 0;

    char q_norm[256];
    to_lower_ascii(query, q_norm, sizeof(q_norm));

    char q_words[12][24];
    int q_count = 0;
    size_t wi = 0;
    for (size_t i = 0; ; ++i) {
        unsigned char c = (unsigned char)q_norm[i];
        if (isalnum(c)) {
            if (wi + 1 < 24 && q_count < 12) q_words[q_count][wi++] = (char)c;
        } else {
            if (wi >= 3 && q_count < 12) {
                q_words[q_count][wi] = '\0';
                if (strcmp(q_words[q_count], "was") != 0 &&
                    strcmp(q_words[q_count], "wie") != 0 &&
                    strcmp(q_words[q_count], "der") != 0 &&
                    strcmp(q_words[q_count], "die") != 0 &&
                    strcmp(q_words[q_count], "das") != 0 &&
                    strcmp(q_words[q_count], "ist") != 0 &&
                    strcmp(q_words[q_count], "und") != 0 &&
                    strcmp(q_words[q_count], "ein") != 0 &&
                    strcmp(q_words[q_count], "eine") != 0 &&
                    strcmp(q_words[q_count], "schnell") != 0 &&
                    strcmp(q_words[q_count], "wichtig") != 0 &&
                    strcmp(q_words[q_count], "warum") != 0 &&
                    strcmp(q_words[q_count], "wofuer") != 0) {
                    q_count++;
                }
            }
            wi = 0;
            if (c == '\0') break;
        }
    }

    if (q_count == 0) return 0;

    int best_score = 0;
    int best_idx = -1;

    for (unsigned int idx = 0; idx < wdb_count; ++idx) {
        int score = 0;
        for (int w = 0; w < q_count; ++w) {
            if (strcmp(q_words[w], "rechne") == 0 || strcmp(q_words[w], "berechne") == 0) continue;
            const char *hit = strstr(wdb_cache[idx].keys, q_words[w]);
            if (hit != NULL) {
                size_t wl = strlen(q_words[w]);
                int left_ok = (hit == wdb_cache[idx].keys) || !isalnum((unsigned char)hit[-1]);
                int right_ok = !isalnum((unsigned char)hit[wl]);
                if (left_ok && right_ok) score += (int)wl + 2;
                else if (wl >= 5) score += (int)wl;
            }
        }
        if (score >= best_score) {
            best_score = score;
            best_idx = (int)idx;
        }
    }

    if (best_score >= min_score && best_idx >= 0) {
        sceIoLseek(wdb_fd, (SceOff)wdb_cache[best_idx].offset, PSP_SEEK_SET);
        size_t to_read = wdb_cache[best_idx].length < max_len - 1 ? wdb_cache[best_idx].length : max_len - 1;
        int r = sceIoRead(wdb_fd, out, to_read);
        if (r > 0) {
            out[r] = '\0';
            return 1;
        }
    }
    return 0;
}

int psp_knowledge_lookup(const char *query, char *fact_out, size_t max_len) {
    return search_wissen_bin(query, fact_out, max_len, 5);
}

int psp_knowledge_get_context(const char *query, char *ctx_out, size_t max_len) {
    return search_wissen_bin(query, ctx_out, max_len, 3);
}
