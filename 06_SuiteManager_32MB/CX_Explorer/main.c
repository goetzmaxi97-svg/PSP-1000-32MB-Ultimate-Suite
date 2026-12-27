#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <psputility.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

PSP_MODULE_INFO("CX_Explorer_2026", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(4096);

#define printf pspDebugScreenPrintf
#define MAX_ENTRIES 256

typedef struct {
    char name[128];
    int is_dir;
    int selected;
    SceOff size;
} FileItem;

static FileItem g_items[MAX_ENTRIES];
static int g_count = 0, g_sel = 0, g_scroll = 0;
static char g_cwd[256] = "ms0:/";
static char g_clip_path[256] = "";
static char g_clip_name[128] = "";
static int g_clip_cut = 0;
static int g_usb_on = 0;
static int exit_req = 0;

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; exit_req = 1; return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

static int cmp_items(const void *a, const void *b) {
    const FileItem *fa = (const FileItem *)a, *fb = (const FileItem *)b;
    if (fa->is_dir != fb->is_dir) return fb->is_dir - fa->is_dir;
    return strcasecmp(fa->name, fb->name);
}

static void load_dir(const char *path) {
    g_count = 0; g_sel = 0; g_scroll = 0;
    SceUID dfd = sceIoDopen(path);
    if (dfd < 0) return;
    SceIoDirent dir;
    memset(&dir, 0, sizeof(dir));
    while (sceIoDread(dfd, &dir) > 0 && g_count < MAX_ENTRIES) {
        if (strcmp(dir.d_name, ".") == 0 || strcmp(dir.d_name, "..") == 0) {
            memset(&dir, 0, sizeof(dir)); continue;
        }
        strncpy(g_items[g_count].name, dir.d_name, 127);
        g_items[g_count].name[127] = 0;
        g_items[g_count].is_dir = FIO_S_ISDIR(dir.d_stat.st_mode) ? 1 : 0;
        g_items[g_count].selected = 0;
        g_items[g_count].size = dir.d_stat.st_size;
        g_count++;
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);
    if (g_count > 1) qsort(g_items, g_count, sizeof(FileItem), cmp_items);
}

static int copy_file_raw(const char *src, const char *dst) {
    SceUID in = sceIoOpen(src, PSP_O_RDONLY, 0777);
    if (in < 0) return -1;
    SceUID out = sceIoOpen(dst, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (out < 0) { sceIoClose(in); return -2; }
    static char buf[32768];
    int r;
    while ((r = sceIoRead(in, buf, sizeof(buf))) > 0) {
        if (sceIoWrite(out, buf, r) != r) { sceIoClose(in); sceIoClose(out); return -3; }
    }
    sceIoClose(in); sceIoClose(out);
    sceIoSync("ms0:", 0);
    return 0;
}

static void delete_recursive(const char *path, int is_dir) {
    if (!is_dir) { sceIoRemove(path); return; }
    SceUID dfd = sceIoDopen(path);
    if (dfd >= 0) {
        SceIoDirent dir; memset(&dir, 0, sizeof(dir));
        while (sceIoDread(dfd, &dir) > 0) {
            if (strcmp(dir.d_name, ".") && strcmp(dir.d_name, "..")) {
                char sub[384];
                snprintf(sub, sizeof(sub), "%s/%s", path, dir.d_name);
                delete_recursive(sub, FIO_S_ISDIR(dir.d_stat.st_mode));
            }
            memset(&dir, 0, sizeof(dir));
        }
        sceIoDclose(dfd);
    }
    sceIoRmdir(path);
}

static void view_file(const char *path) {
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    static unsigned char buf[2048];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r < 0) r = 0;
    buf[r] = 0;

    int hex_mode = 0;
    SceCtrlData pad; u32 prev = 0xFFFFFFFF;
    while (!exit_req) {
        pspDebugScreenSetXY(0, 0);
        printf("====================================================================\n");
        printf(" CX VIEWER [%s] | [R] Text/Hex | [O] Zurueck\n", hex_mode ? "HEX" : "TEXT");
        printf(" %s (%d Bytes)\n", path, r);
        printf("====================================================================\n");
        if (!hex_mode) {
            int lines = 0;
            for (int i = 0; i < r && lines < 25; ++i) {
                unsigned char c = buf[i];
                if (c == '\n') { printf("\n"); lines++; }
                else if (c >= 32 && c < 127) printf("%c", c);
                else if (c != '\r') printf(".");
            }
        } else {
            for (int row = 0; row < 20 && row * 16 < r; ++row) {
                printf("%04X: ", row * 16);
                for (int col = 0; col < 16; ++col) {
                    if (row * 16 + col < r) printf("%02X ", buf[row * 16 + col]);
                    else printf("   ");
                }
                printf("\n");
            }
        }
        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_RTRIGGER) { hex_mode = !hex_mode; pspDebugScreenClear(); }
        if (pr & PSP_CTRL_CIRCLE) break;
        sceDisplayWaitVblankStart();
    }
    pspDebugScreenClear();
}

static void make_full_path(char *dst, size_t sz, const char *dir, const char *name) {
    size_t len = strlen(dir);
    if (len > 0 && dir[len - 1] == '/') snprintf(dst, sz, "%s%s", dir, name);
    else snprintf(dst, sz, "%s/%s", dir, name);
}

static void go_up(void) {
    size_t len = strlen(g_cwd);
    if (len <= 5) return;
    if (g_cwd[len - 1] == '/') g_cwd[--len] = 0;
    char *sl = strrchr(g_cwd, '/');
    if (sl) {
        if ((size_t)(sl - g_cwd) <= 4) strcpy(g_cwd, "ms0:/");
        else *sl = 0;
    }
    load_dir(g_cwd);
}

int main(void) {
    int th = sceKernelCreateThread("cx_cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);

    load_dir(g_cwd);
    char status[84] = "[X] Oeffnen | [O] Zurueck | [[] Markieren | [/\\] CX-Aktionen";
    SceCtrlData pad; u32 prev = 0;

    while (!exit_req) {
        unsigned int buf_ms[5] = {0}; void *p_ms = buf_ms;
        long free_mb = 0, tot_mb = 0;
        if (sceIoDevctl("ms0:", 0x02425818, &p_ms, sizeof(p_ms), NULL, 0) >= 0) {
            tot_mb  = (long)(((u64)buf_ms[0] * buf_ms[3] * buf_ms[4]) / (1024ULL * 1024ULL));
            free_mb = (long)(((u64)buf_ms[1] * buf_ms[3] * buf_ms[4]) / (1024ULL * 1024ULL));
        }

        pspDebugScreenSetXY(0, 0);
        printf("====================================================================\n");
        printf(" CX DATEI-EXPLORER 2026 | SD: %ld / %ld MB frei | USB: %s\n", free_mb, tot_mb, g_usb_on ? "AN" : "AUS");
        printf(" Pfad: %-60.60s\n", g_cwd);
        printf("====================================================================\n");

        int vis = 20;
        if (g_sel < g_scroll) g_scroll = g_sel;
        if (g_sel >= g_scroll + vis) g_scroll = g_sel - vis + 1;

        for (int i = 0; i < vis; ++i) {
            int idx = g_scroll + i;
            if (idx < g_count) {
                FileItem *it = &g_items[idx];
                char sz_str[16];
                if (it->is_dir) strcpy(sz_str, "<ORDNER>");
                else if (it->size >= 1048576) snprintf(sz_str, sizeof(sz_str), "%5d MB", (int)(it->size / 1048576));
                else snprintf(sz_str, sizeof(sz_str), "%5d KB", (int)((it->size + 1023) / 1024));
                printf("%s%s %-46.46s %8s\n",
                       (idx == g_sel) ? ">>" : "  ",
                       it->selected ? "[*]" : "   ",
                       it->name, sz_str);
            } else {
                printf("                                                                    \n");
            }
        }
        printf("--------------------------------------------------------------------\n");
        printf(" %s\n", status);

        sceCtrlReadBufferPositive(&pad, 1);
        u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (pr & PSP_CTRL_UP && g_count > 0)   g_sel = (g_sel + g_count - 1) % g_count;
        if (pr & PSP_CTRL_DOWN && g_count > 0) g_sel = (g_sel + 1) % g_count;
        if (pr & PSP_CTRL_LTRIGGER) { strcpy(g_cwd, "ms0:/"); load_dir(g_cwd); pspDebugScreenClear(); }
        if (pr & PSP_CTRL_SELECT) {
            g_usb_on = !g_usb_on;
            if (g_usb_on) { sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0); sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbActivate(0x1c8); }
            else { sceUsbDeactivate(0x1c8); sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0); sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0); }
        }
        if (pr & PSP_CTRL_SQUARE && g_count > 0) g_items[g_sel].selected = !g_items[g_sel].selected;
        if (pr & PSP_CTRL_CIRCLE) { go_up(); pspDebugScreenClear(); }
        if (pr & PSP_CTRL_CROSS && g_count > 0) {
            char next[256];
            make_full_path(next, sizeof(next), g_cwd, g_items[g_sel].name);
            if (g_items[g_sel].is_dir) { strcpy(g_cwd, next); load_dir(g_cwd); pspDebugScreenClear(); }
            else { pspDebugScreenClear(); view_file(next); }
        }
        if (pr & PSP_CTRL_TRIANGLE) {
            int act = 0;
            const char *acts[5] = {
                "1. Kopieren (Zwischenablage)",
                "2. Ausschneiden / Verschieben",
                "3. Einfuegen in aktuellen Ordner",
                "4. Neuen Ordner erstellen (NEU_ORDNER)",
                "5. Markierte / Gewaehlte Datei(en) loeschen"
            };
            pspDebugScreenClear();
            while (!exit_req) {
                pspDebugScreenSetXY(0, 2);
                printf("  === CX DATEI-EXPLORER AKTIONEN ===\n\n");
                for (int k = 0; k < 5; ++k) printf("  %s %s\n\n", (k == act) ? ">>" : "  ", acts[k]);
                printf("  [X] Ausfuehren | [O] Abbrechen\n");
                sceCtrlReadBufferPositive(&pad, 1);
                u32 ap = pad.Buttons & ~prev; prev = pad.Buttons;
                if (ap & PSP_CTRL_UP)   act = (act + 4) % 5;
                if (ap & PSP_CTRL_DOWN) act = (act + 1) % 5;
                if (ap & PSP_CTRL_CIRCLE) break;
                if (ap & PSP_CTRL_CROSS) {
                    if ((act == 0 || act == 1) && g_count > 0 && !g_items[g_sel].is_dir) {
                        make_full_path(g_clip_path, sizeof(g_clip_path), g_cwd, g_items[g_sel].name);
                        strcpy(g_clip_name, g_items[g_sel].name);
                        g_clip_cut = (act == 1);
                        snprintf(status, sizeof(status), "%s: %s", g_clip_cut ? "Ausgeschnitten" : "Kopiert", g_clip_name);
                    } else if (act == 2 && g_clip_path[0]) {
                        char dst[256];
                        make_full_path(dst, sizeof(dst), g_cwd, g_clip_name);
                        if (copy_file_raw(g_clip_path, dst) == 0) {
                            if (g_clip_cut) { sceIoRemove(g_clip_path); g_clip_path[0] = 0; }
                            load_dir(g_cwd);
                            snprintf(status, sizeof(status), "Eingefuegt: %s", g_clip_name);
                        } else snprintf(status, sizeof(status), "Fehler beim Einfuegen!");
                    } else if (act == 3) {
                        char nd[256];
                        make_full_path(nd, sizeof(nd), g_cwd, "NEU_ORDNER");
                        sceIoMkdir(nd, 0777);
                        load_dir(g_cwd);
                        snprintf(status, sizeof(status), "Ordner NEU_ORDNER erstellt.");
                    } else if (act == 4 && g_count > 0) {
                        int any = 0;
                        for (int m = 0; m < g_count; ++m) if (g_items[m].selected) any = 1;
                        for (int m = 0; m < g_count; ++m) {
                            if ((!any && m == g_sel) || (any && g_items[m].selected)) {
                                char dp[256];
                                make_full_path(dp, sizeof(dp), g_cwd, g_items[m].name);
                                delete_recursive(dp, g_items[m].is_dir);
                            }
                        }
                        load_dir(g_cwd);
                        snprintf(status, sizeof(status), "Loeschvorgang abgeschlossen.");
                    }
                    break;
                }
                sceDisplayWaitVblankStart();
            }
            pspDebugScreenClear();
        }
        sceDisplayWaitVblankStart();
    }

    if (g_usb_on) {
        sceUsbDeactivate(0x1c8);
        sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0);
        sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    }
    sceKernelExitGame();
    return 0;
}
