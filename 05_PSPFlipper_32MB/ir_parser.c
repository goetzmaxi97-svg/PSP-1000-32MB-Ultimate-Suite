#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ir_parser.h"

IRProfile ir_profiles[MAX_PROFILES];
int ir_profile_count = 0;
static int initialized = 0;

static void init_defaults(void) {
    IRProfile defaults[5] = {
        { "Sony TV Power",      "SIRCS",    {0xA9, 0x00, 0xA9, 0x00}, 4 },
        { "Samsung TV Power",   "NEC-32",   {0xE0, 0xE0, 0x40, 0xBF}, 4 },
        { "LG TV Power",        "NEC-32",   {0x20, 0xDF, 0x10, 0xEF}, 4 },
        { "Panasonic TV Power", "Kaseikyo", {0x02, 0x20, 0x80, 0x00, 0x3D, 0xBD}, 6 },
        { "Philips TV Power",   "RC5",      {0x0C, 0x8C, 0x0C, 0x8C}, 4 }
    };
    memcpy(ir_profiles, defaults, sizeof(defaults));
    ir_profile_count = 5;
}

static void trim_line(char* s) {
    int len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
}

static int read_file_line(SceUID fd, char* buf, int max_len) {
    int i = 0;
    char c;
    while (i < max_len - 1) {
        int r = sceIoRead(fd, &c, 1);
        if (r <= 0) {
            if (i == 0) return 0;
            break;
        }
        if (c == '\n') break;
        buf[i++] = c;
    }
    buf[i] = '\0';
    trim_line(buf);
    return 1;
}

static int parse_hex_bytes(const char* str, unsigned char* out, int max_bytes) {
    int count = 0;
    const char* p = str;
    while (*p && count < max_bytes) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char* endptr;
        unsigned long val = strtoul(p, &endptr, 16);
        if (endptr == p) break;
        out[count++] = (unsigned char)(val & 0xFF);
        p = endptr;
    }
    return count;
}

static int parse_raw_timings(const char* str, unsigned char* out, int max_bytes) {
    int count = 0;
    const char* p = str;
    while (*p && count < max_bytes) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char* endptr;
        long val = strtol(p, &endptr, 10);
        if (endptr == p) break;
        unsigned char scaled = (unsigned char)((val / 100) > 255 ? 255 : (val / 100));
        if (scaled == 0) scaled = 1;
        out[count++] = scaled;
        p = endptr;
    }
    return count;
}

static void parse_flipper_ir_file(const char* filepath, const char* filename) {
    SceUID fd = sceIoOpen(filepath, PSP_O_RDONLY, 0777);
    if (fd < 0) return;

    char line[512];
    char cur_name[32] = "";
    char cur_type[16] = "";
    char cur_proto[16] = "Flipper";
    unsigned char addr_bytes[8] = {0};
    int addr_len = 0;
    unsigned char cmd_bytes[8] = {0};
    int cmd_len = 0;
    unsigned char raw_bytes[64] = {0};
    int raw_len = 0;

    #define COMMIT_BLOCK() do { \
        if (cur_name[0] != '\0' && ir_profile_count < MAX_PROFILES) { \
            IRProfile p; \
            memset(&p, 0, sizeof(IRProfile)); \
            snprintf(p.name, sizeof(p.name), "%.16s:%.12s", filename, cur_name); \
            strncpy(p.protocol, cur_proto, sizeof(p.protocol) - 1); \
            if (strcmp(cur_type, "parsed") == 0 && (addr_len > 0 || cmd_len > 0)) { \
                int idx = 0; \
                for (int i = 0; i < addr_len && idx < 64; i++) p.payload[idx++] = addr_bytes[i]; \
                for (int i = 0; i < cmd_len && idx < 64; i++) p.payload[idx++] = cmd_bytes[i]; \
                p.length = idx; \
                ir_profiles[ir_profile_count++] = p; \
            } else if (strcmp(cur_type, "raw") == 0 && raw_len > 0) { \
                memcpy(p.payload, raw_bytes, raw_len); \
                p.length = raw_len; \
                strcpy(p.protocol, "RAW-IR"); \
                ir_profiles[ir_profile_count++] = p; \
            } \
        } \
        cur_name[0] = '\0'; cur_type[0] = '\0'; strcpy(cur_proto, "Flipper"); \
        addr_len = 0; cmd_len = 0; raw_len = 0; \
    } while (0)

    while (read_file_line(fd, line, sizeof(line))) {
        if (line[0] == '\0' || line[0] == '#') {
            if (cur_name[0] != '\0' && (addr_len > 0 || cmd_len > 0 || raw_len > 0)) COMMIT_BLOCK();
            continue;
        }
        if (strncmp(line, "name:", 5) == 0) {
            if (cur_name[0] != '\0') COMMIT_BLOCK();
            char* val = line + 5;
            while (*val == ' ') val++;
            strncpy(cur_name, val, sizeof(cur_name) - 1);
            cur_name[sizeof(cur_name) - 1] = '\0';
        } else if (strncmp(line, "type:", 5) == 0) {
            char* val = line + 5;
            while (*val == ' ') val++;
            strncpy(cur_type, val, sizeof(cur_type) - 1);
        } else if (strncmp(line, "protocol:", 9) == 0) {
            char* val = line + 9;
            while (*val == ' ') val++;
            strncpy(cur_proto, val, sizeof(cur_proto) - 1);
        } else if (strncmp(line, "address:", 8) == 0) {
            addr_len = parse_hex_bytes(line + 8, addr_bytes, sizeof(addr_bytes));
        } else if (strncmp(line, "command:", 8) == 0) {
            cmd_len = parse_hex_bytes(line + 8, cmd_bytes, sizeof(cmd_bytes));
        } else if (strncmp(line, "data:", 5) == 0) {
            raw_len = parse_raw_timings(line + 5, raw_bytes, sizeof(raw_bytes));
        }
    }
    COMMIT_BLOCK();
    #undef COMMIT_BLOCK
    sceIoClose(fd);
}

void ir_storage_load_all(int force_reload) {
    if (initialized && !force_reload) return;
    initialized = 1;
    init_defaults();

    SceUID fd = sceIoOpen(LEARNED_FILE, PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        IRProfile loaded;
        while (ir_profile_count < MAX_PROFILES && sceIoRead(fd, &loaded, sizeof(IRProfile)) == sizeof(IRProfile)) {
            ir_profiles[ir_profile_count++] = loaded;
        }
        sceIoClose(fd);
    }

    sceIoMkdir(BASE_DIR, 0777);
    sceIoMkdir(IR_FOLDER, 0777);

    SceUID dfd = sceIoDopen(IR_FOLDER);
    if (dfd < 0) return;

    SceIoDirent dir;
    memset(&dir, 0, sizeof(dir));
    while (sceIoDread(dfd, &dir) > 0 && ir_profile_count < MAX_PROFILES) {
        if (dir.d_name[0] == '.') continue;
        int len = strlen(dir.d_name);
        if (len > 3 && strcasecmp(dir.d_name + len - 3, ".ir") == 0) {
            char fullpath[320];
            snprintf(fullpath, sizeof(fullpath), "%s/%s", IR_FOLDER, dir.d_name);
            parse_flipper_ir_file(fullpath, dir.d_name);
        }
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);
}

int ir_storage_save_learned(const IRProfile* p) {
    sceIoMkdir(BASE_DIR, 0777);
    SceUID fd = sceIoOpen(LEARNED_FILE, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd < 0) return -1;
    int written = sceIoWrite(fd, p, sizeof(IRProfile));
    sceIoClose(fd);
    return (written == sizeof(IRProfile)) ? 0 : -1;
}
