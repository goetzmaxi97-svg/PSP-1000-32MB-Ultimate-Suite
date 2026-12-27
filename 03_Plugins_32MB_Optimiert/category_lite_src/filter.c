#include <pspiofilemgr.h>
#include "psppaf.h"
#include "utils.h"
#include "config.h"
#include "logger.h"

extern int model;

/* Fester 1024-Byte-Cache statt dynamischem Heap-Malloc (0 Fragmentierung im 32MB VSH-RAM) */
static char filter_cache[1024];
static int filter_loaded = 0;
static int counter = 0;

int check_filter(const char *str) {
    if (!filter_loaded || counter <= 0 || !str) return 0;
    const char *p = filter_cache;
    for (int i = 0; i < counter; ++i) {
        while (!*p) p++;
        if (sce_paf_private_strcmp(p, str) == 0) return 1;
        p += sce_paf_private_strlen(p);
    }
    return 0;
}

void unload_filter() {
    filter_loaded = 0;
    counter = 0;
}

int load_filter() {
    if (filter_loaded) return 0;
    sce_paf_private_memset(filter_cache, 0, sizeof(filter_cache));
    counter = 0;

    sce_paf_private_strcpy(filebuf, "xx0:/seplugins/gclite_filter.txt");
    SET_DEVICENAME(filebuf, model == 4 ? INTERNAL_STORAGE : MEMORY_STICK);
    SceUID fd = sceIoOpen(filebuf, PSP_O_RDONLY, 0777);
    if (fd < 0) return -1;

    int rd = sceIoRead(fd, filter_cache, sizeof(filter_cache) - 2);
    sceIoClose(fd);
    if (rd <= 0) return -1;
    filter_cache[rd] = '\n';

    int in_comment = 0, line_len = 0;
    for (int i = 0; i <= rd; ++i) {
        char c = filter_cache[i];
        if (line_len == 0 && (c == '#' || c == ';')) in_comment = 1;
        if (c == '\r' || c == '\n') {
            filter_cache[i] = '\0';
            if (!in_comment && line_len > 0) counter++;
            in_comment = 0;
            line_len = 0;
        } else if (in_comment) {
            filter_cache[i] = '\0';
        } else {
            line_len++;
        }
    }
    filter_loaded = 1;
    return 0;
}
