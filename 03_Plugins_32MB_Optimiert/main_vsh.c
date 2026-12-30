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

PSP_MODULE_INFO("PSP_KI_Copilot_2026", 0x1000, 2, 0);
PSP_MAIN_THREAD_ATTR(0);

extern int sceDisplaySetBrightness(int level, int unk);
extern int sceCtrlSetButtonMasks(int mask, int type);
__asm__(".set push\n.set noreorder\n.section .rodata.sceResident,\"a\"\n.section .lib.hook,\"wa\",@progbits\n.set pop\n");

#define KI_DIR "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE"

static volatile int running = 1;
static int overlay_active = 0;
static int sel_idx = 0;
static int bright_step = 0;
static int voice_male = 0;
static int app_sel = 0;
static int prompt_sel = 0;
static unsigned int wdb_idx = 0;
static int stop_tts = 0;

static char info_line1[80] = "System-Copilot bereit! [L+R+NOTE] schliesst Overlay.";
static char info_line2[80] = "[X] Aktion | [< / >] Waehlen | [NOTE] Vorlesen";

static const char *quick_labels[4] = {
    "System- & Akku-Analyse",
    "Notfunk & AFU-Frequenzen",
    "Wissens-Impuls (1.699 WDB)",
    "Spieletipp unterwegs"
};

static const char *quick_prompts[4] = {
    "Analysiere meinen aktuellen PSP-1001 System- und Akkustatus.",
    "Gib mir ein kurzes deutsches Tagesbriefing und einen Technik-Tipp.",
    "Erklaere mir einen spannenden Fakt aus meiner Wissensdatenbank.",
    "Gib mir einen kurzen Spieletipp fuer unterwegs."
};

static const char *app_names[6] = {
    "PSP-KI-Assistent DE (90M LLM)",
    "WaveOS v4.5 (3D Spatial Audio)",
    "Cx File Explorer 2026 (FTP/DLNA)",
    "SuiteManager v2.1 (Hardware-Labor)",
    "Tilefinch 2026 Browser (32MB)",
    "PSPFlipper (IrDA & Wi-Fi)"
};

static const char *app_paths[6] = {
    "ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/EBOOT.PBP",
    "ms0:/PSP/GAME/08_WaveOS_Audio_2026/EBOOT.PBP",
    "ms0:/PSP/GAME/09_Cx_File_Explorer_2026/EBOOT.PBP",
    "ms0:/PSP/GAME/06_SuiteManager_32MB/EBOOT.PBP",
    "ms0:/PSP/GAME/04_Tilefinch_2026_Browser_32MB/EBOOT.PBP",
    "ms0:/PSP/GAME/05_PSPFlipper_32MB/EBOOT.PBP"
};

static const char *menu_items[8] = {
    "1. KI-Quick-Prompt     [< / > Thema | X=An KI senden]",
    "2. Letzte KI-Antwort   [X=Anzeigen | NOTE=Vorlesen]",
    "3. Wissen.bin Browser  [< / > +-1 | Quadrat=+10]",
    "4. CPU/Bus OC-Takt     (333/166 MAX OC Hard-Lock)",
    "5. Nacht-Dimmer        (8% .. 100% Helligkeit)",
    "6. TTS-Stimme          (Katja / Conrad wechseln)",
    "7. Code-Generator      [< / > Sprache | X=Nach ms0:/CODE/]",
    "8. App-Launcher        [< / > App | X=Starten]"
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
    stop_tts = 0;
    const char *p1 = voice_male ? KI_DIR "/voice_edge_m.bin" : KI_DIR "/voice_edge.bin";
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

    for (size_t i = 0; !stop_tts; ++i) {
        SceCtrlData cpad;
        sceCtrlPeekBufferPositive(&cpad, 1);
        if (cpad.Buttons & PSP_CTRL_SELECT) { stop_tts = 1; break; }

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
                        while (rem > 0 && !stop_tts) {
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
    int mins = scePowerGetBatteryLifeTime();
    int temp = scePowerGetBatteryTemp();
    ScePspDateTime tm;
    sceRtcGetCurrentClockLocalTime(&tm);

    if (tm.year < 2026) {
        snprintf(info_line1, sizeof(info_line1), "WARNUNG: Systemdatum (%04d) alt! HTTPS-Gefahr.", tm.year);
        snprintf(info_line2, sizeof(info_line2), "Starte Tilefinch 2026 (Punkt 8) fuer Zeit-Sync!");
    } else if (bat > 0 && bat < 15) {
        scePowerSetClockFrequency(133, 133, 66);
        snprintf(info_line1, sizeof(info_line1), "AKKU-SCHUTZ: %d%% (%d Min) -> Eco 133MHz aktiv!", bat, mins);
        snprintf(info_line2, sizeof(info_line2), "Tipp: Display mit Punkt 5 auf 8%% dimmen.");
    } else if (temp > 42) {
        snprintf(info_line1, sizeof(info_line1), "TEMP-WARNUNG: Akku %dC! Takt ggf. senken.", temp);
        snprintf(info_line2, sizeof(info_line2), "Akku: %d%% (~%d Min) | [NOTE] Vorlesen", bat, mins);
    } else {
        snprintf(info_line1, sizeof(info_line1), "SYSTEM OK: Akku %d%% (~%d Min) | %dC | %02d:%02d",
                 bat, mins > 0 ? mins : 0, temp, tm.hour, tm.minute);
        snprintf(info_line2, sizeof(info_line2), "[Dreieck] Notiz speichern | [NOTE] Vorlesen");
    }
}

static void load_last_reply(void) {
    SceUID fd = sceIoOpen(KI_DIR "/last_reply.txt", PSP_O_RDONLY, 0777);
    if (fd < 0) {
        snprintf(info_line1, sizeof(info_line1), "Noch keine KI-Antwort gespeichert.");
        snprintf(info_line2, sizeof(info_line2), "Waehle Punkt 1 fuer einen Quick-Prompt!");
        return;
    }
    char buf[130];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (r > 0) {
        buf[r] = '\0';
        snprintf(info_line1, sizeof(info_line1), "KI: %.60s", buf);
        snprintf(info_line2, sizeof(info_line2), "%.64s", r > 60 ? buf + 60 : "[NOTE] Vorlesen | [Dreieck] Als Notiz");
    }
}

static void load_wdb_entry(int step) {
    SceUID fd = sceIoOpen(KI_DIR "/wissen.bin", PSP_O_RDONLY, 0777);
    if (fd < 0) { snprintf(info_line1, sizeof(info_line1), "wissen.bin nicht gefunden."); return; }
    char magic[4];
    unsigned int cnt = 0;
    if (sceIoRead(fd, magic, 4) == 4 && memcmp(magic, "WDB1", 4) == 0 && sceIoRead(fd, &cnt, 4) == 4 && cnt > 0) {
        if (step != 0) {
            int next = (int)wdb_idx + step;
            while (next < 0) next += (int)cnt;
            wdb_idx = (unsigned int)next % cnt;
        }
        char entry[72];
        sceIoLseek(fd, 8 + (SceOff)wdb_idx * 72, PSP_SEEK_SET);
        if (sceIoRead(fd, entry, 72) == 72) {
            unsigned int off = *(unsigned int *)(entry + 64);
            unsigned int len = *(unsigned int *)(entry + 68);
            char txt[130];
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

static void save_quick_note(void) {
    SceUID fd = sceIoOpen(KI_DIR "/notes.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, info_line1, strlen(info_line1));
        sceIoWrite(fd, "\r\n", 2);
        sceIoClose(fd);
        sceIoSync("ms0:", 0);
        snprintf(info_line2, sizeof(info_line2), "Gespeichert in notes.txt (ms0: gesynct)!");
    }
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
    sceIoSync("ms0:", 0);
    sceCtrlSetButtonMasks(0xFFFF, 0);
    struct SceKernelLoadExecVSHParam param;
    memset(&param, 0, sizeof(param));
    param.size = sizeof(param);
    param.key = "game";
    param.args = (SceSize)(strlen(target) + 1);
    param.argp = (void *)target;
    sceKernelLoadExecVSHMs2(target, &param);
}

static void send_copilot_handoff(int p_idx) {
    SceUID fd = sceIoOpen(KI_DIR "/copilot_ctx.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        char ctx[256];
        int bat = scePowerGetBatteryLifePercent();
        int temp = scePowerGetBatteryTemp();
        int cpu = scePowerGetCpuClockFrequency();
        ScePspDateTime tm;
        sceRtcGetCurrentClockLocalTime(&tm);
        int len = snprintf(ctx, sizeof(ctx), "[System %02d:%02d | Akku %d%% %dC | Takt %dMHz | Stimme %s] %s",
                           tm.hour, tm.minute, bat, temp, cpu,
                           voice_male ? "Conrad" : "Katja", quick_prompts[p_idx]);
        sceIoWrite(fd, ctx, len);
        sceIoClose(fd);
    }
    launch_selected_app(0);
}

static int vsh_code_idx = 0;
typedef struct { const char *name; const char *path; const char *body; } VshCodeTpl;
static const VshCodeTpl VSH_CODES[44] = {
    { "PROJEKT: PSP-App (3 Dateien)", "ms0:/CODE/projekt_psp/main.c", "#include <pspkernel.h>\n#include <pspdebug.h>\nPSP_MODULE_INFO(\"PspProj\",0,1,0);\nint main(void){ pspDebugScreenInit(); pspDebugScreenPrintf(\"Projekt OK\\n\"); sceKernelDelayThread(2000000); sceKernelExitGame(); return 0; }\n" },
    { "PROJEKT: Web-App (3 Dateien)", "ms0:/CODE/projekt_web/index.html", "<!doctype html><html><link rel='stylesheet' href='style.css'><body><h2>PSP Web</h2><script src='app.js'></script></body></html>\n" },
    { "PROJEKT: Python-SDR (3 Dateien)", "ms0:/CODE/projekt_python/main.py", "#!/usr/bin/env python3\nprint('PSP Python Projekt: 145 MHz ->', round(299.792/145.0,3), 'm')\n" },
    { "PROJEKT: Android-ROM (3 Dateien)", "ms0:/CODE/projekt_android/flash_all.bat", "@echo off\nfastboot flash boot boot.img\nfastboot reboot\n" },

    { "PSP-GU 3D (psp_gu.c)", "ms0:/CODE/psp_gu.c", "#include <pspgu.h>\nvoid init_gu(void){ sceGuInit(); }\n" },
    { "PSP-Audio (psp_audio.c)", "ms0:/CODE/psp_audio.c", "#include <pspaudio.h>\nint ch=sceAudioChReserve(-1,1024,0);\n" },
    { "PSP-WLAN (psp_net.c)", "ms0:/CODE/psp_net.c", "#include <pspnet_inet.h>\nint s=sceNetInetSocket(2,1,0);\n" },
    { "STM32 HAL (stm32_hal.c)", "ms0:/CODE/stm32_hal.c", "#include \"stm32f4xx_hal.h\"\nvoid blink(void){ HAL_Delay(250); }\n" },
    { "AVR UART (avr_uart.c)", "ms0:/CODE/avr_uart.c", "#include <avr/io.h>\nvoid tx(uint8_t c){ UDR0=c; }\n" },
    { "ESP32 WiFi (esp_wifi.ino)", "ms0:/CODE/esp_wifi.ino", "#include <WiFi.h>\nvoid setup(){ WiFi.begin(\"SSID\",\"PASS\"); }\n" },
    { "Lua PSP (lua_psp.lua)", "ms0:/CODE/lua_psp.lua", "screen:print(10,10,'PSP Lua OK',Color.new(0,255,0))\n" },
    { "Perl Log (perl_log.pl)", "ms0:/CODE/perl_log.pl", "#!/usr/bin/perl\nwhile(<>){ print if /ERROR/; }\n" },
    { "Ruby CLI (ruby_cli.rb)", "ms0:/CODE/ruby_cli.rb", "#!/usr/bin/env ruby\nputs 'PSP Ruby OK'\n" },
    { "PHP API (php_api.php)", "ms0:/CODE/php_api.php", "<?php echo json_encode(['ok'=>true]);\n" },
    { "Kotlin Android (android_kt.kt)", "ms0:/CODE/android_kt.kt", "class MainActivity : AppCompatActivity() {}\n" },
    { "Swift (swift_ui.swift)", "ms0:/CODE/swift_ui.swift", "print(\"PSP-1001 Swift OK\")\n" },
    { "C# .NET (csharp_net.cs)", "ms0:/CODE/csharp_net.cs", "Console.WriteLine(\"PSP-1001 C# OK\");\n" },
    { "Java (java_app.java)", "ms0:/CODE/java_app.java", "public class Main { public static void main(String[] a){} }\n" },
    { "Nginx (nginx.conf)", "ms0:/CODE/nginx.conf", "server { listen 80; root /var/www/html; }\n" },

    { "Python (script.py)", "ms0:/CODE/script.py", "#!/usr/bin/env python3\nprint('Hallo PSP-1001!')\n" },
    { "SDR-Python (sdr_scan.py)", "ms0:/CODE/sdr_scan.py", "#!/usr/bin/env python3\nfor f in [98.0, 145.0, 433.92, 1090.0]:\n    print(f, 'MHz ->', round(299.792/f, 3), 'm')\n" },
    { "PSP-C App (main.c)", "ms0:/CODE/main.c", "#include <pspkernel.h>\n#include <pspdebug.h>\nPSP_MODULE_INFO(\"PSPApp\", 0, 1, 0);\nint main(void){ pspDebugScreenInit(); pspDebugScreenPrintf(\"Hallo PSP!\\n\"); sceKernelDelayThread(2000000); sceKernelExitGame(); return 0; }\n" },
    { "PSP-VFPU (vfpu_vec.c)", "ms0:/CODE/vfpu_vec.c", "#include <pspkernel.h>\nvoid vfpu_dot4(float *o, const float *a, const float *b){ __asm__ volatile(\"lv.q C000,%1\\n lv.q C010,%2\\n vdot.q S020,C000,C010\\n sv.s S020,%0\\n\":\"=m\"(*o):\"m\"(*a),\"m\"(*b)); }\n" },
    { "PSP-Kernel PRX (kernel_mod.c)", "ms0:/CODE/kernel_mod.c", "#include <pspkernel.h>\nPSP_MODULE_INFO(\"SysKdrv\", 0x1006, 1, 0);\nint module_start(SceSize a, void *p){ return 0; }\nint module_stop(SceSize a, void *p){ return 0; }\n" },
    { "C++ (app.cpp)", "ms0:/CODE/app.cpp", "#include <iostream>\n#include <vector>\nint main(){ std::vector<int> v={333,222}; for(int x:v) std::cout<<x<<\" \"; }\n" },
    { "Rust (main.rs)", "ms0:/CODE/main.rs", "fn main() { println!(\"PSP-1001 Rust OK\"); }\n" },
    { "Go (main.go)", "ms0:/CODE/main.go", "package main\nimport \"fmt\"\nfunc main(){ fmt.Println(\"PSP-1001 Go OK\") }\n" },
    { "MIPS-Assembler (psp_asm.S)", "ms0:/CODE/psp_asm.S", ".set noreorder\n.global add_fast\nadd_fast:\n addu $v0, $a0, $a1\n jr $ra\n nop\n" },
    { "Arduino/ESP32 (esp32_blink.ino)", "ms0:/CODE/esp32_blink.ino", "void setup(){ pinMode(2,OUTPUT); }\nvoid loop(){ digitalWrite(2,HIGH); delay(250); digitalWrite(2,LOW); delay(250); }\n" },
    { "MicroPython (pico_pwm.py)", "ms0:/CODE/pico_pwm.py", "from machine import Pin, PWM\np=PWM(Pin(15)); p.freq(1000); p.duty_u16(32768)\n" },
    { "Linux Bash (auto.sh)", "ms0:/CODE/auto.sh", "#!/usr/bin/env bash\ntar -czf backup.tar.gz \"$1\"\n" },
    { "PowerShell (psp_sync.ps1)", "ms0:/CODE/psp_sync.ps1", "Copy-Item 'F:\\PSP\\GAME' \"$HOME\\Desktop\\PSP_Backup\" -Recurse -Force\n" },
    { "Fastboot/ADB (flash_rom.bat)", "ms0:/CODE/flash_rom.bat", "@echo off\nfastboot flash boot boot.img\nfastboot reboot\n" },
    { "JavaScript (app.js)", "ms0:/CODE/app.js", "async function run(){ const r=await fetch('/api'); console.log(await r.json()); }\n" },
    { "TypeScript (types.ts)", "ms0:/CODE/types.ts", "interface Psp { model: string; ramMb: number; }\nconst p: Psp = { model: 'PSP-1001', ramMb: 32 };\n" },
    { "HTML5 (index.html)", "ms0:/CODE/index.html", "<!doctype html><html><body style='background:#111;color:#0f0'><h2>PSP-1001</h2></body></html>\n" },
    { "CSS3 (style.css)", "ms0:/CODE/style.css", "body { background: #0b0f17; color: #38bdf8; font-family: monospace; }\n" },
    { "SQLite (schema.sql)", "ms0:/CODE/schema.sql", "CREATE TABLE messwerte(id INTEGER PRIMARY KEY, mv INTEGER, temp REAL);\n" },
    { "JSON (config.json)", "ms0:/CODE/config.json", "{\"device\":\"PSP-1001\",\"cpu_mhz\":333,\"audio_hz\":44100}\n" },
    { "YAML (build.yml)", "ms0:/CODE/build.yml", "name: Build\non: [push]\njobs:\n  build:\n    runs-on: ubuntu-latest\n" },
    { "TOML (settings.toml)", "ms0:/CODE/settings.toml", "[psp]\nmodel = \"PSP-1001\"\ncpu_mhz = 333\n" },
    { "CMake (CMakeLists.txt)", "ms0:/CODE/CMakeLists.txt", "cmake_minimum_required(VERSION 3.16)\nproject(psp_app C)\nadd_executable(psp_app main.c)\n" },
    { "Dockerfile (Dockerfile)", "ms0:/CODE/Dockerfile", "FROM ubuntu:24.04\nRUN apt-get update && apt-get install -y build-essential git\n" },
    { "PSP Makefile (Makefile)", "ms0:/CODE/Makefile", "TARGET = app\nOBJS = main.o\nPSPSDK = $(shell psp-config --pspsdk-path)\ninclude $(PSPSDK)/lib/build.mak\n" }
};
static void vsh_write_code(int idx) {
    sceIoMkdir("ms0:/CODE", 0777);
    if (idx == 0) {
        sceIoMkdir("ms0:/CODE/projekt_psp", 0777);
        SceUID f1 = sceIoOpen("ms0:/CODE/projekt_psp/Makefile", PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC, 0777);
        if (f1 >= 0) { const char *m = "TARGET=psp_proj\nOBJS=main.o\nPSPSDK=$(shell psp-config --pspsdk-path)\ninclude $(PSPSDK)/lib/build.mak\n"; int l=0; while(m[l])l++; sceIoWrite(f1,m,l); sceIoClose(f1); }
    } else if (idx == 1) {
        sceIoMkdir("ms0:/CODE/projekt_web", 0777);
        SceUID f1 = sceIoOpen("ms0:/CODE/projekt_web/style.css", PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC, 0777);
        if (f1 >= 0) { const char *m = "body{background:#111;color:#0f0;font-family:sans-serif}\n"; int l=0; while(m[l])l++; sceIoWrite(f1,m,l); sceIoClose(f1); }
        SceUID f2 = sceIoOpen("ms0:/CODE/projekt_web/app.js", PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC, 0777);
        if (f2 >= 0) { const char *m = "console.log('PSP Web App OK');\n"; int l=0; while(m[l])l++; sceIoWrite(f2,m,l); sceIoClose(f2); }
    } else if (idx == 2) {
        sceIoMkdir("ms0:/CODE/projekt_python", 0777);
        SceUID f1 = sceIoOpen("ms0:/CODE/projekt_python/config.json", PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC, 0777);
        if (f1 >= 0) { const char *m = "{\"mhz\":145.0,\"hz\":44100}\n"; int l=0; while(m[l])l++; sceIoWrite(f1,m,l); sceIoClose(f1); }
    } else if (idx == 3) {
        sceIoMkdir("ms0:/CODE/projekt_android", 0777);
        SceUID f1 = sceIoOpen("ms0:/CODE/projekt_android/flash_all.sh", PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC, 0777);
        if (f1 >= 0) { const char *m = "#!/usr/bin/env bash\nfastboot flash boot boot.img\nfastboot reboot\n"; int l=0; while(m[l])l++; sceIoWrite(f1,m,l); sceIoClose(f1); }
    }

    SceUID fd = sceIoOpen(VSH_CODES[idx].path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        const char *b = VSH_CODES[idx].body;
        int l = 0; while (b[l]) l++;
        sceIoWrite(fd, b, l);
        sceIoClose(fd);
    }
    snprintf(info_line1, sizeof(info_line1), "CODE GESPEICHERT: %s", VSH_CODES[idx].path);
    snprintf(info_line2, sizeof(info_line2), "Vorlage: %s", VSH_CODES[idx].name);
}

static void set_overlay_state(int active) {
    overlay_active = active;
    sceCtrlSetButtonMasks(0xFFFF, active ? 1 : 0);
    if (active) run_system_copilot_check();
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
            if (pressed & PSP_CTRL_UP)       sel_idx = (sel_idx + 7) % 8;
            if (pressed & PSP_CTRL_DOWN)     sel_idx = (sel_idx + 1) % 8;
            if (pressed & PSP_CTRL_CIRCLE)   set_overlay_state(0);
            if (pressed & PSP_CTRL_TRIANGLE) save_quick_note();
            if (pressed & PSP_CTRL_NOTE)     vsh_speak_text(info_line1);

            if (sel_idx == 0) {
                if (pressed & PSP_CTRL_LEFT)  prompt_sel = (prompt_sel + 3) % 4;
                if (pressed & PSP_CTRL_RIGHT) prompt_sel = (prompt_sel + 1) % 4;
                snprintf(info_line1, sizeof(info_line1), "QUICK-PROMPT: %s", quick_labels[prompt_sel]);
                snprintf(info_line2, sizeof(info_line2), "%.64s", quick_prompts[prompt_sel]);
            } else if (sel_idx == 2) {
                if (pressed & PSP_CTRL_LEFT)   load_wdb_entry(-1);
                if (pressed & PSP_CTRL_RIGHT)  load_wdb_entry(1);
                if (pressed & PSP_CTRL_SQUARE) load_wdb_entry(10);
            } else if (sel_idx == 6) {
                if (pressed & PSP_CTRL_LEFT)  vsh_code_idx = (vsh_code_idx + 43) % 44;
                if (pressed & PSP_CTRL_RIGHT) vsh_code_idx = (vsh_code_idx + 1) % 44;
                snprintf(info_line1, sizeof(info_line1), "CODE [%d/44]: %s -> %s", vsh_code_idx + 1, VSH_CODES[vsh_code_idx].name, VSH_CODES[vsh_code_idx].path);
                {
                    char prev[66];
                    int pi = 0;
                    const char *b = VSH_CODES[vsh_code_idx].body;
                    while (b[pi] && pi < 63) {
                        prev[pi] = (b[pi] == '\n' || b[pi] == '\r') ? ' ' : b[pi];
                        pi++;
                    }
                    prev[pi] = '\0';
                    snprintf(info_line2, sizeof(info_line2), "Vorschau: %s", prev);
                }
            } else if (sel_idx == 7) {
                if (pressed & PSP_CTRL_LEFT)  app_sel = (app_sel + 5) % 6;
                if (pressed & PSP_CTRL_RIGHT) app_sel = (app_sel + 1) % 6;
                snprintf(info_line1, sizeof(info_line1), "APP-LAUNCHER: %s", app_names[app_sel]);
                snprintf(info_line2, sizeof(info_line2), "[< / >] App waehlen | [X] Starten");
            }

            void *fb_addr = NULL;
            int buf_w = 512, pxl_fmt = 3;
            int has_fb = (sceDisplayGetFrameBuf(&fb_addr, &buf_w, &pxl_fmt, PSP_DISPLAY_SETBUF_NEXTFRAME) >= 0 && fb_addr && pxl_fmt == 3);

            if (pressed & PSP_CTRL_CROSS) {
                if (sel_idx == 0) {
                    send_copilot_handoff(prompt_sel);
                } else if (sel_idx == 1) {
                    load_last_reply();
                } else if (sel_idx == 2) {
                    load_wdb_entry(0);
                } else if (sel_idx == 3) {
                    static int oc_step = 0;
                    const int cpu_tbl[5] = { 333, 300, 266, 222, 133 };
                    const int bus_tbl[5] = { 166, 150, 133, 111,  66 };
                    scePowerSetClockFrequency(cpu_tbl[oc_step], cpu_tbl[oc_step], bus_tbl[oc_step]);
                    snprintf(info_line1, sizeof(info_line1), "CPU/Bus Takt gesetzt: %d/%d MHz",
                             scePowerGetCpuClockFrequency(), scePowerGetBusClockFrequency());
                    oc_step = (oc_step + 1) % 5;
                } else if (sel_idx == 4) {
                    const int br_lvls[4] = { 8, 28, 60, 100 };
                    sceDisplaySetBrightness(br_lvls[bright_step], 0);
                    snprintf(info_line1, sizeof(info_line1), "Display-Helligkeit: %d%%", br_lvls[bright_step]);
                    bright_step = (bright_step + 1) % 4;
                } else if (sel_idx == 5) {
                    voice_male = !voice_male;
                    snprintf(info_line1, sizeof(info_line1), "TTS-Stimme: %s", voice_male ? "CONRAD" : "KATJA");
                } else if (sel_idx == 6) {
                    vsh_write_code(vsh_code_idx);
                } else if (sel_idx == 7) {
                    launch_selected_app(app_sel);
                }
            }

            if (has_fb && overlay_active) {
                u32 *vram = (u32 *)fb_addr;
                char hdr_txt[68];
                snprintf(hdr_txt, sizeof(hdr_txt), "PSP COPILOT 2026 | %d/%dMHz | AKKU %d%% | TEMP %dC",
                         scePowerGetCpuClockFrequency(), scePowerGetBusClockFrequency(),
                         scePowerGetBatteryLifePercent(), scePowerGetBatteryTemp());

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
    SceCtrlData bpad;
    sceCtrlPeekBufferPositive(&bpad, 1);
    if ((bpad.Buttons & PSP_CTRL_LTRIGGER) && (bpad.Buttons & PSP_CTRL_RTRIGGER) && (bpad.Buttons & PSP_CTRL_START)) {
        return 0;
    }
    SceUID thid = sceKernelCreateThread("psp_ki_copilot", xmb_overlay_thread, 0x18, 0x1800, 0, NULL);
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
