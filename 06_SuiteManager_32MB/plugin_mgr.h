#ifndef PLUGIN_MGR_H
#define PLUGIN_MGR_H

#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspdebug.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define MAX_PLUG_ENTRIES 32
typedef struct { char scope[16]; char path[96]; int enabled; int exists; int size_kb; } ArkPluginEntry;
static ArkPluginEntry g_plugs[MAX_PLUG_ENTRIES];
static int g_plug_cnt = 0;

static void trim_ws(char *s) {
    size_t l = strlen(s);
    while (l > 0 && (s[l-1] == ' ' || s[l-1] == '\t' || s[l-1] == '\r' || s[l-1] == '\n')) s[--l] = '\0';
    char *p = s; while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static void check_prx_file(ArkPluginEntry *e) {
    SceIoStat st; memset(&st, 0, sizeof(st));
    if (sceIoGetstat(e->path, &st) >= 0) { e->exists = 1; e->size_kb = (int)((st.st_size + 1023) / 1024); }
    else { e->exists = 0; e->size_kb = 0; }
}

static void parse_plugins_file(const char *cfg_path, const char *def_scope) {
    SceUID fd = sceIoOpen(cfg_path, PSP_O_RDONLY, 0);
    if (fd < 0) return;
    static char buf[4096];
    int n = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd);
    if (n <= 0) return;
    buf[n] = '\0';
    char *line = strtok(buf, "\r\n");
    while (line && g_plug_cnt < MAX_PLUG_ENTRIES) {
        trim_ws(line);
        if (line[0] != '\0' && line[0] != '#' && line[0] != ';') {
            ArkPluginEntry e; memset(&e, 0, sizeof(e));
            char *c1 = strchr(line, ',');
            if (c1) {
                *c1 = '\0'; char *rest = c1 + 1, *c2 = strrchr(rest, ',');
                trim_ws(line); snprintf(e.scope, 16, "%s", line);
                if (c2) { *c2 = '\0'; trim_ws(rest); trim_ws(c2 + 1); snprintf(e.path, 96, "%s", rest); e.enabled = (strcasecmp(c2 + 1, "on") == 0 || strcmp(c2 + 1, "1") == 0); }
                else { trim_ws(rest); snprintf(e.path, 96, "%s", rest); e.enabled = 1; }
                check_prx_file(&e); g_plugs[g_plug_cnt++] = e;
            } else if (def_scope) {
                char *spc = strrchr(line, ' '); snprintf(e.scope, 16, "%s", def_scope);
                if (spc) { *spc = '\0'; trim_ws(line); trim_ws(spc + 1); snprintf(e.path, 96, "%s", line); e.enabled = (strcmp(spc + 1, "1") == 0); }
                else { snprintf(e.path, 96, "%s", line); e.enabled = 1; }
                check_prx_file(&e); g_plugs[g_plug_cnt++] = e;
            }
        }
        line = strtok(NULL, "\r\n");
    }
}

static void load_all_ark_plugins(void) {
    g_plug_cnt = 0;
    parse_plugins_file("ms0:/seplugins/PLUGINS.TXT", NULL);
    parse_plugins_file("ms0:/PSP/SAVEDATA/ARK_01234/PLUGINS.TXT", NULL);
    parse_plugins_file("ms0:/seplugins/vsh.txt", "vsh");
    parse_plugins_file("ms0:/seplugins/game.txt", "game");
}

static int deduplicate_plugins(void) {
    int removed = 0;
    for (int i = 0; i < g_plug_cnt; ++i) {
        for (int j = i + 1; j < g_plug_cnt; ) {
            if (strcasecmp(g_plugs[i].path, g_plugs[j].path) == 0) {
                if (g_plugs[j].enabled) g_plugs[i].enabled = 1;
                if (strcasecmp(g_plugs[j].scope, "always") == 0) snprintf(g_plugs[i].scope, 16, "always");
                for (int k = j; k + 1 < g_plug_cnt; ++k) g_plugs[k] = g_plugs[k + 1];
                g_plug_cnt--; removed++;
            } else j++;
        }
    }
    return removed;
}

static void save_clean_ark_plugins(void) {
    sceIoMkdir("ms0:/seplugins", 0777); sceIoMkdir("ms0:/PSP/SAVEDATA/ARK_01234", 0777);
    const char *targets[1] = { "ms0:/seplugins/PLUGINS.TXT" };
    for (int t = 0; t < 1; ++t) {
        SceUID fd = sceIoOpen(targets[t], PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0) {
            const char *hdr = "# ARK-5 Plugins (SuiteManager)\r\n";
            sceIoWrite(fd, hdr, strlen(hdr));
            for (int i = 0; i < g_plug_cnt; ++i) {
                char line[160];
                int n = snprintf(line, sizeof(line), "%s, %s, %s\r\n", g_plugs[i].scope, g_plugs[i].path, g_plugs[i].enabled ? "on" : "off");
                if (n > 0) sceIoWrite(fd, line, (size_t)n);
            }
            sceIoClose(fd);
        }
    }
    SceUID f1 = sceIoOpen("ms0:/seplugins/vsh.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); if (f1 >= 0) sceIoClose(f1);
    SceUID f0 = sceIoOpen("ms0:/PSP/SAVEDATA/ARK_01234/PLUGINS.TXT", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); if (f0 >= 0) sceIoClose(f0);
    SceUID f2 = sceIoOpen("ms0:/seplugins/game.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); if (f2 >= 0) sceIoClose(f2);
    sceIoSync("ms0:", 0);
}

static void open_plugin_manager(void) {
    load_all_ark_plugins();
    int cur = 0; char msg[64] = "[Vi-Eck]=Loeschen | [Tri]=3x-Dubletten bereinigen";
    SceCtrlData pad; u32 prev = 0;
    pspDebugScreenClear();
    while (1) {
        pspDebugScreenSetXY(0, 0);
        printf("==================================================================\n");
        printf("   ARK-5 PLUGIN-MANAGER & DUBLETTEN-CLEANER (%d Eintraege)        \n", g_plug_cnt);
        printf("==================================================================\n");
        printf("  [X] An/Aus  [Vi-Eck] Loeschen  [Tri] 3x-Dubletten bereinigen\n");
        printf("  [START] Speichern & Sync       [O] Zurueck zum Hauptmenue\n");
        printf("------------------------------------------------------------------\n");
        if (g_plug_cnt == 0) printf("\n  Keine Plugin-Eintraege gefunden.\n");
        else {
            int start = (cur >= 14) ? (cur - 13) : 0;
            for (int i = start; i < g_plug_cnt && i < start + 14; ++i) {
                const char *fn = strrchr(g_plugs[i].path, '/'); fn = fn ? (fn + 1) : g_plugs[i].path;
                printf(" %s [%-3s] %-7s %-26.26s %s (%dKB)   \n", (i == cur) ? ">>" : "  ", g_plugs[i].enabled ? "AN" : "AUS", g_plugs[i].scope, fn, g_plugs[i].exists ? "[OK]" : "[FEHLT!]", g_plugs[i].size_kb);
            }
        }
        printf("\n------------------------------------------------------------------\n  Status: %-56.56s\n", msg);
        sceCtrlReadBufferPositive(&pad, 1); u32 pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (pr & PSP_CTRL_CIRCLE) { pspDebugScreenClear(); return; }
        if (g_plug_cnt > 0) {
            if (pr & PSP_CTRL_UP)   cur = (cur + g_plug_cnt - 1) % g_plug_cnt;
            if (pr & PSP_CTRL_DOWN) cur = (cur + 1) % g_plug_cnt;
            if (pr & PSP_CTRL_CROSS) { g_plugs[cur].enabled ^= 1; snprintf(msg, sizeof(msg), "Status: %s ([START] zum Speichern)", g_plugs[cur].enabled ? "AN" : "AUS"); }
            if (pr & PSP_CTRL_SQUARE) {
                const char *fn = strrchr(g_plugs[cur].path, '/'); char dn[32]; snprintf(dn, 32, "%s", fn ? fn + 1 : g_plugs[cur].path);
                for (int k = cur; k + 1 < g_plug_cnt; ++k) g_plugs[k] = g_plugs[k + 1];
                g_plug_cnt--; if (cur >= g_plug_cnt && cur > 0) cur--;
                save_clean_ark_plugins(); pspDebugScreenClear(); snprintf(msg, sizeof(msg), "Geloescht: %s", dn);
            }
            if (pr & PSP_CTRL_TRIANGLE) { int r = deduplicate_plugins(); if (cur >= g_plug_cnt && cur > 0) cur--; save_clean_ark_plugins(); pspDebugScreenClear(); snprintf(msg, sizeof(msg), "%d doppelte Eintraege entfernt!", r); }
            if (pr & PSP_CTRL_START) { save_clean_ark_plugins(); snprintf(msg, sizeof(msg), "Alle ARK-5 Plugin-Dateien gespeichert!"); }
        }
        sceDisplayWaitVblankStart();
    }
}
#endif
