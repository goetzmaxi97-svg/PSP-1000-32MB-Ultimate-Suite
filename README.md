# PSP-1000 32MB Ultimate Suite (2026 Edition)

![Hardware](https://shields.io) ![CFW](https://shields.io) ![Release](https://shields.io) ![License](https://shields.io)

Komplettes, hardware-optimiertes 2026er Software-, Firmware- und Offline-KI-Ökosystem speziell für die **Sony PSP-1000 / 1001 (32 MB RAM)**.

## Überblick der 6 Kern-Module

| Ordner | Modul | Beschreibung & 32-MB-Optimierungen |
| :--- | :--- | :--- |
| `01_ARK5_Lite32_CFW` | **ARK-5 PSP-1000 32MB Lite** | Selbst kompiliertes `FLASH0.ARK` (`-Os`, `HIGHMEM_FORCE_OFF`, ohne PS-Vita-Ballast), `256-KB`-Inferno-ISO-Cache-Guard, `ark_pspcompat.prx` (`WPA2-CCMP` + `-O2` für FRITZ!Box 6591 Cable), `ark_popcorn.prx` (`333/166 MHz` PS1-POPS-Boost + `-O2`) & vorkonfigurierte `SETTINGS.TXT`. |
| `02_PSP_KI_Assistent_DE` | **Deutscher Offline-KI-Assistent (`LLMPSP`)** | 90M-Parameter-Hybridmodell (`.fhq4`) mit VFPU-Beschleunigung, vereinter Wissensdatenbank (`wissen.bin`), deutscher Edge-TTS-Sprachausgabe (*Katja* & *Conrad*) und Zwei-Wege-Copilot-Handoff (`copilot_ctx.txt` ↔ `last_reply.txt`). |
| `03_Plugins_32MB_Optimiert` | **System-Copilot Overlay & 32-MB-Plugins** | `psp_ki_vsh.prx` v2.0 (`[L + R + NOTE]` im XMB & In-Game), `category_lite.prx` (Deutsch, `8 KB` Stack), `xmb_gamecache.prx`, `pspfatsave.prx` und `cxmb.prx`. |
| `04_Tilefinch_2026_Browser_32MB` | **Tilefinch 2026 Webbrowser** | Auf 32 MB RAM zugeschnittene Edition (`limit_mb=16`, 4-MB-Volatile-RAM-Unlock, `ES2026`, `TLS 1.3` mit Project Everest `X25519` & `ChaCha20`, UDP-DNS-Stub & `480×272`-Stylesheet). |
| `05_PSPFlipper_32MB` | **PSPFlipper Multi-Tool** | IrDA-Fernbedienung (TV-B-Gone `22` Codes, `[R]`-Dauerfeuer), USB-DuckyScript-Vorlagen, WLAN-Scanner mit Log-Export & Signal-Radar, `111-MHz`-Eco-Mode & `4-MB`-Heap-Limit. |
| `06_SuiteManager_32MB` | **PSP Suite-Manager 2026** | Komplett-Diagnose (`RAM`, `Akku`, `ms0:`-Speicherplatz, `PLUGINS.TXT`), 2026er Zeit-Sync (`UDP NTP` + `HTTP-Date` mit automatischer MEZ/MESZ-Sommer-/Winterzeit), `.fhq4`-Modell-Umschalter und Cache-Cleaner (`0 KB` Hintergrund-RAM). |

## XMB-Kategorie-Struktur (`ms0:/PSP/GAME/` & `ms0:/ISO/`)

- `CAT_01_KI-Assistent` → **PSP-KI-Assistent-DE**
- `CAT_02_Internet & Browser` → **TILEFINCH**
- `CAT_03_PSP Spiele` → PSP-Homebrews & `.iso`/`.cso`-Spiele
- `CAT_04_PS1 Klassiker` → Konvertierte PS1-`EBOOT.PBP`-Titel (mit `333/166 MHz` POPS-Boost)
- `CAT_05_Emulatoren` → Retro-Emulatoren
- `CAT_06_Tools & CFW` → **SuiteManager**, **FasterARK**, **CustomIPL**, **OC_Tester**, **PSPFlipper**

## Installation auf der PSP-1000 / 1001

1. Lade das Komplettpaket **`PSP-1000-32MB-MemoryStick-Complete.zip`** aus [Releases (v1.6)](https://github.com) herunter.
2. Kopiere die Ordner **`PSP`**, **`ISO`** und **`seplugins`** direkt in das Hauptverzeichnis (`ms0:\`) deines Memory Sticks.
3. Drücke im XMB der PSP **`SELECT`** → **`RESTART VSH`** (oder starte einmalig `FasterARK` unter `06 Tools & CFW`).

## Wichtige Tastenkombinationen

- **`[L + R + NOTE]`** (im XMB & im Spiel): System-Copilot-Overlay öffnen (Systemstatus, Quick-Prompts an KI übergeben, Antworten vorlesen/speichern, Schnellstart).
- **`[L + R + START]`** (beim Booten): Notfall-Bypass für das Overlay.
