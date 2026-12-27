# PSP-1000 32MB Ultimate Suite (ARK-5 Lite32 + Deutscher Offline-KI-Assistent)

> **Aktuelles Gesamt-Release:** **v1.6 (Dezember 2026)** – Das komplette, auf die **32 MB RAM der klassischen Sony PSP-1000 / 1001** abgestimmte Software- und CFW-Ökosystem in einem Paket.
>
> **Direkt-Download:** Lade dir unter **Releases (`v1.6`)** das fertige Archiv **`PSP-1000-32MB-MemoryStick-Complete.zip`** herunter, entpacke die Ordner `PSP` und `seplugins` direkt auf das Hauptverzeichnis (`ms0:/`) deines Memory Sticks und drücke im XMB `SELECT -> RESTART VSH`.

---

## Projektstruktur

- **`01_ARK5_Lite32_CFW/`** – Entschlackte, speicherschonende ARK-5 Custom Firmware für die PSP-1000 (32 MB RAM), optimiert für maximalen freien Arbeitsspeicher und schnellen SD-Karten-Zugriff.
- **`02_PSP_KI_Assistent_DE/`** – Vollständiger deutscher Offline-KI-Assistent (`90M Hybrid-LLM` + `wissen.bin` Gesamt-Wissensdatenbank + `Edge-TTS` Katja/Conrad), inklusive C-Quellcode, `EBOOT.PBP` und PyTorch-/BabyLM-Trainingspipeline.
- **`03_Plugins_32MB_Optimiert/`** – Selbst kompiliertes, deutsches `category_lite.prx` (16 Kategorien, 0-Heap-Filter-Cache, 3x weniger SD-Karten-I/O), XMB-Overlay-Quellcode, speicherschonende `PLUGINS.TXT` und `gclite_filter.txt`.

## Wichtige Tasten im KI-Assistenten
- **R (halten):** Spracheingabe / Push-to-Talk
- **L:** Bildschirmtastatur öffnen / schließen
- **Dreieck:** Letzte Antwort per deutscher Stimme vorlesen
- **Start:** Einstellungen (60+ Optionen & persönliches Stimmtraining)
