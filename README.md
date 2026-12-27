# PSP-1000 32MB Ultimate Suite (2026 Edition)

Vollständiges, hardwarenahes 2026er Betriebssystem-, Audio-, Netzwerk- und Offline-KI-Ökosystem für die **Sony PSP-1000 / 1001 (32 MB RAM)**.

## Alle 9 Module der Suite

1. **`01_ARK5_Lite32_CFW`** – Maßgeschneidertes ARK-5 (`-Os`, `256-KB`-ISO-Cache-Guard), deutsches VSH-Menü (`443 MHz` PLL-Takt), `FasterARK` & `CustomIPL`.
2. **`02_PSP_KI_Assistent_DE`** – Offline-Sprachmodell (`90M` Parameter, `.fhq4`) mit VFPU-Beschleunigung, deutscher Sprachausgabe und erweiterter Wissensbasis (`wissen.bin`).
3. **`03_Plugins_32MB_Optimiert`** – System-Copilot-Overlay (`[L + R + NOTE]` mit 6-App-Schnellstart), `color_led_pulse.prx v1.5` (Hardware-Gamma, TFT-Anti-Ghosting & Syscon-LED-Notifier), `cxmb.prx`, `category_lite.prx` & `xmb_gamecache.prx`.
4. **`04_Tilefinch_2026_Browser_32MB`** – Moderner Webbrowser mit `4-MB`-Volatile-RAM-Freischaltung und `TLS 1.3` (`X25519` / `ChaCha20`).
5. **`05_PSPFlipper_32MB`** – IrDA-Universalfernbedienung, USB-DuckyScript-Vorlagen & WLAN-Scanner (`111 MHz` Eco-Modus).
6. **`06_SuiteManager_32MB`** – Systemdiagnose, `2026`er NTP-Zeitsynchronisation, Modell-Umschalter, PSP-1001 Hardware-Labor & Sharp-TFT LCD-Kalibrator (`v2.1`).
7. **`07_Windows_PSP_Card_Formatter`** – Windows-Werkzeug zur korrekten Cluster-Formatierung & Synchronisation auf SD-Karten.
8. **`08_WaveOS_Audio_2026`** – Studio-Audioplayer (`v4.5 HW`) mit `64-Bit`-Biquad-Equalizer, *Dolby Atmos HRTF* & *PSP-Speaker 3D*, Hardware-`JPEG`-Covern, `ATRAC3` & Kopfhörer-Sensor-Automatik.
9. **`09_Cx_File_Explorer_2026`** – Dateimanager (`v2.0`) im Material-Design mit Speicher-Ringanzeige, Papierkorb, Speicher-Analyse, WiFi-FTP-Server (`Port 2121`), UPnP/DLNA-Scanner & SMB/CIFS-Client.

## Wichtige Tastenkombinationen

* **`[L + R + NOTE]`** – System-Copilot-Overlay öffnen (im XMB & In-Game)
* **`[HOME + Oben / Unten]`** – `100 %` Sonnenlicht-LCD-Boost / `15 %` Nacht-Dimmer
* **`[HOME + L / R]`** – Kalibrierte Farbprofile / Syscon-LED-Notifier umschalten
* **`[SELECT]` im `SuiteManager`** – Hardware-Labor & Sharp-TFT LCD-Kalibrator öffnen

## Installation

1. Komplettpaket aus den GitHub-Releases herunterladen und `PSP`, `ISO` sowie `seplugins` auf `ms0:\` kopieren.
2. Auf der PSP unter **Spiel → Memory Stick** einmalig **`FasterARK`** ausführen.
