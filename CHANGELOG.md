# Changelog – PSP-1000 32MB Ultimate Suite

Alle wichtigen Änderungen und Optimierungen speziell für die **PSP-1000 / 1001 (32 MB RAM)** im Überblick.

## [v1.6] – 2026-12-27
- **PSP Suite-Manager 2026 (`06 Tools & CFW/SuiteManager`):** Komplett-Diagnose (RAM/Akku/Dateien), 2026er NTP-Zeit-Synchronisation (fuer TLS 1.3), `.fhq4`-Sprachmodell-Umschalter und Ein-Klick-Cache-Cleaner (`0 KB` Hintergrund-RAM).
### Hinzugefügt & Optimiert
- **ARK-5 PSP-1000 32MB Lite (`FLASH0.ARK`):**
  - Alle 6 PSP-1000-Kernel-Module (`SystemControl`, `VSHControl`, `XMBControl`, `Inferno`, `PopCorn`, `Stargate`) mit `-Os` für minimalen Kernel-RAM-Bedarf kompiliert.
  - `HIGHMEM_FORCE_OFF` fest aktiviert (kein 64-MB-Overhead auf 32-MB-Hardware) und PS-Vita-Module entfernt, Inferno-ISO-Cache auf 256 KB (32MB Guard) begrenzt & vorkonfigurierte SETTINGS.TXT integriert + ark_pspcompat.prx mit optimiertem 2026er WPA2/WPA3-Mixed-Mode RSN-Patch in FLASH0.ARK aufgenommen.
- **PSP System-Copilot Overlay (`psp_ki_vsh.prx` v2.0 – XMB & In-Game):**
  - Aufrufbar über `[L + R + NOTE]` im XMB und mitten in Spielen (`vsh, game`).
  - Zwei-Wege-Kontext-Handoff (`copilot_ctx.txt` ↔ `last_reply.txt`) mit dem 90M-KI-Assistenten.
  - Proaktiver System-, Akku-, Restlaufzeit- & CMOS-Datumswächter (`Jahr < 2026`), Live-RAM-Anzeige, `wissen.bin`-Schnellsprung (`[Quadrat]` `+10`), Ein-Klick-Notizspeicher (`[Dreieck]`), Clean-Session-VSH-Neustart, 3-App-Launcher und Notfall-Bypass (`[L + R + START]`).
- **Deutscher Offline-KI-Assistent (`PSP-KI-Assistent-DE`):**
  - Automatischer Start mit übergebenem System-Kontext (`copilot_ctx.txt`) und Speicherung der letzten Antwort in `last_reply.txt`.
  - Vereinte Gesamt-Wissensdatenbank (`wissen.bin`) und deutsche Edge-TTS-Stimmen (*Katja* & *Conrad*).
- **Tilefinch 2026 Webbrowser (32-MB-RAM-Edition):**
  - Auf `16 MB` Cache-Limit (`limit_mb=16`) + 4-MB-Volatile-RAM-Unlock abgestimmt (`ES2026`-Polyfills, `TLS 1.3`, `de-DE`, deutsche Startseite & `480×272`-Stylesheet).
- **PSPFlipper (IrDA & Wi-Fi Multi-Tool):**
  - TV-B-Gone (`22` Codes), `[R]`-Dauerfeuer, Universal-TV-Codes, USB-DuckyScript-Vorlagen, WLAN-Scanner mit Log-Export (`[Quadrat]`) & Signal-Radar (`[Dreieck]`), `111-MHz`-Eco-Mode & `4-MB`-Heap-Limit.
- **Selbst kompilierte 32-MB-Plugins (`seplugins/`):**
  - `category_lite.prx` (Deutsch, `8 KB` Stack), `xmb_gamecache.prx`, `pspfatsave.prx` und `cxmb.prx`.
