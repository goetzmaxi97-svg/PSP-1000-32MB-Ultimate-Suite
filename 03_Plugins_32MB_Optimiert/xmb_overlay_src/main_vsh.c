#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspiofilemgr.h>
#include <pspaudio.h>
#include <psploadexec_kernel.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("PSP_KI_Copilot_Overlay", 0x1000, 1, 4);
PSP_MAIN_THREAD_ATTR(0);

extern int sceDisplaySetBrightness(int level, int unk);
extern int sceCtrlSetButtonMasks(int mask, int type);
__asm__(".set push\n.set noreorder\n.section .rodata.sceResident,\"a\"\n.section .lib.stub,\"wa\",@progbits\n.set pop\n");

static volatile int running = 1;
static int overlay_active = 0;
static int sel_idx = 0;
static int bright_step = 0;
static int voice_male = 0;
static int app_sel = 0;
static int prompt_sel = 0;
static unsigned int wdb_idx = 0;
static int calc_cursor = 0;
static char calc_buf[24] = "";

static char info_line1[80] = "System-KI bereit! [L+R+NOTE] schliesst Overlay.";
static char info_line2[80] = "[X] Ausfuehren | [L/R] Waehlen | [NOTE] Vorlesen";

static const char *quick_prompts[4] = {
    "Analysiere meinen aktuellen PSP-1001 System- und Akkustatus.",
    "Gib mir ein kurzes deutsches Tagesbriefing und einen Technik-Tipp.",
    "Erklaere mir einen spannenden Fakt aus meiner Wissensdatenbank.",
    "Hilf mir mit einem kurzen Spieletipp fuer unterwegs."
};

static const char *quick_labels[4] = {
    "System- & Akku-Analyse",
    "Tagesbriefing & Tipp",
    "Wissens-Impuls (WDB)",
    "Spieletipp unterwegs"
};

static const char *app_names[3] = {
    "PSP-KI-Assistent DE (90M LLM)",
    "Tilefinch 2026 Browser (32MB)",
    "PSPFlipper (IrDA & Wi-Fi)"
};

static const char *app_paths[3] = {
    "ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/EBOOT.PBP",
    "ms0:/PSP/GAME/CAT_01_KI-Assistent/TILEFINCH/EBOOT.PBP",
    "ms0:/PSP/GAME/CAT_Tools & CFW/PSPFlipper/EBOOT.PBP"
};

static const char *menu_items[8] = {
    "1. KI-Quick-Prompt     [< / > Thema | X=An KI senden]",
    "2. CPU/Bus OC-Takt     (333/166 MAX OC Hard-Lock)",
    "3. Nacht-Dimmer        (8% .. 100% Helligkeit)",
    "4. Wissen.bin Browser  [< / > Eintrag | X=Anzeigen]",
    "5. Mini-Taschenrechner [< / > Taste | X=Druecken]",
    "6. TTS-Stimme & Replay [X=Katja/Conrad | START=Last]",
    "7. Screenshot speichern (ms0:/PICTURE/)",
    "8. App-Launcher        [< / > App | X=Starten]"
};

static const char calc_syms[16] = {
    '7','8','9','/','4','5','6','*','1','2','3','-','0','C','=','+'
};

static int k_isalnum(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}
static char k_tolower(unsigned char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
}

static const unsigned char font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40}
};

static void fb_fill_rect(u32 *vram, int buf_w, int x, int y, int w, int h, u32 col) {
    if (!vram) return;
    for (int yy = y; yy < y + h; ++yy) {
        if (yy < 0 || yy >= 272) continue;
        for (int xx = x; xx < x + w; ++xx) {
            if (xx < 0 || xx >= 480) continue;
            vram[yy * buf_w + xx] = col;
        }
    }
}

static void fb_draw_str(u32 *vram, int bw, int x, int y, const char *s, u32 col) {
    if (!vram || !s) return;
    for (int i = 0; s[i]; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 32 || c > 95) c = '?';
        const unsigned char *g = font5x7[c - 32];
        for (int cx = 0; cx < 5; ++cx) {
            for (int cy = 0; cy < 7; ++cy) {
                if (g[cx] & (1 << cy)) {
                    int px = x + i * 6 + cx, py = y + cy;
                    if (px >= 0 && px < 480 && py >= 0 && py < 272) vram[py * bw + px] = col;
                }
            }
        }
    }
}

static void vsh_speak_text(const char *txt) {
    if (!txt || !txt[0]) return;
    const char *p1 = voice_male ? "ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/voice_edge_m.bin"
                                : "ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/voice_edge.bin";
    SceUID fd = sceIoOpen(p1, PSP_O_RDONLY, 0777);
    if (fd < 0) return;

    char magic[4];
    unsigned int cnt = 0;
    if (sceIoRead(fd, magic, 4) != 4 || memcmp(magic, "EDG1", 4) != 0 || sceIoRead(fd, &cnt, 4) != 4 || cnt == 0) {
        sceIoClose(fd); return;
    }

    int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO);
    if (ch < 0) { sceIoClose(fd); return; }

    static short mono[512];
    static short stereo[2048];
    char tok[24];
    size_t ti = 0;

    for (size_t i = 0; ; ++i) {
        unsigned char c = (unsigned char)txt[i];
        if (k_isalnum(c)) {
            if (ti + 1 < sizeof(tok)) tok[ti++] = k_tolower(c);
        } else {
            if (ti > 0) {
                tok[ti] = '\0'; ti = 0;
                int lo = 0, hi = (int)cnt - 1;
                while (lo <= hi) {
                    int mid = (lo + hi) >> 1;
                    char ent[32];
                    sceIoLseek(fd, 8 + (SceOff)mid * 32, PSP_SEEK_SET);
                    if (sceIoRead(fd, ent, 32) != 32) break;
                    ent[23] = '\0';
                    int cmp = strcmp(tok, ent);
                    if (cmp == 0) {
                        unsigned int off = *(unsigned int *)(ent + 24);
                        unsigned int rem = *(unsigned int *)(ent + 28);
                        sceIoLseek(fd, (SceOff)off, PSP_SEEK_SET);
                        while (rem > 0) {
                            unsigned int to_r = rem > sizeof(mono) ? sizeof(mono) : rem;
                            int r = sceIoRead(fd, mono, to_r);
                            if (r <= 1) break;
                            int ns = r / 2;
                            for (int s = 0; s < ns; ++s) {
                                stereo[s * 4 + 0] = mono[s]; stereo[s * 4 + 1] = mono[s];
                                stereo[s * 4 + 2] = mono[s]; stereo[s * 4 + 3] = mono[s];
                            }
                            sceAudioOutputBlocking(ch, PSP_AUDIO_VOLUME_MAX, stereo);
                            rem -= (unsigned int)r;
                        }
                        break;
                    }
                    if (cmp < 0) hi = mid - 1; else lo = mid + 1;
                }
            }
            if (c == '\0') break;
        }
    }
    sceAudioChRelease(ch);
    sceIoClose(fd);
}

static void run_system_copilot_check(void) {
    int bat = scePowerGetBatteryLifePercent();
    int temp = scePowerGetBatteryTemp();
    int volt = scePowerGetBatteryVolt();
    int cpu = scePowerGetCpuClockFrequency();
    int bus = scePowerGetBusClockFrequency();
    snprintf(info_line1, sizeof(info_line1), "SYSTEM-AGENT: Akku %d%% (%dmV, %dC) | Takt %d/%d MHz",
             bat, volt, temp, cpu, bus);
    snprintf(info_line2, sizeof(info_line2), "[NOTE] Vorlesen | [1] Quick-Prompt an KI senden");
}

static void load_wdb_entry(int step) {
    SceUID fd = sceIoOpen("ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/wissen.bin", PSP_O_RDONLY, 0777);
    if (fd < 0) { snprintf(info_line1, sizeof(info_line1), "wissen.bin nicht gefunden."); return; }
    char magic[4];
    unsigned int cnt = 0;
    if (sceIoRead(fd, magic, 4) == 4 && memcmp(magic, "WDB1", 4) == 0 && sceIoRead(fd, &cnt, 4) == 4 && cnt > 0) {
        if (step > 0) wdb_idx = (wdb_idx + 1) % cnt;
        else if (step < 0) wdb_idx = (wdb_idx + cnt - 1) % cnt;
        char entry[72];
        sceIoLseek(fd, 8 + (SceOff)wdb_idx * 72, PSP_SEEK_SET);
        if (sceIoRead(fd, entry, 72) == 72) {
            unsigned int off = *(unsigned int *)(entry + 64);
            unsigned int len = *(unsigned int *)(entry + 68);
            char txt[160];
            if (len >= sizeof(txt)) len = sizeof(txt) - 1;
            sceIoLseek(fd, (SceOff)off, PSP_SEEK_SET);
            int r = sceIoRead(fd, txt, len);
            if (r > 0) {
                txt[r] = '\0';
                snprintf(info_line1, sizeof(info_line1), "[%u/%u] %.56s", wdb_idx + 1, cnt, txt);
                snprintf(info_line2, sizeof(info_line2), "%.64s", r > 56 ? txt + 56 : "");
            }
        }
    }
    sceIoClose(fd);
}

static void eval_mini_calc(void) {
    int a = 0, b = 0, res = 0, i = 0, neg = 0;
    if (calc_buf[i] == '-') { neg = 1; i++; }
    while (calc_buf[i] >= '0' && calc_buf[i] <= '9') a = a * 10 + (calc_buf[i++] - '0');
    if (neg) a = -a;
    char op = calc_buf[i++];
    while (calc_buf[i] >= '0' && calc_buf[i] <= '9') b = b * 10 + (calc_buf[i++] - '0');
    if (op == '+') res = a + b; else if (op == '-') res = a - b;
    else if (op == '*') res = a * b; else if (op == '/') res = (b != 0) ? (a / b) : 0;
    else res = a;
    snprintf(calc_buf, sizeof(calc_buf), "%d", res);
}

static void save_xmb_screenshot(u32 *vram, int buf_w) {
    if (!vram) return;
    sceIoMkdir("ms0:/PICTURE", 0777);
    ScePspDateTime tm;
    sceRtcGetCurrentClockLocalTime(&tm);
    char path[64];
    snprintf(path, sizeof(path), "ms0:/PICTURE/XMB_SHOT_%02d%02d%02d.bmp", tm.hour, tm.minute, tm.second);
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;

    unsigned int file_size = 54 + 480 * 272 * 3;
    unsigned char hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (unsigned char)(file_size); hdr[3] = (unsigned char)(file_size >> 8);
    hdr[4] = (unsigned char)(file_size >> 16); hdr[5] = (unsigned char)(file_size >> 24);
    hdr[10] = 54; hdr[14] = 40;
    hdr[18] = (unsigned char)(480); hdr[19] = (unsigned char)(480 >> 8);
    hdr[22] = (unsigned char)(272); hdr[23] = (unsigned char)(272 >> 8);
    hdr[26] = 1; hdr[28] = 24;
    sceIoWrite(fd, hdr, 54);

    static unsigned char row[480 * 3];
    for (int y = 271; y >= 0; --y) {
        for (int x = 0; x < 480; ++x) {
            u32 c = vram[y * buf_w + x];
            row[x * 3 + 0] = (unsigned char)((c >> 16) & 0xFF);
            row[x * 3 + 1] = (unsigned char)((c >> 8) & 0xFF);
            row[x * 3 + 2] = (unsigned char)(c & 0xFF);
        }
        sceIoWrite(fd, row, sizeof(row));
    }
    sceIoClose(fd);
    snprintf(info_line1, sizeof(info_line1), "Screenshot gespeichert: %.45s", path);
    snprintf(info_line2, sizeof(info_line2), "Sichtbar im XMB unter Foto!");
}
    sceCtrlSetButtonMasks(0xFFFF, 0);
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    SceUID thid = sceKernelCreateThread("psp_ki_xmb_th", xmb_overlay_thread, 0x18, 0x1800, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}

int module_reboot_before(SceSize args, void *argp) {
    (void)args; (void)argp;
    running = 0;
    sceCtrlSetButtonMasks(0xFFFF, 0);
    sceKernelDelayThread(60000);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    running = 0;
    sceCtrlSetButtonMasks(0xFFFF, 0);
    return 0;
}
