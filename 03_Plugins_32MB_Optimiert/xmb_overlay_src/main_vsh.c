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

PSP_MODULE_INFO("PSP_KI_XMB_Overlay", 0x1000, 1, 3);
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
static unsigned int wdb_idx = 0;
static int calc_cursor = 0;
static char calc_buf[24] = "";

static char info_line1[80] = "Bereit im XMB! [L+R+NOTE] schliesst Overlay.";
static char info_line2[80] = "[X] Aktion | [L/R] Blaettern | [NOTE] Vorlesen";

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
    "1. CPU/Bus OC-Takt (333/166 MAX OC Hard-Lock)",
    "2. Nacht-Dimmer / Helligkeit (8%..100%)",
    "3. Wissen.bin Browser  [< / > Blaettern | X=Anzeigen]",
    "4. Mini-Taschenrechner [< / > Taste | X=Druecken]",
    "5. TTS-Stimme wechseln (Katja / Conrad)",
    "6. XMB-Screenshot speichern (ms0:/PICTURE/)",
    "7. Schnellstart App    [< / > App | X=Starten]",
    "8. Overlay schliessen (Zurueck ins Sony XMB)"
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
    const char *p2 = voice_male ? "ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/voice_edge_m.bin"
                                : "ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/voice_edge.bin";
    SceUID fd = sceIoOpen(p1, PSP_O_RDONLY, 0777);
    if (fd < 0) fd = sceIoOpen(p2, PSP_O_RDONLY, 0777);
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

static void load_wdb_entry(int step) {
    SceUID fd = sceIoOpen("ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/wissen.bin", PSP_O_RDONLY, 0777);
    if (fd < 0) fd = sceIoOpen("ms0:/PSP/GAME/CAT_01_KI-Assistent/PSP-KI-Assistent-DE/wissen.bin", PSP_O_RDONLY, 0777);
    if (fd < 0) {
        snprintf(info_line1, sizeof(info_line1), "wissen.bin nicht gefunden.");
        info_line2[0] = '\0'; return;
    }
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

static void launch_selected_app(int idx) {
    if (idx < 0 || idx >= 3) idx = 0;
    const char *target = app_paths[idx];
    SceUID test = sceIoOpen(target, PSP_O_RDONLY, 0777);
    if (test < 0) {
        snprintf(info_line1, sizeof(info_line1), "App nicht gefunden: %.44s", target + 14);
        return;
    }
    sceIoClose(test);
    sceCtrlSetButtonMasks(0xFFFF, 0);
    struct SceKernelLoadExecVSHParam param;
    memset(&param, 0, sizeof(param));
    param.size = sizeof(param);
    param.key = "game";
    param.args = (SceSize)(strlen(target) + 1);
    param.argp = (void *)target;
    sceKernelLoadExecVSHMs2(target, &param);
}

static void set_overlay_state(int active) {
    overlay_active = active;
    sceCtrlSetButtonMasks(0xFFFF, active ? 1 : 0);
}

static int xmb_overlay_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    SceCtrlData pad;
    u32 prev_btn = 0;

    while (running) {
        sceCtrlPeekBufferPositive(&pad, 1);
        u32 pressed = pad.Buttons & ~prev_btn;

        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pad.Buttons & PSP_CTRL_RTRIGGER) && (pressed & PSP_CTRL_NOTE)) {
            set_overlay_state(!overlay_active);
            sel_idx = 0;
        } else if (overlay_active) {
            if (pressed & PSP_CTRL_UP)     sel_idx = (sel_idx + 7) % 8;
            if (pressed & PSP_CTRL_DOWN)   sel_idx = (sel_idx + 1) % 8;
            if (pressed & PSP_CTRL_CIRCLE) set_overlay_state(0);
            if (pressed & PSP_CTRL_START)  launch_selected_app(0);
            if (pressed & PSP_CTRL_NOTE)   vsh_speak_text(info_line1);

            if (sel_idx == 2) {
                if (pressed & PSP_CTRL_LEFT)  load_wdb_entry(-1);
                if (pressed & PSP_CTRL_RIGHT) load_wdb_entry(1);
            } else if (sel_idx == 3) {
                if (pressed & PSP_CTRL_LEFT)  calc_cursor = (calc_cursor + 15) % 16;
                if (pressed & PSP_CTRL_RIGHT) calc_cursor = (calc_cursor + 1) % 16;
                snprintf(info_line1, sizeof(info_line1), "RECHNER: %s   [Taste: %c]", calc_buf[0] ? calc_buf : "0", calc_syms[calc_cursor]);
                snprintf(info_line2, sizeof(info_line2), "7 8 9 / 4 5 6 * 1 2 3 - 0 C = +  ([X]=Druecken)");
            } else if (sel_idx == 6) {
                if (pressed & PSP_CTRL_LEFT)  app_sel = (app_sel + 2) % 3;
                if (pressed & PSP_CTRL_RIGHT) app_sel = (app_sel + 1) % 3;
                snprintf(info_line1, sizeof(info_line1), "SCHNELLSTART: %s", app_names[app_sel]);
                snprintf(info_line2, sizeof(info_line2), "[< / >] App waehlen  |  [X] Sofort starten");
            }

            void *fb_addr = NULL;
            int buf_w = 512, pxl_fmt = 3;
            int has_fb = (sceDisplayGetFrameBuf(&fb_addr, &buf_w, &pxl_fmt, PSP_DISPLAY_SETBUF_NEXTFRAME) >= 0 && fb_addr && pxl_fmt == 3);

            if (pressed & PSP_CTRL_CROSS) {
                if (sel_idx == 0) {
                    static int oc_step = 0;
                    const int cpu_tbl[5] = { 333, 300, 266, 222, 133 };
                    const int bus_tbl[5] = { 166, 150, 133, 111,  66 };
                    const char *oc_lbl[5] = { "MAX OC LOCK", "TURBO", "BOOST", "STOCK", "ECO" };
                    scePowerSetClockFrequency(cpu_tbl[oc_step], cpu_tbl[oc_step], bus_tbl[oc_step]);
                    scePowerSetCpuClockFrequency(cpu_tbl[oc_step]);
                    scePowerSetBusClockFrequency(bus_tbl[oc_step]);
                    snprintf(info_line1, sizeof(info_line1), "OC Aktiv: %d/%d MHz [%s] | Akku: %d%% | %dC",
                             scePowerGetCpuClockFrequency(), scePowerGetBusClockFrequency(), oc_lbl[oc_step],
                             scePowerGetBatteryLifePercent(), scePowerGetBatteryTemp());
                    oc_step = (oc_step + 1) % 5;
                } else if (sel_idx == 1) {
                    const int br_lvls[4] = { 8, 28, 60, 100 };
                    const char *br_lbl[4] = { "NACHT-DIMMER (8%)", "DUNKEL (28%)", "MITTEL (60%)", "MAX (100%)" };
                    sceDisplaySetBrightness(br_lvls[bright_step], 0);
                    snprintf(info_line1, sizeof(info_line1), "Display-Helligkeit: %s", br_lbl[bright_step]);
                    bright_step = (bright_step + 1) % 4;
                } else if (sel_idx == 2) {
                    load_wdb_entry(1);
                } else if (sel_idx == 3) {
                    char ch = calc_syms[calc_cursor];
                    if (ch == 'C') calc_buf[0] = '\0';
                    else if (ch == '=') eval_mini_calc();
                    else {
                        size_t l = strlen(calc_buf);
                        if (l + 2 < sizeof(calc_buf)) { calc_buf[l] = ch; calc_buf[l + 1] = '\0'; }
                    }
                    snprintf(info_line1, sizeof(info_line1), "RECHNER: %s   [Taste: %c]", calc_buf[0] ? calc_buf : "0", calc_syms[calc_cursor]);
                } else if (sel_idx == 4) {
                    voice_male = !voice_male;
                    snprintf(info_line1, sizeof(info_line1), "TTS-Stimme gewaehlt: %s", voice_male ? "CONRAD (Maennlich)" : "KATJA (Weiblich)");
                } else if (sel_idx == 5 && has_fb) {
                    save_xmb_screenshot((u32 *)fb_addr, buf_w);
                } else if (sel_idx == 6) {
                    launch_selected_app(app_sel);
                } else if (sel_idx == 7) {
                    set_overlay_state(0);
                }
            }

            if (has_fb && overlay_active) {
                u32 *vram = (u32 *)fb_addr;
                char hdr_txt[64];
                snprintf(hdr_txt, sizeof(hdr_txt), "PSP-KI OVERLAY V1.3 | %d/%dMHz | AKKU %d%%",
                         scePowerGetCpuClockFrequency(), scePowerGetBusClockFrequency(),
                         scePowerGetBatteryLifePercent());

                fb_fill_rect(vram, buf_w, 22, 16, 436, 240, 0xFFF48542u);
                fb_fill_rect(vram, buf_w, 24, 18, 432, 236, 0xFF1A1816u);
                fb_fill_rect(vram, buf_w, 24, 18, 432, 16,  0xFFF48542u);
                fb_draw_str(vram, buf_w, 32, 23, hdr_txt, 0xFFFFFFFFu);

                for (int i = 0; i < 8; ++i) {
                    int ry = 38 + i * 19;
                    u32 row_c = (i == sel_idx) ? 0xFF3E3A37u : 0xFF24211Eu;
                    fb_fill_rect(vram, buf_w, 32, ry, 416, 16, row_c);
                    if (i == sel_idx) fb_fill_rect(vram, buf_w, 33, ry + 2, 3, 12, 0xFFF48542u);
                    fb_draw_str(vram, buf_w, 40, ry + 5, menu_items[i], (i == sel_idx) ? 0xFF88CCFFu : 0xFFFFFFFFu);
                }

                fb_fill_rect(vram, buf_w, 32, 196, 416, 48, 0xFF121418u);
                fb_draw_str(vram, buf_w, 38, 204, info_line1, 0xFF88FFAAu);
                fb_draw_str(vram, buf_w, 38, 222, info_line2, 0xFFCCCCCCu);
            }
            sceKernelDelayThread(16000);
        } else {
            sceKernelDelayThread(50000);
        }
        prev_btn = pad.Buttons;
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
