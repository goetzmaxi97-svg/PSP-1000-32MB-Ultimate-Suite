#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspjpeg.h>
#include <psputility.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "cx_gfx.h"
#include "cx_net.h"

PSP_MODULE_INFO("Cx_File_Explorer_2026", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(4096);

#define MAX_ENTRIES 192

typedef struct {
    char name[64];
    int is_dir;
    u64 size;
    int checked;
} FileEntry;

static FileEntry g_entries[MAX_ENTRIES];
static int g_ecount = 0;

static u64 g_sd_total = 0, g_sd_free = 0;
static u64 g_sz_img = 0, g_sz_aud = 0, g_sz_vid = 0, g_sz_doc = 0, g_sz_arc = 0, g_sz_oth = 0, g_sz_trash = 0;
static char g_large_names[8][48];
static u64  g_large_sizes[8];
static int  g_large_cnt = 0;

static char g_clip_path[256] = "";
static char g_clip_name[64]  = "";
static int  g_clip_cut = 0;
static volatile int g_exit = 0;

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

static void init_display_32bit(void) {
    sceDisplaySetMode(0, 480, 272);
    sceDisplaySetFrameBuf((void *)0x44000000, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_NEXTFRAME);
}

static void scan_storage_recursive(const char *dir, int depth, int is_trash) {
    if (depth > 4) return;
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0) return;
    SceIoDirent ent; memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] != '.' || (!is_trash && strcmp(ent.d_name, ".Trash") == 0)) {
            char full[256];
            if (snprintf(full, sizeof(full), "%s/%s", dir, ent.d_name) < (int)sizeof(full)) {
                int tr = is_trash || (strcmp(ent.d_name, ".Trash") == 0);
                if (FIO_S_ISDIR(ent.d_stat.st_mode)) {
                    scan_storage_recursive(full, depth + 1, tr);
                } else {
                    u64 sz = (u64)ent.d_stat.st_size;
                    if (tr) { g_sz_trash += sz; }
                    else {
                        const char *ext = strrchr(ent.d_name, '.');
                        if (ext && (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".png") || !strcasecmp(ext, ".bmp"))) g_sz_img += sz;
                        else if (ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav") || !strcasecmp(ext, ".at3"))) g_sz_aud += sz;
                        else if (ext && (!strcasecmp(ext, ".iso") || !strcasecmp(ext, ".cso") || !strcasecmp(ext, ".mp4") || !strcasecmp(ext, ".pbp"))) g_sz_vid += sz;
                        else if (ext && (!strcasecmp(ext, ".txt") || !strcasecmp(ext, ".cfg") || !strcasecmp(ext, ".ini") || !strcasecmp(ext, ".lrc"))) g_sz_doc += sz;
                        else if (ext && (!strcasecmp(ext, ".zip") || !strcasecmp(ext, ".rar") || !strcasecmp(ext, ".7z"))) g_sz_arc += sz;
                        else g_sz_oth += sz;

                        if (sz >= 10ULL * 1024ULL * 1024ULL && g_large_cnt < 8) {
                            strncpy(g_large_names[g_large_cnt], ent.d_name, 47);
                            g_large_sizes[g_large_cnt] = sz;
                            g_large_cnt++;
                        }
                    }
                }
            }
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);
}

static void analyze_storage(void) {
    u32 dev_info[5] = {0};
    u32 *pinfo = dev_info;
    if (sceIoDevctl("ms0:", 0x02425818, &pinfo, sizeof(pinfo), NULL, 0) >= 0) {
        u64 cl_bytes = (u64)dev_info[3] * (u64)dev_info[4];
        g_sd_total = (u64)dev_info[0] * cl_bytes;
        g_sd_free  = (u64)dev_info[1] * cl_bytes;
    }
    g_sz_img = g_sz_aud = g_sz_vid = g_sz_doc = g_sz_arc = g_sz_oth = g_sz_trash = 0;
    g_large_cnt = 0;
    scan_storage_recursive("ms0:", 0, 0);
}

static void move_to_trash(const char *dir, const char *name) {
    sceIoMkdir("ms0:/.Trash", 0777);
    char src[256], dst[256];
    snprintf(src, sizeof(src), "%s/%s", dir, name);
    snprintf(dst, sizeof(dst), "ms0:/.Trash/%s", name);
    if (!strncmp(dir, "ms0:/.Trash", 11)) sceIoRemove(src);
    else sceIoRename(src, dst);
}

static void copy_file_data(const char *src, const char *dst) {
    SceUID f1 = sceIoOpen(src, PSP_O_RDONLY, 0);
    if (f1 < 0) return;
    SceUID f2 = sceIoOpen(dst, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f2 >= 0) {
        static u8 buf[32 * 1024];
        int r;
        while ((r = sceIoRead(f1, buf, sizeof(buf))) > 0) sceIoWrite(f2, buf, r);
        sceIoClose(f2);
    }
    sceIoClose(f1);
}

static void view_image_fullscreen(const char *path, const char *title) {
    sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC);
    static u32 img_rgba[256 * 256] __attribute__((aligned(64)));
    int ok = 0;
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd >= 0) {
        SceOff sz = sceIoLseek(fd, 0, PSP_SEEK_END);
        sceIoLseek(fd, 0, PSP_SEEK_SET);
        if (sz > 64 && sz <= 512 * 1024) {
            u8 *jb = (u8 *)malloc((size_t)sz);
            if (jb) {
                int rd = sceIoRead(fd, jb, (SceSize)sz);
                if (rd > 64 && sceJpegInitMJpeg() >= 0) {
                    if (sceJpegCreateMJpeg(256, 256) >= 0) {
                        if (sceJpegDecodeMJpeg(jb, rd, (u8 *)img_rgba, 0) >= 0) ok = 1;
                        sceJpegDeleteMJpeg();
                    }
                    sceJpegFinishMJpeg();
                }
                free(jb);
            }
        }
        sceIoClose(fd);
    }

    SceCtrlData pad; u32 prev = 0;
    while (1) {
        gfx_rect(0, 0, 480, 272, 0xFF121212);
        gfx_rect(0, 0, 480, 28, 0xFF222222);
        gfx_text(14, 10, title, CX_WHITE);
        if (ok) {
            for (int y = 0; y < 200; ++y) {
                int sy = (y * 256) / 200;
                u32 *dst = VRAM_BASE + (36 + y) * 512 + 112;
                u32 *src = img_rgba + sy * 256;
                for (int x = 0; x < 256; ++x) dst[x] = src[x] | 0xFF000000;
            }
        } else {
            gfx_text(120, 130, "JPEG-Vorschau nicht verfuegbar", CX_WHITE);
        }
        gfx_text(160, 250, "[O] Schliessen", CX_WHITE);
        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_CIRCLE) break;
        cx_flip();
    }
}

static void view_text_file(const char *path, const char *title) {
    static char tbuf[4096];
    memset(tbuf, 0, sizeof(tbuf));
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd >= 0) {
        sceIoRead(fd, tbuf, sizeof(tbuf) - 1);
        sceIoClose(fd);
    }
    SceCtrlData pad; u32 prev = 0;
    int top_line = 0;
    while (1) {
        gfx_rect(0, 0, 480, 272, CX_BG);
        gfx_rect(0, 0, 480, 32, CX_TEAL);
        gfx_text(12, 12, title, CX_WHITE);
        char *p = tbuf;
        int line = 0, row = 0;
        while (*p && row < 20) {
            char lstr[66]; int c = 0;
            while (*p && *p != '\n' && *p != '\r' && c < 64) lstr[c++] = *p++;
            lstr[c] = 0;
            if (*p == '\r') p++;
            if (*p == '\n') p++;
            if (line >= top_line) { gfx_text(12, 40 + row * 10, lstr, CX_TEXT); row++; }
            line++;
        }
        gfx_text(12, 254, "[Oben/Unten] Scrollen   |   [O] Zurueck", CX_MUTED);
        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_CIRCLE) break;
        if (pr & PSP_CTRL_UP && top_line > 0) top_line--;
        if (pr & PSP_CTRL_DOWN) top_line++;
        cx_flip();
    }
}

static void load_dir(const char *path, int filter_cat) {
    g_ecount = 0;
    SceUID dfd = sceIoDopen(path);
    if (dfd < 0) return;
    SceIoDirent ent; memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0 && g_ecount < MAX_ENTRIES) {
        if (ent.d_name[0] != '.' || (!strcmp(path, "ms0:") && !strcmp(ent.d_name, ".Trash"))) {
            int is_d = FIO_S_ISDIR(ent.d_stat.st_mode);
            const char *ext = strrchr(ent.d_name, '.');
            int match = 1;
            if (filter_cat == 1) match = (!is_d && ext && (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".png") || !strcasecmp(ext, ".bmp")));
            else if (filter_cat == 2) match = (!is_d && ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav") || !strcasecmp(ext, ".at3")));
            else if (filter_cat == 3) match = (!is_d && ext && (!strcasecmp(ext, ".iso") || !strcasecmp(ext, ".cso") || !strcasecmp(ext, ".pbp") || !strcasecmp(ext, ".mp4")));
            else if (filter_cat == 4) match = (!is_d && ext && (!strcasecmp(ext, ".txt") || !strcasecmp(ext, ".cfg") || !strcasecmp(ext, ".ini") || !strcasecmp(ext, ".lrc")));
            if (match) {
                strncpy(g_entries[g_ecount].name, ent.d_name, 63);
                g_entries[g_ecount].is_dir = is_d;
                g_entries[g_ecount].size = (u64)ent.d_stat.st_size;
                g_entries[g_ecount].checked = 0;
                g_ecount++;
            }
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);
    for (int i = 0; i < g_ecount - 1; ++i) {
        for (int j = i + 1; j < g_ecount; ++j) {
            if ((g_entries[j].is_dir && !g_entries[i].is_dir) ||
                (g_entries[i].is_dir == g_entries[j].is_dir && strcasecmp(g_entries[i].name, g_entries[j].name) > 0)) {
                FileEntry tmp = g_entries[i]; g_entries[i] = g_entries[j]; g_entries[j] = tmp;
            }
        }
    }
}

static int prompt_osk_rename(const char *cur_name, char *new_name_out, int max_len) {
    unsigned short intext[64] = {0}, outtext[64] = {0}, desc[32] = {0};
    const char *d = "Neuer Dateiname:";
    for (int i = 0; d[i] && i < 31; ++i) desc[i] = (unsigned char)d[i];
    for (int i = 0; cur_name[i] && i < 63; ++i) intext[i] = (unsigned char)cur_name[i];

    SceUtilityOskData data;
    memset(&data, 0, sizeof(data));
    data.language = PSP_UTILITY_OSK_LANGUAGE_DEFAULT;
    data.lines = 1;
    data.unk_24 = 1;
    data.inputtype = PSP_UTILITY_OSK_INPUTTYPE_ALL;
    data.desc = desc;
    data.intext = intext;
    data.outtextlength = 64;
    data.outtextlimit = 63;
    data.outtext = outtext;

    SceUtilityOskParams params;
    memset(&params, 0, sizeof(params));
    params.base.size = sizeof(params);
    params.base.language = PSP_SYSTEMPARAM_LANGUAGE_GERMAN;
    params.base.buttonSwap = PSP_UTILITY_ACCEPT_CROSS;
    params.base.graphicsThread = 17;
    params.base.accessThread = 19;
    params.base.fontThread = 18;
    params.base.soundThread = 16;
    params.datacount = 1;
    params.data = &data;

    if (sceUtilityOskInitStart(&params) < 0) return 0;
    while (1) {
        int st = sceUtilityOskGetStatus();
        if (st == PSP_UTILITY_DIALOG_VISIBLE) sceUtilityOskUpdate(1);
        else if (st == PSP_UTILITY_DIALOG_QUIT) sceUtilityOskShutdownStart();
        else if (st == PSP_UTILITY_DIALOG_NONE) break;
        cx_flip();
    }
    if (data.result == PSP_UTILITY_OSK_RESULT_CHANGED) {
        int o = 0;
        for (int i = 0; outtext[i] && o + 1 < max_len; ++i)
            new_name_out[o++] = (outtext[i] < 128) ? (char)outtext[i] : '_';
        new_name_out[o] = 0;
        return o > 0;
    }
    return 0;
}

static void browse_folder_screen(const char *start_dir, int filter_cat, const char *header_title) {
    char cur_dir[256];
    strncpy(cur_dir, start_dir, 255); cur_dir[255] = 0;
    load_dir(cur_dir, filter_cat);

    int sel = 0, grid_mode = 0;
    char toast[64] = "";
    SceCtrlData pad; u32 prev = 0;

    while (!g_exit) {
        gfx_rect(0, 0, 480, 272, CX_BG);
        gfx_rect(0, 0, 480, 32, CX_WHITE);
        gfx_text(12, 12, header_title, CX_TEXT);
        gfx_text(350, 12, grid_mode ? "[START] Liste" : "[START] Kacheln", CX_TEAL_D);
        gfx_rect(0, 32, 480, 1, CX_LINE);

        gfx_rect(0, 33, 480, 22, CX_WHITE);
        gfx_text(12, 40, cur_dir, CX_MUTED);
        int pct = (g_sd_total > 0) ? (int)(((g_sd_total - g_sd_free) * 100ULL) / g_sd_total) : 0;
        char pstr[16]; snprintf(pstr, sizeof(pstr), "%d%%", pct);
        gfx_rect(426, 36, 44, 16, CX_BG);
        gfx_text(434, 40, pstr, CX_TEXT);
        gfx_rect(0, 55, 480, 1, CX_LINE);

        if (g_ecount == 0) {
            gfx_text(150, 130, "Ordner ist leer", CX_MUTED);
        } else if (!grid_mode) {
            int vis = 7, scr = (sel >= vis) ? sel - vis + 1 : 0;
            for (int i = 0; i < vis && scr + i < g_ecount; ++i) {
                int idx = scr + i, y = 58 + i * 27;
                FileEntry *fe = &g_entries[idx];
                gfx_round_card(8, y, 464, 24, 5, (idx == sel) ? (g_cx_dark ? 0xFF4A3424 : 0xFFFCE8D5) : CX_CARD, idx == sel);
                u32 ic_col = fe->is_dir ? CX_ORANGE : CX_BLUE;
                const char *ext = strrchr(fe->name, '.');
                if (!fe->is_dir && ext) {
                    if (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".png")) ic_col = CX_PURPLE;
                    else if (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".wav")) ic_col = CX_TEAL_D;
                    else if (!strcasecmp(ext, ".iso") || !strcasecmp(ext, ".pbp")) ic_col = CX_GREEN;
                }
                gfx_doc_icon(14, y + 4, fe->is_dir, ic_col);
                gfx_text(40, y + 4, fe->name, CX_TEXT);
                char sub[32];
                if (fe->is_dir) strcpy(sub, "Ordner");
                else format_size(fe->size, sub, sizeof(sub));
                gfx_text(40, y + 14, sub, CX_MUTED);

                gfx_rect(450, y + 6, 12, 12, fe->checked ? CX_TEAL : CX_LINE);
                if (!fe->checked) gfx_rect(452, y + 8, 8, 8, CX_WHITE);
            }
        } else {
            int cols = 4, vis_rows = 3, page = (sel / (cols * vis_rows)) * (cols * vis_rows);
            for (int i = 0; i < cols * vis_rows && page + i < g_ecount; ++i) {
                int idx = page + i, r = i / cols, c = i % cols;
                int x = 14 + c * 114, y = 62 + r * 62;
                FileEntry *fe = &g_entries[idx];
                gfx_round_card(x, y, 106, 56, 8, (idx == sel) ? (g_cx_dark ? 0xFF4A3424 : 0xFFFCE8D5) : CX_CARD, 1);
                gfx_rect(x + 36, y + 6, 34, 26, fe->is_dir ? CX_ORANGE : CX_TEAL);
                char short_n[15]; strncpy(short_n, fe->name, 14); short_n[14] = 0;
                gfx_text(x + 6, y + 38, short_n, CX_TEXT);
            }
        }

        gfx_rect(0, 250, 480, 22, CX_WHITE);
        gfx_rect(0, 249, 480, 1, CX_LINE);
        if (toast[0]) gfx_text(10, 257, toast, CX_BLUE);
        else gfx_text(10, 257, "[X]Oeffnen [[]Markieren [/\\]Kopieren [SEL]Einfuegen [L]Papierkorb [O]Zurueck", CX_MUTED);

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_START) grid_mode = !grid_mode;
        if (pr & PSP_CTRL_UP && g_ecount > 0)   sel = (sel + g_ecount - (grid_mode ? 4 : 1)) % g_ecount;
        if (pr & PSP_CTRL_DOWN && g_ecount > 0) sel = (sel + (grid_mode ? 4 : 1)) % g_ecount;
        if (pr & PSP_CTRL_LEFT && grid_mode && g_ecount > 0)  sel = (sel + g_ecount - 1) % g_ecount;
        if (pr & PSP_CTRL_RIGHT && grid_mode && g_ecount > 0) sel = (sel + 1) % g_ecount;

        if (pr & PSP_CTRL_SQUARE && g_ecount > 0) g_entries[sel].checked = !g_entries[sel].checked;
        if (pr & PSP_CTRL_TRIANGLE && g_ecount > 0 && !g_entries[sel].is_dir) {
            snprintf(g_clip_path, sizeof(g_clip_path), "%s/%s", cur_dir, g_entries[sel].name);
            strncpy(g_clip_name, g_entries[sel].name, 63);
            g_clip_cut = 0;
            snprintf(toast, sizeof(toast), "Kopiert: %s", g_clip_name);
        }
        if ((pad.Buttons & PSP_CTRL_RTRIGGER) && (pr & PSP_CTRL_SELECT)) {
            char ndir[256];
            for (int n = 1; n <= 99; ++n) {
                snprintf(ndir, sizeof(ndir), "%s/Neuer_Ordner_%d", cur_dir, n);
                if (sceIoMkdir(ndir, 0777) >= 0) {
                    load_dir(cur_dir, filter_cat);
                    snprintf(toast, sizeof(toast), "Ordner erstellt: Neuer_Ordner_%d", n);
                    break;
                }
            }
        } else if (pr & PSP_CTRL_SELECT) {
            int copied_any = 0;
            for (int i = 0; i < g_ecount; ++i) {
                if (g_entries[i].checked && !g_entries[i].is_dir) {
                    char s_p[256], d_p[256];
                    snprintf(s_p, sizeof(s_p), "%s/%s", cur_dir, g_entries[i].name);
                    snprintf(d_p, sizeof(d_p), "%s/Kopie_%s", cur_dir, g_entries[i].name);
                    copy_file_data(s_p, d_p);
                    g_entries[i].checked = 0;
                    copied_any++;
                }
            }
            if (copied_any > 0) {
                load_dir(cur_dir, filter_cat);
                snprintf(toast, sizeof(toast), "%d markierte Datei(en) dupliziert", copied_any);
            } else if (g_clip_path[0]) {
                char dst[256];
                snprintf(dst, sizeof(dst), "%s/%s", cur_dir, g_clip_name);
                copy_file_data(g_clip_path, dst);
                load_dir(cur_dir, filter_cat);
                snprintf(toast, sizeof(toast), "Eingefuegt: %s", g_clip_name);
            }
        }
        if ((pad.Buttons & PSP_CTRL_RTRIGGER) && (pr & PSP_CTRL_SQUARE) && g_ecount > 0) {
            char new_n[64];
            if (prompt_osk_rename(g_entries[sel].name, new_n, sizeof(new_n))) {
                char old_p[256], new_p[256];
                snprintf(old_p, sizeof(old_p), "%s/%s", cur_dir, g_entries[sel].name);
                snprintf(new_p, sizeof(new_p), "%s/%s", cur_dir, new_n);
                if (sceIoRename(old_p, new_p) >= 0) {
                    load_dir(cur_dir, filter_cat);
                    snprintf(toast, sizeof(toast), "Umbenannt in: %s", new_n);
                }
            }
        }
        if (pr & PSP_CTRL_LTRIGGER && g_ecount > 0) {
            if (strstr(cur_dir, ".Trash") != NULL) {
                char del_p[256];
                snprintf(del_p, sizeof(del_p), "%s/%s", cur_dir, g_entries[sel].name);
                sceIoRemove(del_p);
                sceIoRmdir(del_p);
                load_dir(cur_dir, filter_cat);
                if (sel >= g_ecount && sel > 0) sel--;
                snprintf(toast, sizeof(toast), "Endgueltig geloescht!");
            } else {
                move_to_trash(cur_dir, g_entries[sel].name);
                load_dir(cur_dir, filter_cat);
                if (sel >= g_ecount && sel > 0) sel--;
                snprintf(toast, sizeof(toast), "In Papierkorb verschoben");
            }
        }
        if (pr & PSP_CTRL_CIRCLE) {
            char *sl = strrchr(cur_dir, '/');
            if (sl && filter_cat == 0) { *sl = 0; load_dir(cur_dir, 0); sel = 0; }
            else break;
        }
        if (pr & PSP_CTRL_CROSS && g_ecount > 0) {
            FileEntry *fe = &g_entries[sel];
            char full[256];
            snprintf(full, sizeof(full), "%s/%s", cur_dir, fe->name);
            if (fe->is_dir) {
                strncpy(cur_dir, full, 255);
                load_dir(cur_dir, filter_cat);
                sel = 0;
            } else {
                const char *ext = strrchr(fe->name, '.');
                if (ext && (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg"))) {
                    view_image_fullscreen(full, fe->name);
                } else if (ext && !strcasecmp(ext, ".pbp")) {
                    struct SceKernelLoadExecVSHParam param;
                    memset(&param, 0, sizeof(param));
                    param.size = sizeof(param);
                    param.args = strlen(full) + 1;
                    param.argp = full;
                    param.key = "game";
                    sctrlKernelLoadExecVSHMs2(full, &param);
                } else if (ext && (!strcasecmp(ext, ".iso") || !strcasecmp(ext, ".cso"))) {
                    struct SceKernelLoadExecVSHParam param;
                    memset(&param, 0, sizeof(param));
                    param.size = sizeof(param);
                    param.args = strlen(full) + 1;
                    param.argp = full;
                    param.key = "umdemu";
                    sctrlKernelLoadExecVSHWithApitype(0x120, full, &param);
                } else {
                    view_text_file(full, fe->name);
                }
            }
        }
        cx_flip();
    }
}

static void show_storage_analysis(void) {
    analyze_storage();
    SceCtrlData pad; u32 prev = 0;
    while (!g_exit) {
        gfx_rect(0, 0, 480, 272, CX_BG);
        gfx_rect(0, 0, 480, 34, CX_WHITE);
        gfx_text(14, 13, "Speicher-Analyse (ms0: 16 GB SD-Karte)", CX_TEXT);
        gfx_rect(0, 34, 480, 1, CX_LINE);

        gfx_rect(12, 42, 456, 108, CX_CARD);
        char fstr[32], s_img[20], s_aud[20], s_vid[20], s_doc[20], s_arc[20], s_oth[20];
        format_size(g_sd_free, fstr, sizeof(fstr));
        format_size(g_sz_img, s_img, sizeof(s_img));
        format_size(g_sz_aud, s_aud, sizeof(s_aud));
        format_size(g_sz_vid, s_vid, sizeof(s_vid));
        format_size(g_sz_doc, s_doc, sizeof(s_doc));
        format_size(g_sz_arc, s_arc, sizeof(s_arc));
        format_size(g_sz_oth, s_oth, sizeof(s_oth));

        int pct = (g_sd_total > 0) ? (int)(((g_sd_total - g_sd_free) * 100ULL) / g_sd_total) : 0;
        char hdr[64]; snprintf(hdr, sizeof(hdr), "Hauptspeicher: %s frei (%d%% belegt)", fstr, pct);
        gfx_text(22, 52, hdr, CX_TEXT);

        gfx_rect(22, 68, 436, 8, CX_LINE);
        gfx_rect(22, 68, (436 * pct) / 100, 8, CX_BLUE);

        char row1[80], row2[80], row3[80];
        snprintf(row1, sizeof(row1), "Bilder: %-10s   Audio: %-10s", s_img, s_aud);
        snprintf(row2, sizeof(row2), "Spiele/ISO: %-8s   Dokum.: %-10s", s_vid, s_doc);
        snprintf(row3, sizeof(row3), "Archive: %-9s   Sonst.: %-10s", s_arc, s_oth);
        gfx_text(22, 86,  row1, CX_TEXT);
        gfx_text(22, 104, row2, CX_TEXT);
        gfx_text(22, 122, row3, CX_TEXT);

        gfx_rect(12, 158, 456, 86, CX_CARD);
        gfx_text(22, 166, "Grosse Dateien (> 10 MB):", CX_TEXT);
        for (int i = 0; i < g_large_cnt && i < 3; ++i) {
            char lsz[20], lrow[68];
            format_size(g_large_sizes[i], lsz, sizeof(lsz));
            snprintf(lrow, sizeof(lrow), "- %-36.36s (%s)", g_large_names[i], lsz);
            gfx_text(22, 184 + i * 16, lrow, CX_MUTED);
        }
        if (g_large_cnt == 0) gfx_text(22, 188, "Keine Dateien ueber 10 MB gefunden.", CX_MUTED);

        gfx_text(14, 254, "[[] Papierkorb leeren   |   [O] Zurueck", CX_MUTED);

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_CIRCLE) break;
        if (pr & PSP_CTRL_SQUARE) {
            SceUID dfd = sceIoDopen("ms0:/.Trash");
            if (dfd >= 0) {
                SceIoDirent ent; memset(&ent, 0, sizeof(ent));
                while (sceIoDread(dfd, &ent) > 0) {
                    if (ent.d_name[0] != '.') {
                        char p[256]; snprintf(p, sizeof(p), "ms0:/.Trash/%s", ent.d_name);
                        sceIoRemove(p);
                    }
                    memset(&ent, 0, sizeof(ent));
                }
                sceIoDclose(dfd);
            }
            analyze_storage();
        }
        cx_flip();
    }
}

int main(void) {
    int th = sceKernelCreateThread("cx_cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);

    init_display_32bit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);
    sceIoMkdir("ms0:/.Trash", 0777);
    sceIoMkdir("ms0:/DOWNLOAD", 0777);

    analyze_storage();

    int tab = 0;  /* 0=LOKAL, 1=BIBLIOTHEK, 2=NETZWERK */
    int tile = 0; /* 0..3 Kachel im aktuellen Tab */
    SceCtrlData pad; u32 prev = 0;

    while (!g_exit) {
        gfx_rect(0, 0, 480, 272, CX_WHITE);

        /* 1. Tuerkisblaues Cx-Header-Banner (y = 0..112) */
        gfx_grad_v(0, 0, 480, 112, 0xFFF2C828, 0xFFC48C0C);
        gfx_text(14, 10, "Cx File Explorer 2026", CX_WHITE);

        int pct = (g_sd_total > 0) ? (int)(((g_sd_total - g_sd_free) * 100ULL) / g_sd_total) : 0;
        gfx_ring_aa(108, 62, 38, 31, pct, CX_WHITE, 0x55906808);
        char p_lbl[12]; snprintf(p_lbl, sizeof(p_lbl), "%d%%", pct);
        gfx_text(98, 52, p_lbl, CX_WHITE);
        gfx_text(82, 66, "Speicher", CX_WHITE);

        char u_str[20], t_str[20], ut_row[44];
        format_size(g_sd_total - g_sd_free, u_str, sizeof(u_str));
        format_size(g_sd_total, t_str, sizeof(t_str));
        snprintf(ut_row, sizeof(ut_row), "%s / %s", u_str, t_str);
        gfx_text(66, 78, ut_row, CX_WHITE);

        char s_img[16], s_aud[16], s_vid[16], r1[36], r2[36], r3[36];
        format_size(g_sz_img, s_img, sizeof(s_img));
        format_size(g_sz_aud, s_aud, sizeof(s_aud));
        format_size(g_sz_vid, s_vid, sizeof(s_vid));
        snprintf(r1, sizeof(r1), "Bilder      %10s", s_img);
        snprintf(r2, sizeof(r2), "Audio       %10s", s_aud);
        snprintf(r3, sizeof(r3), "Spiele/ISO  %10s", s_vid);
        gfx_text(218, 28, r1, CX_WHITE);
        gfx_text(218, 44, r2, CX_WHITE);
        gfx_text(218, 60, r3, CX_WHITE);

        /* ANALYZE-Button im Header */
        gfx_round_card(218, 76, 168, 22, 10, CX_WHITE, 0);
        gfx_round_card(220, 78, 164, 18, 9, CX_TEAL, 0);
        gfx_text(258, 83, "ANALYSIEREN [/\\]", CX_WHITE);

        /* 2. Drei Cx-Tabs: LOKAL | BIBLIOTHEK | NETZWERK (y = 112..140) */
        const char *tabs[3] = { "LOKAL", "BIBLIOTHEK", "NETZWERK" };
        for (int t = 0; t < 3; ++t) {
            int tx = t * 160;
            gfx_text(tx + 46, 122, tabs[t], (t == tab) ? CX_BLUE : CX_MUTED);
            if (t == tab) gfx_rect(tx + 12, 137, 136, 3, CX_BLUE);
        }
        gfx_rect(0, 140, 480, 1, CX_LINE);

        /* 3. Runde Kachel-Icons pro Tab (1:1 Cx-Stil, y = 148..244) */
        const char *lbls[3][4] = {
            { "Hauptspeicher", "Downloads", "Homebrew-Apps", "Papierkorb" },
            { "Bilder", "Audio", "Spiele / ISO", "Dokumente" },
            { "Zugriff PC (FTP)", "DLNA Server", "SMB / NAS", "Speicher-Analyse" }
        };
        u32 cols[3][4] = {
            { CX_ORANGE, CX_BLUE, CX_GREEN, CX_MUTED },
            { CX_PURPLE, CX_TEAL_D, CX_GREEN, CX_BLUE },
            { CX_ORANGE, CX_TEAL_D, CX_BLUE, CX_PURPLE }
        };

        for (int i = 0; i < 4; ++i) {
            int cx = 64 + i * 116, cy = 186;
            if (i == tile) gfx_circle_aa(cx, cy, 31, g_cx_dark ? 0xFF4A3E36 : 0xFFD2DCE2);
            gfx_circle_aa(cx, cy, 24, cols[tab][i]);
            gfx_tile_icon(cx, cy, tab, i);

            int tw = (int)strlen(lbls[tab][i]) * 7;
            gfx_text(cx - tw / 2, 222, lbls[tab][i], (i == tile) ? CX_BLUE : CX_TEXT);
        }

        gfx_rect(0, 250, 480, 22, CX_BG);
        gfx_text(10, 257, "[L/R]Tab [Links/Rechts]Wahl [X]Start [/\\]Analyse [SEL]DarkMode", CX_MUTED);

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_LTRIGGER) { tab = (tab + 2) % 3; tile = 0; }
        if (pr & PSP_CTRL_RTRIGGER) { tab = (tab + 1) % 3; tile = 0; }
        if (pr & PSP_CTRL_LEFT)     { tile = (tile + 3) % 4; }
        if (pr & PSP_CTRL_RIGHT)    { tile = (tile + 1) % 4; }
        if (pr & PSP_CTRL_SELECT)   { g_cx_dark = !g_cx_dark; }
        if (pr & PSP_CTRL_TRIANGLE) { show_storage_analysis(); }

        if (pr & PSP_CTRL_CROSS) {
            if (tab == 0) {
                if (tile == 0) browse_folder_screen("ms0:", 0, "Hauptspeicher (ms0:)");
                else if (tile == 1) browse_folder_screen("ms0:/DOWNLOAD", 0, "Downloads");
                else if (tile == 2) browse_folder_screen("ms0:/PSP/GAME", 0, "Homebrew-Apps");
                else if (tile == 3) browse_folder_screen("ms0:/.Trash", 0, "Papierkorb (.Trash)");
            } else if (tab == 1) {
                if (tile == 0) browse_folder_screen("ms0:/PICTURE", 1, "Bibliothek: Bilder");
                else if (tile == 1) browse_folder_screen("ms0:/MUSIC", 2, "Bibliothek: Audio");
                else if (tile == 2) browse_folder_screen("ms0:/ISO", 3, "Bibliothek: Spiele / ISO");
                else if (tile == 3) browse_folder_screen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE", 4, "Bibliothek: Dokumente");
            } else if (tab == 2) {
                if (tile == 0) run_ftp_server_screen();
                else if (tile == 1) run_dlna_browser();
                else if (tile == 2) run_smb_nas_screen();
                else if (tile == 3) show_storage_analysis();
            }
            analyze_storage();
        }
        cx_flip();
    }

    sceKernelExitGame();
    return 0;
}
