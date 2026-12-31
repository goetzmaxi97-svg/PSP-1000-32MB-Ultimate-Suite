extern volatile int g_llmpst_infer_busy;
#include <pspthreadman.h>
#include <psppower.h>
#include <math.h>
#include "psp_knowledge.h"
#include <pspiofilemgr.h>
#include <psppower.h>
#include <psprtc.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct __attribute__((packed)) {
    char keys[64];
    unsigned int offset;
    unsigned int length;
} KnowledgeEntry;

#define MAX_WDB_CACHE 2400
static KnowledgeEntry wdb_cache[MAX_WDB_CACHE];
static unsigned int wdb_count = 0;
static SceUID wdb_fd = -1;
static int wdb_init_done = 0;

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

static void ensure_wdb_index(void) {
    if (wdb_init_done) return;
    wdb_init_done = 1;

    const char *paths[4] = {
        "wissen.bin",
        "ms0:/PSP/GAME/PSP-KI-Assistent-DE/wissen.bin",
        "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin",
        "ms0:/PSP/GAME/CAT_02_PSPKIAssistent/wissen.bin"
    };
    for (int i = 0; i < 4; ++i) {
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

static int handle_user_memory(const char *query, const char *q_norm, char *out, size_t max_len) {
    if (strncmp(q_norm, "merke:", 6) == 0 || strncmp(q_norm, "lerne:", 6) == 0) {
        const char *body = query + 6;
        while (*body == ' ') body++;
        const char *eq = strchr(body, '=');
        if (!eq) eq = strstr(body, "->");
        if (eq && eq > body) {
            char q_part[96], a_part[256];
            size_t ql = (size_t)(eq - body);
            if (ql >= sizeof(q_part)) ql = sizeof(q_part) - 1;
            memcpy(q_part, body, ql);
            q_part[ql] = '\0';
            while (ql > 0 && q_part[ql - 1] == ' ') q_part[--ql] = '\0';

            const char *ap = (*eq == '=') ? (eq + 1) : (eq + 2);
            while (*ap == ' ') ap++;
            snprintf(a_part, sizeof(a_part), "%s", ap);

            char k_norm[96];
            to_lower_ascii(q_part, k_norm, sizeof(k_norm));

            SceUID fd = sceIoOpen("user_wissen.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
            if (fd < 0) fd = sceIoOpen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/user_wissen.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
            if (fd >= 0) {
                char line[368];
                int n = snprintf(line, sizeof(line), "%s|%s\n", k_norm, a_part);
                if (n > 0) sceIoWrite(fd, line, (size_t)n);
                sceIoClose(fd);
                snprintf(out, max_len, "Gemerkt! Wenn du nach '%s' fragst, antworte ich ab sofort: %s", q_part, a_part);
                return 1;
            }
        }
        snprintf(out, max_len, "Nutze zum Speichern das Format: Merke: Deine Frage = Deine Antwort");
        return 1;
    }

    SceUID fd = sceIoOpen("user_wissen.txt", PSP_O_RDONLY, 0777);
    if (fd < 0) fd = sceIoOpen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/user_wissen.txt", PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        static char ubuf[4096];
        int rd = sceIoRead(fd, ubuf, sizeof(ubuf) - 1);
        sceIoClose(fd);
        if (rd > 0) {
            ubuf[rd] = '\0';
            char *line = ubuf;
            while (line && *line) {
                char *nl = strchr(line, '\n');
                if (nl) *nl = '\0';
                char *sep = strchr(line, '|');
                if (sep) {
                    *sep = '\0';
                    if (strlen(line) >= 3 && strstr(q_norm, line) != NULL) {
                        snprintf(out, max_len, "%s", sep + 1);
                        return 1;
                    }
                }
                line = nl ? (nl + 1) : NULL;
            }
        }
    }
    return 0;
}

static int try_live_system_or_math(const char *q_norm, char *out, size_t max_len) {
    if (strstr(q_norm, "akku") || strstr(q_norm, "batterie") || (strstr(q_norm, "spannung") && strstr(q_norm, "psp"))) {
        int pct = scePowerGetBatteryLifePercent();
        int mv  = scePowerGetBatteryVolt();
        int tmp = scePowerGetBatteryTemp();
        int chg = scePowerIsBatteryCharging();
        snprintf(out, max_len, "PSP-Akku Live-Status: %d%% Ladung | %d mV Spannung | %d Grad C | Status: %s.",
                 pct, mv, tmp, chg ? "Wird geladen" : "Akkubetrieb");
        return 1;
    }
    if ((strstr(q_norm, "takt") || strstr(q_norm, "cpu")) && (strstr(q_norm, "psp") || strstr(q_norm, "mhz"))) {
        int cpu = scePowerGetCpuClockFrequency();
        int bus = scePowerGetBusClockFrequency();
        snprintf(out, max_len, "PSP-1000 Systemtakt: CPU %d MHz | BUS %d MHz | Wissensbank: %u Eintraege aktiv.",
                 cpu, bus, wdb_count);
        return 1;
    }
    if (strstr(q_norm, "uhrzeit") || strstr(q_norm, "wie spaet") || strstr(q_norm, "datum")) {
        ScePspDateTime t;
        if (sceRtcGetCurrentClock(&t, 0) == 0) {
            snprintf(out, max_len, "Aktuelle PSP-Systemzeit: %02d:%02d:%02d Uhr am %02d.%02d.%04d.",
                     t.hour, t.minute, t.second, t.day, t.month, t.year);
            return 1;
        }
    }
    if (strstr(q_norm, "wellenlaenge") && strstr(q_norm, "mhz")) {
        const char *p = q_norm;
        while (*p && !isdigit((unsigned char)*p)) p++;
        if (*p) {
            float mhz = strtof(p, NULL);
            if (mhz > 0.1f) {
                float lam = 299.792458f / mhz;
                snprintf(out, max_len, "Bei %.3f MHz betraegt die Wellenlaenge Lambda = %.3f Meter (Halbwellendipol: %.3f m).",
                         mhz, lam, lam * 0.5f);
                return 1;
            }
        }
    }
    const char *pct_pos = strstr(q_norm, "% von ");
    if (pct_pos) {
        const char *p1 = pct_pos;
        while (p1 > q_norm && (isdigit((unsigned char)p1[-1]) || p1[-1] == '.')) p1--;
        float pct_v = strtof(p1, NULL);
        float base_v = strtof(pct_pos + 6, NULL);
        if (base_v != 0.0f) {
            snprintf(out, max_len, "%.2f%% von %.2f ergeben exakt %.2f.", pct_v, base_v, (pct_v / 100.0f) * base_v);
            return 1;
        }
    }
    if (strstr(q_norm, "ps in kw") || strstr(q_norm, "kw in ps")) {
        const char *p = q_norm;
        while (*p && !isdigit((unsigned char)*p)) p++;
        if (*p) {
            float val = strtof(p, NULL);
            if (strstr(q_norm, "ps in kw")) snprintf(out, max_len, "%.1f PS entsprechen %.2f Kilowatt (kW).", val, val * 0.735499f);
            else snprintf(out, max_len, "%.1f kW entsprechen %.1f PS (Pferdestaerken).", val, val * 1.35962f);
            return 1;
        }
    }
    if (strstr(q_norm, "celsius in fahrenheit") || strstr(q_norm, "fahrenheit in celsius")) {
        const char *p = q_norm;
        while (*p && !isdigit((unsigned char)*p) && *p != '-') p++;
        if (*p) {
            float val = strtof(p, NULL);
            if (strstr(q_norm, "celsius in fahrenheit")) snprintf(out, max_len, "%.1f Grad Celsius sind %.1f Grad Fahrenheit.", val, val * 1.8f + 32.0f);
            else snprintf(out, max_len, "%.1f Grad Fahrenheit sind %.1f Grad Celsius.", val, (val - 32.0f) / 1.8f);
            return 1;
        }
    }
    const char *v_pos = strchr(q_norm, 'v');
    const char *a_pos = strchr(q_norm, 'a');
    if (v_pos && a_pos && v_pos > q_norm && a_pos > v_pos && isdigit((unsigned char)v_pos[-1]) && isdigit((unsigned char)a_pos[-1])) {
        const char *pv = v_pos; while (pv > q_norm && (isdigit((unsigned char)pv[-1]) || pv[-1] == '.')) pv--;
        const char *pa = a_pos; while (pa > v_pos && (isdigit((unsigned char)pa[-1]) || pa[-1] == '.')) pa--;
        float u = strtof(pv, NULL), i = strtof(pa, NULL);
        if (u > 0.0f && i > 0.0f) {
            snprintf(out, max_len, "Bei %.2f V und %.2f A betraegt die Leistung %.2f Watt und der Widerstand %.2f Ohm.", u, i, u * i, u / i);
            return 1;
        }
    }
    const char *p = q_norm;
    while (*p && !isdigit((unsigned char)*p)) p++;
    if (*p) {
        char *op = NULL;
        float x = strtof(p, &op);
        while (op && *op == ' ') op++;
        if (op && (*op == '+' || *op == '-' || *op == '*' || *op == '/')) {
            char sign = *op++;
            while (*op == ' ') op++;
            if (isdigit((unsigned char)*op)) {
                float y = strtof(op, NULL);
                float res = (sign == '+') ? (x + y) : ((sign == '-') ? (x - y) : ((sign == '*') ? (x * y) : (y != 0.0f ? x / y : 0.0f)));
                snprintf(out, max_len, "Ergebnis: %.4g %c %.4g = %.4f", x, sign, y, res);
                return 1;
            }
        }
    }
    return 0;
}

static const char *map_synonym(const char *w) {
    if (strcmp(w, "servus") == 0 || strcmp(w, "moin") == 0 || strcmp(w, "hi") == 0 || strcmp(w, "hey") == 0) return "hallo";
    if (strcmp(w, "merci") == 0 || strcmp(w, "thx") == 0 || strcmp(w, "super") == 0 || strcmp(w, "passt") == 0) return "danke";
    if (strcmp(w, "foto") == 0 || strcmp(w, "screen") == 0 || strcmp(w, "bildschirmfoto") == 0 || strcmp(w, "bild") == 0) return "screenshot";
    if (strcmp(w, "saft") == 0 || strcmp(w, "batt") == 0 || strcmp(w, "ladung") == 0) return "akku";
    if (strcmp(w, "speed") == 0 || strcmp(w, "tempo") == 0 || strcmp(w, "mhz") == 0 || strcmp(w, "uebertakten") == 0) return "cpu";
    if (strcmp(w, "drift") == 0 || strcmp(w, "stick") == 0 || strcmp(w, "analogstick") == 0) return "kalibrieren";
    if (strcmp(w, "wifi") == 0 || strcmp(w, "internet") == 0 || strcmp(w, "router") == 0 || strcmp(w, "netz") == 0) return "wlan";
    if (strcmp(w, "stimme") == 0 || strcmp(w, "katja") == 0 || strcmp(w, "conrad") == 0 || strcmp(w, "sprache") == 0) return "tts";
    if (strcmp(w, "fernbedienung") == 0 || strcmp(w, "irda") == 0 || strcmp(w, "infrarot") == 0) return "flipper";
    if (strcmp(w, "karte") == 0 || strcmp(w, "sd") == 0 || strcmp(w, "exfat") == 0) return "flash";
    if (strcmp(w, "stromstaerke") == 0 || strcmp(w, "ampere") == 0 || strcmp(w, "milliampere") == 0) return "strom";
    if (strcmp(w, "volt") == 0 || strcmp(w, "millivolt") == 0) return "spannung";
    if (strcmp(w, "laptop") == 0 || strcmp(w, "rechner") == 0 || strcmp(w, "pc") == 0) return "computer";
    if (strcmp(w, "batterie") == 0 || strcmp(w, "zellspannung") == 0) return "akku";
    if (strcmp(w, "gipfel") == 0 || strcmp(w, "gebirge") == 0) return "berg";
    if (strcmp(w, "konsole") == 0 || strcmp(w, "playstation") == 0 || strcmp(w, "psp1000") == 0 || strcmp(w, "psp1001") == 0) return "psp";
    if (strcmp(w, "radio") == 0 || strcmp(w, "amateurfunk") == 0 || strcmp(w, "empfaenger") == 0) return "funk";
    if (strcmp(w, "speicherkarte") == 0 || strcmp(w, "memorystick") == 0) return "flash";
    if (strcmp(w, "arbeitsspeicher") == 0 || strcmp(w, "hauptspeicher") == 0) return "ram";
    if (strcmp(w, "prozessor") == 0 || strcmp(w, "takt") == 0 || strcmp(w, "taktfrequenz") == 0) return "cpu";
    if (strcmp(w, "grafikchip") == 0 || strcmp(w, "grafikkarte") == 0) return "gpu";
    if (strcmp(w, "fluss") == 0 || strcmp(w, "muendung") == 0) return "inn";
    if (strcmp(w, "benchmark") == 0 || strcmp(w, "firestrike") == 0 || strcmp(w, "timespy") == 0) return "3dmark";
    return w;
}

static int trigram_bonus(const char *word, const char *keys) {
    size_t wl = strlen(word);
    if (wl < 4) return 0;
    int hits = 0;
    char bg[4] = { 0, 0, 0, 0 };
    for (size_t i = 0; i + 2 < wl; ++i) {
        bg[0] = word[i]; bg[1] = word[i + 1]; bg[2] = word[i + 2];
        if (strstr(keys, bg) != NULL) hits++;
    }
    return (hits >= (int)(wl - 3)) ? 3 : 0;
}

static int try_suite_live_files(const char *q_norm, char *out, size_t max_len) {
    if (strstr(q_norm, "waveos") || strstr(q_norm, "lied") || strstr(q_norm, "song") || strstr(q_norm, "musik laeuft")) {
        SceUID fd = sceIoOpen("ms0:/MUSIC/waveos_now.txt", PSP_O_RDONLY, 0777);
        if (fd >= 0) {
            char buf[128] = {0};
            int r = sceIoRead(fd, buf, sizeof(buf) - 1);
            sceIoClose(fd);
            if (r > 1) {
                for (int i = 0; i < r; ++i) if (buf[i] == '\r' || buf[i] == '\n') buf[i] = ' ';
                snprintf(out, max_len, "In WaveOS laeuft aktuell: %s", buf);
                return 1;
            }
        }
        snprintf(out, max_len, "Aktuell ist kein laufender Titel von WaveOS auf der Speicherkarte hinterlegt.");
        return 1;
    }
    if (strstr(q_norm, "3dmark score") || strstr(q_norm, "letzter benchmark") || strstr(q_norm, "benchmark ergebnis")) {
        SceUID fd = sceIoOpen("ms0:/3DMARK_RESULT.CSV", PSP_O_RDONLY, 0777);
        if (fd >= 0) {
            char buf[160] = {0};
            int r = sceIoRead(fd, buf, sizeof(buf) - 1);
            sceIoClose(fd);
            if (r > 2) {
                for (int i = 0; i < r; ++i) if (buf[i] == '\r' || buf[i] == '\n') buf[i] = ' ';
                snprintf(out, max_len, "Dein letztes gespeichertes 3DMark-Ergebnis lautet: %s", buf);
                return 1;
            }
        }
        snprintf(out, max_len, "Es liegt noch kein gespeichertes 3DMark-Ergebnis vor. Starte zuerst einen Durchlauf in 3DMark.");
        return 1;
    }
    return 0;
}

static int try_engineering_calc(const char *q_norm, char *out, size_t max_len) {
    const char *d = q_norm;
    while (*d && !isdigit((unsigned char)*d)) d++;
    if (!*d) return 0;
    float val = strtof(d, NULL);
    if (val <= 0.0f) return 0;

    if ((strstr(q_norm, "antenne") || strstr(q_norm, "wellenlaenge") || strstr(q_norm, "dipol")) && strstr(q_norm, "mhz")) {
        float lam_m = 299.792f / val;
        float q_cm  = (lam_m * 0.25f) * 100.0f;
        float h_cm  = (lam_m * 0.50f) * 100.0f;
        snprintf(out, max_len, "Bei %.2f Megahertz betraegt die Wellenlaenge %.2f Meter. Ein Viertelwellen-Strahler ist %.1f Zentimeter lang und ein Halbwellendipol %.1f Zentimeter.", val, lam_m, q_cm, h_cm);
        return 1;
    }
    if (strstr(q_norm, "led") || strstr(q_norm, "vorwiderstand")) {
        if (val > 3.5f && val <= 48.0f) {
            int r_rot  = (int)((val - 1.8f) / 0.015f + 0.5f);
            int r_blau = (int)((val - 3.2f) / 0.015f + 0.5f);
            snprintf(out, max_len, "An %.1f Volt braucht eine rote LED bei fuenfzehn Milliampere einen Vorwiderstand von %d Ohm und eine blaue oder weisse LED %d Ohm.", val, r_rot, r_blau);
            return 1;
        }
    }
    if (strstr(q_norm, "dezibel") || strstr(q_norm, " db")) {
        float p_fac = powf(10.0f, val / 10.0f);
        float u_fac = powf(10.0f, val / 20.0f);
        snprintf(out, max_len, "%.1f Dezibel entsprechen dem %.2f-fachen Leistungsverhaeltnis und dem %.2f-fachen Spannungsverhaeltnis.", val, p_fac, u_fac);
        return 1;
    }
    if ((strstr(q_norm, "download") || strstr(q_norm, "uebertragung") || strstr(q_norm, "dauer")) && strstr(q_norm, "mb")) {
        const char *d2 = d;
        while (*d2 && (isdigit((unsigned char)*d2) || *d2 == '.')) d2++;
        while (*d2 && !isdigit((unsigned char)*d2)) d2++;
        float mbit = (*d2) ? strtof(d2, NULL) : 50.0f;
        if (mbit > 0.0f) {
            float sec = (val * 8.0f) / mbit;
            snprintf(out, max_len, "%.0f Megabyte dauern bei %.1f Megabit pro Sekunde rund %.1f Sekunden Uebertragungszeit.", val, mbit, sec);
            return 1;
        }
    }
    if (strstr(q_norm, "kmh in ms") || strstr(q_norm, "km/h in m/s")) {
        snprintf(out, max_len, "%.1f Kilometer pro Stunde entsprechen %.2f Metern pro Sekunde.", val, val / 3.6f);
        return 1;
    }
    if (strstr(q_norm, "ms in kmh") || strstr(q_norm, "m/s in km/h")) {
        snprintf(out, max_len, "%.1f Meter pro Sekunde entsprechen %.1f Kilometern pro Stunde.", val, val * 3.6f);
        return 1;
    }
    return 0;
}

static void save_generated_code(const char *path, const char *code) {
    sceIoMkdir("ms0:/CODE", 0777);
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, code, (SceSize)strlen(code));
        sceIoClose(fd);
    }
}

static int try_project_bundle_generator(const char *q_norm, char *out, size_t max_len) {
    if (!strstr(q_norm, "projekt")) return 0;

    if (strstr(q_norm, "psp")) {
        sceIoMkdir("ms0:/CODE", 0777);
        sceIoMkdir("ms0:/CODE/projekt_psp", 0777);
        save_generated_code("ms0:/CODE/projekt_psp/main.c",
            "#include <pspkernel.h>\n#include <pspdebug.h>\n#include <psppower.h>\n"
            "PSP_MODULE_INFO(\"PspProjekt2026\", 0, 1, 0);\n"
            "int main(void) {\n"
            "    pspDebugScreenInit();\n"
            "    pspDebugScreenPrintf(\"PSP-1001 Projekt gestartet! CPU: %d MHz\\n\", scePowerGetCpuClockFrequency());\n"
            "    sceKernelDelayThread(4000000);\n"
            "    sceKernelExitGame();\n"
            "    return 0;\n}\n");
        save_generated_code("ms0:/CODE/projekt_psp/Makefile",
            "TARGET = psp_projekt\nOBJS = main.o\nCFLAGS = -O2 -G0 -Wall\n"
            "LIBS = -lpspdebug -lpspdisplay -lpspge -lpsppower\nEXTRA_TARGETS = EBOOT.PBP\n"
            "PSPSDK = $(shell psp-config --pspsdk-path)\ninclude $(PSPSDK)/lib/build.mak\n");
        save_generated_code("ms0:/CODE/projekt_psp/README.md",
            "# PSP-1001 Homebrew Projekt\nKompilieren im WSL mit: make clean && make\n");
        snprintf(out, max_len, "Komplettes PSP-Homebrew-Projekt erstellt unter ms0:/CODE/projekt_psp/ mit den drei Dateien main.c, Makefile und README.md.");
        return 1;
    }
    if (strstr(q_norm, "web") || strstr(q_norm, "html")) {
        sceIoMkdir("ms0:/CODE", 0777);
        sceIoMkdir("ms0:/CODE/projekt_web", 0777);
        save_generated_code("ms0:/CODE/projekt_web/index.html",
            "<!doctype html><html><head><meta charset=\"utf-8\"><title>PSP Web App</title>"
            "<link rel=\"stylesheet\" href=\"style.css\"></head><body><div class=\"card\">"
            "<h2>PSP-1001 Dashboard</h2><p id=\"info\">Bereit</p></div><script src=\"app.js\"></script></body></html>\n");
        save_generated_code("ms0:/CODE/projekt_web/style.css",
            "body{background:#0b0f17;color:#e2e8f0;font-family:sans-serif;padding:20px}"
            ".card{border:1px solid #38bdf8;border-radius:10px;padding:16px;background:#111827}\n");
        save_generated_code("ms0:/CODE/projekt_web/app.js",
            "document.getElementById('info').textContent = 'System aktiv: ' + new Date().toLocaleTimeString();\n");
        snprintf(out, max_len, "Komplettes Web-Projekt erstellt unter ms0:/CODE/projekt_web/ mit den drei Dateien index.html, style.css und app.js.");
        return 1;
    }
    if (strstr(q_norm, "python")) {
        sceIoMkdir("ms0:/CODE", 0777);
        sceIoMkdir("ms0:/CODE/projekt_python", 0777);
        save_generated_code("ms0:/CODE/projekt_python/main.py",
            "#!/usr/bin/env python3\nimport json\nfrom rf_calc import welle_m\n"
            "cfg = json.load(open('config.json'))\n"
            "print(cfg['name'], '-> 145 MHz Lambda =', round(welle_m(145.0), 3), 'm')\n");
        save_generated_code("ms0:/CODE/projekt_python/rf_calc.py",
            "def welle_m(freq_mhz: float) -> float:\n    return 299.792 / freq_mhz\n");
        save_generated_code("ms0:/CODE/projekt_python/config.json",
            "{\"name\": \"PSP-SDR-Suite\", \"default_mhz\": 145.0, \"sample_rate\": 44100}\n");
        snprintf(out, max_len, "Komplettes Python-Projekt erstellt unter ms0:/CODE/projekt_python/ mit den drei Dateien main.py, rf_calc.py und config.json.");
        return 1;
    }
    if (strstr(q_norm, "android") || strstr(q_norm, "rom")) {
        sceIoMkdir("ms0:/CODE", 0777);
        sceIoMkdir("ms0:/CODE/projekt_android", 0777);
        save_generated_code("ms0:/CODE/projekt_android/flash_all.bat",
            "@echo off\nfastboot flash boot boot.img\nfastboot --disable-verity --disable-verification flash vbmeta vbmeta.img\nfastboot reboot\n");
        save_generated_code("ms0:/CODE/projekt_android/flash_all.sh",
            "#!/usr/bin/env bash\nset -e\nfastboot flash boot boot.img\nfastboot --disable-verity --disable-verification flash vbmeta vbmeta.img\nfastboot reboot\n");
        save_generated_code("ms0:/CODE/projekt_android/BoardConfig_custom.mk",
            "TARGET_ARCH := arm64\nBOARD_BOOTIMAGE_PARTITION_SIZE := 67108864\nBOARD_USES_GENERIC_KERNEL_IMAGE := true\n");
        snprintf(out, max_len, "Komplettes Android-Modding-Paket erstellt unter ms0:/CODE/projekt_android/ mit flash_all.bat, flash_all.sh und BoardConfig_custom.mk.");
        return 1;
    }
    return 0;
}

static int try_code_generator(const char *q_norm, char *out, size_t max_len) {
    int want_code = (strstr(q_norm, "schreibe") || strstr(q_norm, "erstelle") ||
                     strstr(q_norm, "generiere") || strstr(q_norm, "code") ||
                     strstr(q_norm, "script") || strstr(q_norm, "skript") ||
                     strstr(q_norm, "beispiel"));
    if (!want_code) return 0;

    if (strstr(q_norm, "python") || strstr(q_norm, ".py")) {
        const char *py =
            "#!/usr/bin/env python3\n"
            "import math\n\n"
            "def berechne_ohm(u_volt, i_amp):\n"
            "    r = u_volt / i_amp\n"
            "    p = u_volt * i_amp\n"
            "    return r, p\n\n"
            "if __name__ == '__main__':\n"
            "    r, p = berechne_ohm(12.0, 1.5)\n"
            "    print(f'Widerstand: {r:.2f} Ohm | Leistung: {p:.2f} Watt')\n";
        save_generated_code("ms0:/CODE/script.py", py);
        snprintf(out, max_len, "Ich habe dir ein lauffaehiges Python-Skript geschrieben und unter ms0:/CODE/script.py gespeichert:\n%s", py);
        return 1;
    }
    if (strstr(q_norm, "psp") && (strstr(q_norm, "c ") || strstr(q_norm, "c-code") || strstr(q_norm, "programm"))) {
        const char *c_code =
            "#include <pspkernel.h>\n"
            "#include <pspdebug.h>\n"
            "PSP_MODULE_INFO(\"MeinPSPApp\", 0, 1, 0);\n"
            "int main(void) {\n"
            "    pspDebugScreenInit();\n"
            "    pspDebugScreenPrintf(\"Hallo von der PSP-1001!\\n\");\n"
            "    sceKernelDelayThread(3000000);\n"
            "    sceKernelExitGame();\n"
            "    return 0;\n"
            "}\n";
        save_generated_code("ms0:/CODE/main.c", c_code);
        snprintf(out, max_len, "Ich habe dir ein natives PSP-C-Programm geschrieben und als ms0:/CODE/main.c gespeichert:\n%s", c_code);
        return 1;
    }
    if (strstr(q_norm, "bash") || strstr(q_norm, "shell") || strstr(q_norm, ".sh")) {
        const char *sh =
            "#!/usr/bin/env bash\n"
            "set -e\n"
            "SRC=\"$1\"\n"
            "DST=\"backup_$(date +%Y%m%d_%H%M).tar.gz\"\n"
            "tar -czf \"$DST\" \"$SRC\"\n"
            "echo \"Backup erstellt: $DST\"\n";
        save_generated_code("ms0:/CODE/auto.sh", sh);
        snprintf(out, max_len, "Ich habe dir ein Linux-Bash-Backup-Skript geschrieben und als ms0:/CODE/auto.sh gespeichert:\n%s", sh);
        return 1;
    }
    if (strstr(q_norm, "html") || strstr(q_norm, "webseite")) {
        const char *html =
            "<!doctype html><html><head><meta charset=\"utf-8\"><title>PSP Portal</title></head>"
            "<body style=\"background:#111;color:#0f0;font-family:sans-serif\">"
            "<h2>PSP-1001 Offline Seite</h2><p>Erstellt vom KI-Assistenten.</p></body></html>\n";
        save_generated_code("ms0:/CODE/index.html", html);
        snprintf(out, max_len, "Ich habe dir eine kompakte HTML-Webseite fuer Tilefinch geschrieben und unter ms0:/CODE/index.html gespeichert:\n%s", html);
        return 1;
    }
    if (strstr(q_norm, "makefile")) {
        const char *mk =
            "TARGET = mein_programm\n"
            "OBJS = main.o\n"
            "CFLAGS = -O2 -G0 -Wall\n"
            "LIBS = -lpspdebug -lpspdisplay -lpspge\n"
            "EXTRA_TARGETS = EBOOT.PBP\n"
            "PSPSDK = $(shell psp-config --pspsdk-path)\n"
            "include $(PSPSDK)/lib/build.mak\n";
        save_generated_code("ms0:/CODE/Makefile", mk);
        snprintf(out, max_len, "Ich habe dir ein fertiges PSP-Makefile geschrieben und unter ms0:/CODE/Makefile gespeichert:\n%s", mk);
        return 1;
    }
    return 0;
}

static int try_code_file_viewer(const char *q_norm, char *out, size_t max_len) {
    if (strstr(q_norm, "meine scripts") || strstr(q_norm, "meine skripte") || strstr(q_norm, "code ordner")) {
        SceUID dfd = sceIoDopen("ms0:/CODE");
        if (dfd < 0) { snprintf(out, max_len, "Der Ordner ms0:/CODE existiert noch nicht."); return 1; }
        SceIoDirent ent; memset(&ent, 0, sizeof(ent));
        char list[420] = "Gespeicherte Dateien in ms0:/CODE/: "; int cnt = 0;
        while (sceIoDread(dfd, &ent) > 0) {
            if (ent.d_name[0] == '.') continue;
            if (strlen(list) + strlen(ent.d_name) + 4 < sizeof(list)) {
                if (cnt > 0) strcat(list, ", ");
                strcat(list, ent.d_name); cnt++;
            }
        }
        sceIoDclose(dfd);
        snprintf(out, max_len, "%s", cnt ? list : "Im Ordner ms0:/CODE liegen noch keine Dateien.");
        return 1;
    }
    if (strstr(q_norm, "zeige code") || strstr(q_norm, "lese code") || strstr(q_norm, "zeige projekt")) {
        const char *tp = "ms0:/CODE/script.py";
        if (strstr(q_norm, "projekt psp")) tp = "ms0:/CODE/projekt_psp/main.c";
        else if (strstr(q_norm, "projekt web")) tp = "ms0:/CODE/projekt_web/index.html";
        else if (strstr(q_norm, "projekt python")) tp = "ms0:/CODE/projekt_python/main.py";
        else if (strstr(q_norm, "projekt android")) tp = "ms0:/CODE/projekt_android/flash_all.bat";
        else if (strstr(q_norm, "psp") || strstr(q_norm, "main.c")) tp = "ms0:/CODE/main.c";
        else if (strstr(q_norm, "bash") || strstr(q_norm, ".sh")) tp = "ms0:/CODE/auto.sh";
        else if (strstr(q_norm, "html")) tp = "ms0:/CODE/index.html";
        else if (strstr(q_norm, "makefile")) tp = "ms0:/CODE/Makefile";
        SceUID fd = sceIoOpen(tp, PSP_O_RDONLY, 0777);
        if (fd < 0) { snprintf(out, max_len, "Datei %s wurde noch nicht erzeugt.", tp); return 1; }
        char buf[420] = {0}; int r = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd);
        if (r > 0) { snprintf(out, max_len, "Inhalt von %s:\n%s", tp, buf); return 1; }
    }
    return 0;
}

typedef struct {
    const char *q;
    char correct;
    const char *explain;
} QuizItem;

static const QuizItem QUIZ_BANK[15] = {
    { "Frage 1: Welcher Vorwiderstand passt fuer eine rote LED (1,8V) an 5V bei 15mA? A) 50 Ohm  B) 220 Ohm  C) 1000 Ohm", 'b', "Richtig ist B: (5V - 1,8V) / 0,015A ergibt rund 213 Ohm, also 220 Ohm." },
    { "Frage 2: Auf welcher Frequenz senden Flugzeuge ADS-B? A) 108 MHz  B) 433 MHz  C) 1090 MHz", 'c', "Richtig ist C: 1090 MHz AM ist die weltweite ADS-B-Frequenz." },
    { "Frage 3: Welches C-Schluesselwort schuetzt Hardware-Register vor Wegoptimierung? A) static  B) volatile  C) extern", 'b', "Richtig ist B: volatile erzwingt jedes Mal einen echten Speicherzugriff." },
    { "Frage 4: Welcher Squawk-Code steht fuer allgemeinen Luftnotfall? A) 7500  B) 7600  C) 7700", 'c', "Richtig ist C: 7700 ist Luftnotfall, 7600 Funkausfall, 7500 Entfuehrung." },
    { "Frage 5: Welche Fluesse treffen bei Haiming zusammen? A) Inn & Salzach  B) Donau & Isar  C) Lech & Wertach", 'a', "Richtig ist A: Bei Haiming muendet die Salzach in den Inn." },
    { "Frage 6: Womit flasht man einen BIOS-Chip direkt auf dem Board? A) HDMI-Kabel  B) CH341A SPI-Flasher  C) RJ45-Stecker", 'b', "Richtig ist B: Mit einem CH341A SPI-Programmiergeraet." },
    { "Frage 7: Welche Android-Partition speichert Verified-Boot-Pruefsummen? A) cache  B) vbmeta  C) persist", 'b', "Richtig ist B: Die Partition vbmeta prueft Boot und System." },
    { "Frage 8: Wie lang ist die Burg zu Burghausen? A) 450 Meter  B) 780 Meter  C) 1051 Meter", 'c', "Richtig ist C: Mit 1051 Metern ist sie die laengste Burg der Welt." },
    { "Frage 9: Welcher CPU-Takt ist das Standard-Maximum der PSP-1000? A) 222 MHz  B) 333 MHz  C) 500 MHz", 'b', "Richtig ist B: 333 MHz CPU und 166 MHz Bus." },
    { "Frage 10: Welche Bahnnummer zeigt auf dem Flughafen genau nach Osten (90 Grad)? A) 09  B) 18  C) 27", 'a', "Richtig ist A: 90 Grad geteilt durch 10 ergibt Bahn 09." },
    { "Frage 11: Was speichert Little Endian an der kleinsten Adresse? A) Hoechstes Byte  B) Niederwertigstes Byte  C) Pruefsumme", 'b', "Richtig ist B: Das niederwertigste Byte steht zuerst." },
    { "Frage 12: Welche Ladeschlussspannung hat ein normaler Li-Ion-Akku? A) 3,2 Volt  B) 4,2 Volt  C) 5,5 Volt", 'b', "Richtig ist B: 4,20 Volt pro Zelle ist die volle Ladeschlussspannung." },
    { "Frage 13: Wofuer steht QNH im Cockpit? A) Windgeschwindigkeit  B) Lokaler Luftdruck auf Meereshoehe  C) Treibstoffmenge", 'b', "Richtig ist B: QNH kalibriert den Hoehenmesser auf die Platzhoehe." },
    { "Frage 14: Welcher Befehl listet verbundene Android-Geraete per USB auf? A) adb devices  B) fastboot boot  C) git status", 'a', "Richtig ist A: adb devices zeigt alle verbundenen Geraete." },
    { "Frage 15: Wie gross ist der Arbeitsspeicher der PSP-1001? A) 16 MB  B) 32 MB  C) 64 MB", 'b', "Richtig ist B: Die PSP-1000/1001 besitzt 32 Megabyte Hauptspeicher." }
};

static int quiz_active = 0;
static int quiz_idx = 0;
static int quiz_round = 0;
static int quiz_score = 0;

static int try_interactive_quiz(const char *q_norm, char *out, size_t max_len) {
    if (strstr(q_norm, "quiz stop") || strstr(q_norm, "quiz beenden")) {
        quiz_active = 0;
        snprintf(out, max_len, "Quiz beendet! Dein Endstand war %d von %d Punkten.", quiz_score, quiz_round);
        return 1;
    }
    if (strstr(q_norm, "quiz starten") || strstr(q_norm, "pruef mich") || strstr(q_norm, "wissensquiz")) {
        quiz_active = 1;
        quiz_round = 0;
        quiz_score = 0;
        quiz_idx = (quiz_idx + 1) % 15;
        snprintf(out, max_len, "5-Runden-Quiz gestartet! Antworte einfach mit A, B oder C.\n%s", QUIZ_BANK[quiz_idx].q);
        return 1;
    }
    if (quiz_active && strlen(q_norm) <= 3) {
        char ans = 0;
        for (size_t i = 0; q_norm[i]; ++i) {
            if (q_norm[i] == 'a' || q_norm[i] == 'b' || q_norm[i] == 'c') { ans = q_norm[i]; break; }
        }
        if (ans) {
            int ok = (ans == QUIZ_BANK[quiz_idx].correct);
            if (ok) quiz_score++;
            quiz_round++;
            const char *prev_exp = QUIZ_BANK[quiz_idx].explain;
            if (quiz_round >= 5) {
                quiz_active = 0;
                snprintf(out, max_len, "%s %s\nQuiz fertig! Endergebnis: %d von 5 Punkten!",
                         ok ? "Stark, richtig!" : "Knapp daneben!", prev_exp, quiz_score);
                return 1;
            }
            quiz_idx = (quiz_idx + 1) % 15;
            snprintf(out, max_len, "%s %s\nStand %d/%d Punkte. Naechste: %s",
                     ok ? "Richtig!" : "Leider falsch!", prev_exp, quiz_score, quiz_round, QUIZ_BANK[quiz_idx].q);
            return 1;
        }
    }
    return 0;
}

static int search_wissen_bin(const char *query, char *out, size_t max_len, int min_score) {
    if (!query || !query[0] || !out || max_len < 16) return 0;
    ensure_wdb_index();

    char q_norm[256];
    to_lower_ascii(query, q_norm, sizeof(q_norm));

    if (handle_user_memory(query, q_norm, out, max_len)) return 1;
    if (try_suite_live_files(q_norm, out, max_len)) return 1;
    if (try_interactive_quiz(q_norm, out, max_len)) return 1;
    if (try_code_file_viewer(q_norm, out, max_len)) return 1;
    if (try_project_bundle_generator(q_norm, out, max_len)) return 1;
    if (try_code_generator(q_norm, out, max_len)) return 1;
    if (try_engineering_calc(q_norm, out, max_len)) return 1;
    if (try_live_system_or_math(q_norm, out, max_len)) return 1;
    if (wdb_fd < 0 || wdb_count == 0) return 0;

    char q_words[14][24];
    int q_count = 0;
    size_t wi = 0;
    for (size_t i = 0; ; ++i) {
        unsigned char c = (unsigned char)q_norm[i];
        if (isalnum(c)) {
            if (wi + 1 < 24 && q_count < 14) q_words[q_count][wi++] = (char)c;
        } else {
            if (wi >= 3 && q_count < 14) {
                q_words[q_count][wi] = '\0';
                if (strcmp(q_words[q_count], "was") != 0 &&
                    strcmp(q_words[q_count], "wie") != 0 &&
                    strcmp(q_words[q_count], "der") != 0 &&
                    strcmp(q_words[q_count], "die") != 0 &&
                    strcmp(q_words[q_count], "das") != 0 &&
                    strcmp(q_words[q_count], "ist") != 0 &&
                    strcmp(q_words[q_count], "sind") != 0 &&
                    strcmp(q_words[q_count], "und") != 0 &&
                    strcmp(q_words[q_count], "ein") != 0 &&
                    strcmp(q_words[q_count], "eine") != 0 &&
                    strcmp(q_words[q_count], "einen") != 0 &&
                    strcmp(q_words[q_count], "einem") != 0 &&
                    strcmp(q_words[q_count], "einer") != 0 &&
                    strcmp(q_words[q_count], "warum") != 0 &&
                    strcmp(q_words[q_count], "wozu") != 0 &&
                    strcmp(q_words[q_count], "erklaer") != 0 &&
                    strcmp(q_words[q_count], "erklaere") != 0 &&
                    strcmp(q_words[q_count], "funktioniert") != 0 &&
                    strcmp(q_words[q_count], "funktionieren") != 0 &&
                    strcmp(q_words[q_count], "braucht") != 0 &&
                    strcmp(q_words[q_count], "macht") != 0 &&
                    strcmp(q_words[q_count], "bedeutet") != 0 &&
                    strcmp(q_words[q_count], "dient") != 0 &&
                    strcmp(q_words[q_count], "programmieren") != 0 &&
                    strcmp(q_words[q_count], "nutzt") != 0 &&
                    strcmp(q_words[q_count], "fuer") != 0 &&
                    strcmp(q_words[q_count], "ueber") != 0 &&
                    strcmp(q_words[q_count], "durch") != 0 &&
                    strcmp(q_words[q_count], "beim") != 0 &&
                    strcmp(q_words[q_count], "sind") != 0 &&
                    strcmp(q_words[q_count], "wird") != 0) {
                    const char *syn = map_synonym(q_words[q_count]);
                    if (syn != q_words[q_count]) snprintf(q_words[q_count], 24, "%s", syn);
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
        int matched_words = 0;
        for (int w = 0; w < q_count; ++w) {
            if (strcmp(q_words[w], "rechne") == 0 || strcmp(q_words[w], "berechne") == 0) continue;
            size_t wl = strlen(q_words[w]);
            const char *hit = strstr(wdb_cache[idx].keys, q_words[w]);
            if (hit != NULL) {
                int left_ok = (hit == wdb_cache[idx].keys) || !isalnum((unsigned char)hit[-1]);
                int right_ok = !isalnum((unsigned char)hit[wl]);
                if (left_ok && right_ok) score += (int)wl * 3 + 12;
                else if (wl >= 4) score += (int)wl + 2;
                matched_words++;
            } else if (wl >= 6) {
                char stem[8];
                memcpy(stem, q_words[w], 5);
                stem[5] = '\0';
                if (strstr(wdb_cache[idx].keys, stem) != NULL) {
                    score += 4;
                    matched_words++;
                } else {
                    score += trigram_bonus(q_words[w], wdb_cache[idx].keys);
                }
            }
        }
        if (matched_words * 2 < q_count) continue;
        int specific_hits = 0;
        for (int w = 0; w < q_count; ++w) {
            if (strcmp(q_words[w], "amateurfunk") != 0 && strcmp(q_words[w], "lichttechnik") != 0 &&
                strcmp(q_words[w], "heimnetzwerk") != 0 && strcmp(q_words[w], "studio") != 0 &&
                strcmp(q_words[w], "elektronik") != 0 && strcmp(q_words[w], "technik") != 0 &&
                strcmp(q_words[w], "natur") != 0 && strstr(wdb_cache[idx].keys, q_words[w]) != NULL && (strstr(wdb_cache[idx].keys, q_words[w]) == wdb_cache[idx].keys || !isalnum((unsigned char)strstr(wdb_cache[idx].keys, q_words[w])[-1]))) {
                specific_hits++;
            }
        }
        if (specific_hits == 0) continue;
        if (matched_words >= 2) score += matched_words * 5;
        if (matched_words >= 2) score += matched_words * 18;
        if (strncmp(wdb_cache[idx].keys, "was ist ", 8) == 0 || strncmp(wdb_cache[idx].keys, "was bedeutet ", 13) == 0 || strncmp(wdb_cache[idx].keys, "wo ", 3) == 0) {
            score += 25;
            for (int w = 0; w < q_count; ++w) {
                if (strcmp(q_words[w], "amateurfunk") != 0 && strcmp(q_words[w], "lichttechnik") != 0 &&
                    strcmp(q_words[w], "heimnetzwerk") != 0 && strcmp(q_words[w], "studio") != 0 && strcmp(q_words[w], "elektronik") != 0 && strcmp(q_words[w], "technik") != 0) {
                    const char *thit = strstr(wdb_cache[idx].keys, q_words[w]);
                    if (thit && !isalnum((unsigned char)thit[strlen(q_words[w])])) score += 45;
                }
            }
        }
        if (q_count == 2 && matched_words == 2) score += 6;
        if (score > best_score) {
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


/* === AUTONOMER HINTERGRUND-HELFER-AGENT (DAEMON THREAD) === */
static volatile int agent_running = 0;
static volatile int agent_enabled = 1;
static volatile int agent_cycles = 0;
static volatile int agent_inbox_processed = 0;
static volatile int agent_backups_done = 0;
static char agent_last_action[128] = "Bereit (wartet auf Aufgaben in ms0:/INBOX/)";

static void agent_process_inbox(void) {
    sceIoMkdir("ms0:/INBOX", 0777);
    sceIoMkdir("ms0:/INBOX/ERLEDIGT", 0777);
    sceIoMkdir("ms0:/BACKUP_KI", 0777);

    SceUID dfd = sceIoDopen("ms0:/INBOX");
    if (dfd < 0) return;

    SceIoDirent ent;
    memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.') continue;
        if (FIO_S_ISDIR(ent.d_stat.st_mode)) continue;

        char src_path[128], dst_path[160];
        snprintf(src_path, sizeof(src_path), "ms0:/INBOX/%s", ent.d_name);
        snprintf(dst_path, sizeof(dst_path), "ms0:/INBOX/ERLEDIGT/%s", ent.d_name);

        SceUID fd = sceIoOpen(src_path, PSP_O_RDONLY, 0777);
        if (fd >= 0) {
            char buf[512] = {0};
            int r = sceIoRead(fd, buf, sizeof(buf) - 1);
            sceIoClose(fd);
            if (r > 3) {
                SceUID ufd = sceIoOpen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/user_wissen.txt",
                                       PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
                if (ufd >= 0) {
                    if (!strchr(buf, '=')) {
                        char line[600];
                        int n = snprintf(line, sizeof(line), "%s=%s\n", ent.d_name, buf);
                        sceIoWrite(ufd, line, n);
                    } else {
                        sceIoWrite(ufd, buf, r);
                        if (buf[r - 1] != '\n') sceIoWrite(ufd, "\n", 1);
                    }
                    sceIoClose(ufd);
                }
                agent_inbox_processed++;
                snprintf(agent_last_action, sizeof(agent_last_action), "INBOX importiert: %s", ent.d_name);
            }
            sceIoRename(src_path, dst_path);
        }
    }
    sceIoDclose(dfd);
}

static void agent_auto_backup(void) {
    SceUID src = sceIoOpen("ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/user_wissen.txt", PSP_O_RDONLY, 0777);
    if (src >= 0) {
        SceUID dst = sceIoOpen("ms0:/BACKUP_KI/user_wissen_backup.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (dst >= 0) {
            char tmp[512];
            int r;
            while ((r = sceIoRead(src, tmp, sizeof(tmp))) > 0) sceIoWrite(dst, tmp, r);
            sceIoClose(dst);
            agent_backups_done++;
            snprintf(agent_last_action, sizeof(agent_last_action), "Auto-Backup gesichert (Zyklus %d)", agent_cycles);
        }
        sceIoClose(src);
    }
}


static char agent_afu_tip[220] = "Tipp: 145.825 MHz NFM (ISS APRS Packet) oder 4625 kHz USB (UVB-76 Buzzer) im SDR testen!";
static int agent_qso_count = 0;

static void agent_afu_background_tasks(void) {
    /* 1. Zufallstipp aus SDR/freq_lists.csv im Hintergrund aktualisieren */
    SceUID ffd = sceIoOpen("ms0:/SDR/freq_lists.csv", PSP_O_RDONLY, 0777);
    if (ffd >= 0) {
        SceOff sz = sceIoLseek(ffd, 0, PSP_SEEK_END);
        if (sz > 64) {
            SceOff pos = (SceOff)((agent_cycles * 137) % (int)(sz - 60));
            sceIoLseek(ffd, pos, PSP_SEEK_SET);
            char chunk[160] = {0};
            int r = sceIoRead(ffd, chunk, sizeof(chunk) - 1);
            if (r > 10) {
                char *nl = strchr(chunk, '\n');
                if (nl && nl[1]) {
                    char *line = nl + 1;
                    char *nl2 = strchr(line, '\n');
                    if (nl2) *nl2 = '\0';
                    if (strlen(line) > 8) {
                        snprintf(agent_afu_tip, sizeof(agent_afu_tip), "Funk-Tipp aus deiner Liste: %s", line);
                    }
                }
            }
        }
        sceIoClose(ffd);
    }

    /* 2. QSO-Notizen aus ms0:/INBOX/qso*.txt automatisch ins Logbuch ms0:/SDR/qso_log.csv uebernehmen */
    SceUID qfd = sceIoOpen("ms0:/INBOX/qso.txt", PSP_O_RDONLY, 0777);
    if (qfd >= 0) {
        char qbuf[256] = {0};
        int r = sceIoRead(qfd, qbuf, sizeof(qbuf) - 1);
        sceIoClose(qfd);
        if (r > 3) {
            SceUID logf = sceIoOpen("ms0:/SDR/qso_log.csv", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
            if (logf >= 0) {
                sceIoWrite(logf, qbuf, r);
                if (qbuf[r - 1] != '\n') sceIoWrite(logf, "\n", 1);
                sceIoClose(logf);
            }
            agent_qso_count++;
            snprintf(agent_last_action, sizeof(agent_last_action), "QSO geloggt (%d gesamt)", agent_qso_count);
            sceIoRename("ms0:/INBOX/qso.txt", "ms0:/INBOX/ERLEDIGT/qso_logged.txt");
        }
    }
}

static int psp_helper_agent_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    while (agent_running) {
        if (agent_enabled && !g_llmpst_infer_busy) {
            agent_cycles++;
            agent_afu_background_tasks();
            agent_process_inbox();
            if ((agent_cycles % 6) == 1) {
                agent_auto_backup();
            }
            int pct = scePowerGetBatteryLifePercent();
            int temp = scePowerGetBatteryTemp();
            if (pct > 0 && pct <= 15) {
                snprintf(agent_last_action, sizeof(agent_last_action), "WARNUNG: Akku niedrig (%d%%)!", pct);
            } else if (temp >= 45) {
                snprintf(agent_last_action, sizeof(agent_last_action), "WARNUNG: Akku warm (%d Grad)!", temp);
            }
        }
        sceKernelDelayThread(5000000); /* Alle 5 Sekunden kooperativ pruefen */
    }
    return 0;
}

static void ensure_agent_started(void) {
    if (agent_running) return;
    agent_running = 1;
    SceUID thid = sceKernelCreateThread("psp_helper_agent", psp_helper_agent_thread, 0x30, 0x4000, PSP_THREAD_ATTR_USER, NULL);
    if (thid >= 0) {
        sceKernelStartThread(thid, 0, NULL);
    }
}

static int copy_file_simple(const char *src, const char *dst) {
    SceUID in = sceIoOpen(src, PSP_O_RDONLY, 0);
    if (in < 0) return 0;
    SceUID out = sceIoOpen(dst, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (out < 0) { sceIoClose(in); return 0; }
    char buf[1024];
    int r;
    while ((r = sceIoRead(in, buf, sizeof(buf))) > 0) sceIoWrite(out, buf, r);
    sceIoClose(in);
    sceIoClose(out);
    return 1;
}

static int try_agent_command(const char *q_norm, char *out, size_t max_len) {
    if (strstr(q_norm, "agent aus") || strstr(q_norm, "agent stop")) {
        agent_enabled = 0;
        snprintf(out, max_len, "Hintergrund-Agent wurde pausiert. Mit 'agent auto' startest du ihn wieder.");
        return 1;
    }
    if (strstr(q_norm, "agent auto") || strstr(q_norm, "agent ein") || strstr(q_norm, "agent starten")) {
        agent_enabled = 1;
        ensure_agent_started();
        snprintf(out, max_len, "Hintergrund-Agent ist aktiv! Er ueberwacht ms0:/INBOX/, erstellt Auto-Backups und prueft Akku & RAM.");
        return 1;
    }
        if (strstr(q_norm, "funk tipp") || strstr(q_norm, "agent tipp") || strstr(q_norm, "qso log")) {
        snprintf(out, max_len, "%s (Geloggte QSOs: %d)", agent_afu_tip, agent_qso_count);
        return 1;
    }
    if (strstr(q_norm, "agent status") || strstr(q_norm, "helfer agent") || strstr(q_norm, "hintergrund agent")) {
        int pct = scePowerGetBatteryLifePercent();
        int mv  = scePowerGetBatteryVolt();
        snprintf(out, max_len,
                 "Helfer-Agent [%s]: %d Zyklen, %d INBOX-Dateien gelernt, %d Backups. Akku: %d%% (%dmV). Letzte Aktion: %s",
                 agent_enabled ? "AKTIV" : "PAUSE", agent_cycles, agent_inbox_processed,
                 agent_backups_done, pct, mv, agent_last_action);
        return 1;
    }
    return 0;
}


static const char *MORSE_AZ[26] = {
    ".-","-...","-.-.","-..",".","..-.","--.","....","..",".---","-.-",".-..","--",
    "-.","---",".--.","--.-",".-.","...","-","..-","...-",".--","-..-","-.--","--.."
};
static const char *MORSE_09[10] = {
    "-----",".----","..---","...--","....-",".....","-....","--...","---..","----."
};

static void generate_cw_wav(const char *msg, const char *wav_path) {
    sceIoMkdir("ms0:/CODE", 0777);
    SceUID fd = sceIoOpen(wav_path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;

    /* 22050 Hz Mono 16-bit WAV Header (Platzhalter) */
    unsigned char hdr[44] = {
        'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ',
        16,0,0,0, 1,0, 1,0, 0x22,0x56,0,0, 0x44,0xAC,0,0, 2,0, 16,0,
        'd','a','t','a', 0,0,0,0
    };
    sceIoWrite(fd, hdr, 44);

    const int sr = 22050;
    const int dit = sr / 15; /* ~18 WpM */
    short buf[2048];
    unsigned int total_bytes = 0;

    for (size_t i = 0; msg[i] && i < 64; ++i) {
        char c = msg[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        const char *pat = NULL;
        if (c >= 'A' && c <= 'Z') pat = MORSE_AZ[c - 'A'];
        else if (c >= '0' && c <= '9') pat = MORSE_09[c - '0'];
        else if (c == '/') pat = "-..-.";
        else if (c == ' ') {
            memset(buf, 0, sizeof(buf));
            for (int z = 0; z < dit * 4; z += 1024) {
                int chunk = (dit * 4 - z > 1024) ? 1024 : (dit * 4 - z);
                sceIoWrite(fd, buf, chunk * 2);
                total_bytes += chunk * 2;
            }
            continue;
        }
        if (!pat) continue;
        for (size_t k = 0; pat[k]; ++k) {
            int len = (pat[k] == '-') ? (dit * 3) : dit;
            for (int s = 0; s < len; s += 1024) {
                int chunk = (len - s > 1024) ? 1024 : (len - s);
                for (int n = 0; n < chunk; ++n) {
                    float t = (float)(s + n) / (float)sr;
                    buf[n] = (short)(14000.0f * sinf(6.2831853f * 700.0f * t));
                }
                sceIoWrite(fd, buf, chunk * 2);
                total_bytes += chunk * 2;
            }
            memset(buf, 0, sizeof(buf));
            sceIoWrite(fd, buf, dit * 2);
            total_bytes += dit * 2;
        }
        memset(buf, 0, sizeof(buf));
        sceIoWrite(fd, buf, dit * 4);
        total_bytes += dit * 4;
    }

    unsigned int riff_sz = total_bytes + 36;
    sceIoLseek(fd, 4, PSP_SEEK_SET);  sceIoWrite(fd, &riff_sz, 4);
    sceIoLseek(fd, 40, PSP_SEEK_SET); sceIoWrite(fd, &total_bytes, 4);
    sceIoClose(fd);
}

static int try_afu_tools(const char *q_norm, char *out, size_t max_len) {
    if (strncmp(q_norm, "cw ", 3) == 0 && strlen(q_norm) > 3) {
        const char *txt = q_norm + 3;
        generate_cw_wav(txt, "ms0:/CODE/cw_bake.wav");
        snprintf(out, max_len, "Morse-Bake (700 Hz, 18 WpM) fuer '%s' erzeugt und unter ms0:/CODE/cw_bake.wav gespeichert!", txt);
        return 1;
    }
    if (strstr(q_norm, "locator ")) {
        const char *p = strstr(q_norm, "locator ") + 8;
        while (*p == ' ') p++;
        if (strlen(p) >= 4) {
            char f0 = (p[0] >= 'a' && p[0] <= 'z') ? (p[0] - 32) : p[0];
            char f1 = (p[1] >= 'a' && p[1] <= 'z') ? (p[1] - 32) : p[1];
            if (f0 >= 'A' && f0 <= 'R' && f1 >= 'A' && f1 <= 'R' && p[2] >= '0' && p[2] <= '9' && p[3] >= '0' && p[3] <= '9') {
                float lon = -180.0f + (f0 - 'A') * 20.0f + (p[2] - '0') * 2.0f + 1.0f;
                float lat = -90.0f  + (f1 - 'A') * 10.0f + (p[3] - '0') * 1.0f + 0.5f;
                snprintf(out, max_len, "Maidenhead-Locator %c%c%c%c entspricht rund %.2f Grad Breite und %.2f Grad Laenge (Mittelpunkt).", f0, f1, p[2], p[3], lat, lon);
                return 1;
            }
        }
    }
    if (strstr(q_norm, "funkhorizont") || strstr(q_norm, "horizont ")) {
        const char *d = q_norm;
        while (*d && !(*d >= '0' && *d <= '9')) d++;
        float h = (*d) ? strtof(d, NULL) : 10.0f;
        if (h > 0.0f) {
            float km = 4.12f * sqrtf(h);
            snprintf(out, max_len, "Bei %.1f Metern Antennenhoehe liegt der UKW-Funkhorizont bei rund %.1f Kilometern (zu einer gleich hohen Gegenstation ca. %.1f km).", h, km, km * 2.0f);
            return 1;
        }
    }
    return 0;
}


static const char *NATO_AZ[26] = {
    "Alfa","Bravo","Charlie","Delta","Echo","Foxtrot","Golf","Hotel","India","Juliett",
    "Kilo","Lima","Mike","November","Oscar","Papa","Quebec","Romeo","Sierra","Tango",
    "Uniform","Victor","Whiskey","X-ray","Yankee","Zulu"
};
static const char *NATO_09[10] = {
    "Null","Eins","Zwei","Drei","Vier","Fuenf","Sechs","Sieben","Acht","Neun"
};

static int try_essential_radio(const char *q_norm, char *out, size_t max_len) {
    if (strncmp(q_norm, "buchstabiere ", 13) == 0 && strlen(q_norm) > 13) {
        const char *w = q_norm + 13;
        char res[440] = "Funk-Alphabet: ";
        for (size_t i = 0; w[i] && i < 24; ++i) {
            char c = w[i];
            if (c >= 'a' && c <= 'z') c -= 32;
            const char *tok = NULL;
            if (c >= 'A' && c <= 'Z') tok = NATO_AZ[c - 'A'];
            else if (c >= '0' && c <= '9') tok = NATO_09[c - '0'];
            else if (c == '/') tok = "Schraegstrich";
            if (tok && strlen(res) + strlen(tok) + 4 < sizeof(res)) {
                if (strlen(res) > 15) strcat(res, " - ");
                strcat(res, tok);
            }
        }
        snprintf(out, max_len, "%s", res);
        return 1;
    }
    if (strcmp(q_norm, "sos") == 0 || strstr(q_norm, "notfunk")) {
        generate_cw_wav("SOS SOS SOS", "ms0:/CODE/sos_notruf.wav");
        snprintf(out, max_len,
                 "NOTFUNK AKTIV: SOS-Morse-WAV gespeichert unter ms0:/CODE/sos_notruf.wav! "
                 "Wichtige Frequenzen: 121.500 MHz AM (Flugnot), 2182 kHz USB (Seenot), 145.500 MHz FM (2m Anruf), 446.00625 MHz (PMR Kanal 1).");
        return 1;
    }
    if (strcmp(q_norm, "qth") == 0) { snprintf(out, max_len, "QTH bedeutet: Mein genauer Standort / geografische Position."); return 1; }
    if (strcmp(q_norm, "qrz") == 0) { snprintf(out, max_len, "QRZ bedeutet: Wer ruft mich? Bitte Rufzeichen nennen."); return 1; }
    if (strcmp(q_norm, "qsl") == 0) { snprintf(out, max_len, "QSL bedeutet: Empfangsbestaetigung (Verstanden / Karte wird gesendet)."); return 1; }
    if (strcmp(q_norm, "qrm") == 0) { snprintf(out, max_len, "QRM bedeutet: Stoerung durch andere Funkstationen oder Elektronik."); return 1; }
    if (strcmp(q_norm, "qrn") == 0) { snprintf(out, max_len, "QRN bedeutet: Atmosphaerische Stoerungen wie Gewitter oder Rauschen."); return 1; }
    if (strcmp(q_norm, "qrp") == 0) { snprintf(out, max_len, "QRP bedeutet: Senden mit geringer Leistung (unter 5 Watt CW / 10 Watt SSB)."); return 1; }
    if (strcmp(q_norm, "qro") == 0) { snprintf(out, max_len, "QRO bedeutet: Sendeleistung erhoehen / Betrieb mit hoher Leistung."); return 1; }
    if (strcmp(q_norm, "qsy") == 0) { snprintf(out, max_len, "QSY bedeutet: Frequenzwechsel auf eine andere Frequenz durchfuehren."); return 1; }
    if (strcmp(q_norm, "qrt") == 0) { snprintf(out, max_len, "QRT bedeutet: Funkbetrieb beenden / Station abschalten."); return 1; }
    if (strcmp(q_norm, "qsb") == 0) { snprintf(out, max_len, "QSB bedeutet: Signalstaerke schwankt (Fading auf der Kurzwelle)."); return 1; }
    if (strcmp(q_norm, "73") == 0)  { snprintf(out, max_len, "73 bedeutet im Funkverkehr: Viele Gruesse!"); return 1; }
    if (strcmp(q_norm, "88") == 0)  { snprintf(out, max_len, "88 bedeutet im Funkverkehr: Liebe und Kuesse!"); return 1; }
    return 0;
}


static int parse_locator_deg(const char *s, float *lat_out, float *lon_out) {
    if (!s || strlen(s) < 4) return 0;
    char f0 = (s[0] >= 'a' && s[0] <= 'z') ? (s[0] - 32) : s[0];
    char f1 = (s[1] >= 'a' && s[1] <= 'z') ? (s[1] - 32) : s[1];
    if (f0 < 'A' || f0 > 'R' || f1 < 'A' || f1 > 'R') return 0;
    if (s[2] < '0' || s[2] > '9' || s[3] < '0' || s[3] > '9') return 0;
    *lon_out = -180.0f + (f0 - 'A') * 20.0f + (s[2] - '0') * 2.0f + 1.0f;
    *lat_out = -90.0f  + (f1 - 'A') * 10.0f + (s[3] - '0') * 1.0f + 0.5f;
    return 1;
}

static int try_dx_tools(const char *q_norm, char *out, size_t max_len) {
    if (strncmp(q_norm, "distanz ", 8) == 0 && strlen(q_norm) >= 17) {
        const char *p1 = q_norm + 8;
        while (*p1 == ' ') p1++;
        const char *p2 = strchr(p1, ' ');
        if (p2) {
            while (*p2 == ' ') p2++;
            float lat1, lon1, lat2, lon2;
            if (parse_locator_deg(p1, &lat1, &lon1) && parse_locator_deg(p2, &lat2, &lon2)) {
                const float deg2rad = 0.0174532925f;
                float rlat1 = lat1 * deg2rad, rlat2 = lat2 * deg2rad;
                float dlat = (lat2 - lat1) * deg2rad, dlon = (lon2 - lon1) * deg2rad;
                float a = sinf(dlat * 0.5f) * sinf(dlat * 0.5f) +
                          cosf(rlat1) * cosf(rlat2) * sinf(dlon * 0.5f) * sinf(dlon * 0.5f);
                float c = 2.0f * atan2f(sqrtf(a), sqrtf(1.0f - a));
                float km = 6371.0f * c;
                float y = sinf(dlon) * cosf(rlat2);
                float x = cosf(rlat1) * sinf(rlat2) - sinf(rlat1) * cosf(rlat2) * cosf(dlon);
                float brg = atan2f(y, x) * 57.2957795f;
                if (brg < 0.0f) brg += 360.0f;
                snprintf(out, max_len, "DX-Berechnung: Entfernung %.0f km | Antennen-Peilung (Azimut) %.0f Grad.", km, brg);
                return 1;
            }
        }
    }
    if (strncmp(q_norm, "prefix ", 7) == 0 || strncmp(q_norm, "rufzeichen ", 11) == 0) {
        const char *c = strchr(q_norm, ' ') + 1;
        while (*c == ' ') c++;
        const char *land = "Unbekanntes Praefix";
        if (strncmp(c, "dl", 2)==0 || strncmp(c, "da", 2)==0 || strncmp(c, "db", 2)==0 || strncmp(c, "dc", 2)==0 || strncmp(c, "dd", 2)==0 || strncmp(c, "df", 2)==0 || strncmp(c, "dg", 2)==0 || strncmp(c, "dh", 2)==0 || strncmp(c, "dj", 2)==0 || strncmp(c, "dk", 2)==0 || strncmp(c, "dm", 2)==0 || strncmp(c, "do", 2)==0 || strncmp(c, "dp", 2)==0 || strncmp(c, "dq", 2)==0 || strncmp(c, "dr", 2)==0) land = "Deutschland (DL/DA-DR)";
        else if (strncmp(c, "oe", 2)==0) land = "Oesterreich (OE)";
        else if (strncmp(c, "hb", 2)==0) land = "Schweiz / Liechtenstein (HB9/HB0)";
        else if (strncmp(c, "yo", 2)==0) land = "Rumaenien (YO)";
        else if (strncmp(c, "ok", 2)==0 || strncmp(c, "ol", 2)==0) land = "Tschechien (OK/OL)";
        else if (strncmp(c, "om", 2)==0) land = "Slowakei (OM)";
        else if (strncmp(c, "sp", 2)==0 || strncmp(c, "sq", 2)==0) land = "Polen (SP/SQ)";
        else if (strncmp(c, "ha", 2)==0 || strncmp(c, "hg", 2)==0) land = "Ungarn (HA/HG)";
        else if (strncmp(c, "pa", 2)==0 || strncmp(c, "pd", 2)==0 || strncmp(c, "pe", 2)==0) land = "Niederlande (PA-PI)";
        else if (strncmp(c, "on", 2)==0) land = "Belgien (ON)";
        else if (strncmp(c, "oz", 2)==0) land = "Daenemark (OZ)";
        else if (strncmp(c, "sm", 2)==0 || strncmp(c, "sa", 2)==0) land = "Schweden (SM/SA)";
        else if (strncmp(c, "la", 2)==0) land = "Norwegen (LA)";
        else if (strncmp(c, "oh", 2)==0) land = "Finnland (OH)";
        else if (strncmp(c, "ea", 2)==0) land = "Spanien (EA)";
        else if (strncmp(c, "ct", 2)==0) land = "Portugal (CT)";
        else if (strncmp(c, "ja", 2)==0 || strncmp(c, "jh", 2)==0 || strncmp(c, "jr", 2)==0) land = "Japan (JA-JS)";
        else if (strncmp(c, "vk", 2)==0) land = "Australien (VK)";
        else if (strncmp(c, "zl", 2)==0) land = "Neuseeland (ZL)";
        else if (strncmp(c, "ve", 2)==0 || strncmp(c, "va", 2)==0) land = "Kanada (VE/VA)";
        else if (c[0]=='i') land = "Italien (I)";
        else if (c[0]=='f') land = "Frankreich (F)";
        else if (c[0]=='g' || c[0]=='m') land = "Grossbritannien (G/M)";
        else if (c[0]=='k' || c[0]=='w' || c[0]=='n') land = "USA (K/W/N)";
        snprintf(out, max_len, "Rufzeichen-Zuordnung: %s", land);
        return 1;
    }
    if ((q_norm[0] == 's' && q_norm[1] >= '1' && q_norm[1] <= '9' && strlen(q_norm) <= 5)) {
        int s = q_norm[1] - '0';
        int plus = 0;
        const char *pl = strchr(q_norm, '+');
        if (pl) plus = (int)strtol(pl + 1, NULL, 10);
        float db_rel = (s - 9) * 6.0f + (float)plus;
        float uv = 50.0f * powf(10.0f, db_rel / 20.0f);
        snprintf(out, max_len, "S-Meter S%d%s entspricht auf Kurzwelle (50 Ohm) rund %.2f Mikrovolt (%.0f dB relativ zu S9).",
                 s, plus > 0 ? pl : "", uv, db_rel);
        return 1;
    }
    return 0;
}

int psp_knowledge_lookup(const char *query, char *fact_out, size_t max_len) {
    ensure_agent_started();
    char qn[128] = {0};
    for (size_t i = 0; query[i] && i < 127; ++i) qn[i] = (query[i] >= 'A' && query[i] <= 'Z') ? (query[i] + 32) : query[i];
    if (try_agent_command(qn, fact_out, max_len)) return 1;
    if (try_afu_tools(qn, fact_out, max_len)) return 1;
    if (try_essential_radio(qn, fact_out, max_len)) return 1;
    if (try_dx_tools(qn, fact_out, max_len)) return 1;
    if (strncmp(qn, "erklaer", 7) == 0 || strncmp(qn, "warum ", 6) == 0 || strncmp(qn, "schreib", 7) == 0)
        return 0;
    return search_wissen_bin(query, fact_out, max_len, 18);
}

int psp_knowledge_get_context(const char *query, char *ctx_out, size_t max_len) {
    return search_wissen_bin(query, ctx_out, max_len, 14);
}
