# PSP-KI-Assistent DE & Autonomer Notfall-Co-Pilot – Technische Gesamtdokumentation (v2026.31)

Diese Dokumentation beschreibt die komplette Architektur, das Trainingsverfahren, die Wissensdatenbank (`wissen.bin`), die `44,1 kHz` Studio-HD-Sprachausgabe sowie die **32 autonomen Überwachungs- und Einsatzmodule** für das Gesamtsystem bestehend aus:
1. **Mobilem Offline-Terminal:** Sony **PSP-1000 / 1001** (`333 MHz` MIPS R4000, `128-Register VFPU`, **`32 MB` Haupt-RAM**, `2 MB eDRAM`).
2. **24/7 SDR- & Sensor-Node (`192.168.178.100`):** Debian-Server (`Core2Duo E8400`, `4 GB DDR2`, Docker-Container & Dual-RTL-SDR-Sticks).
3. **KI- & Dual-GPU-Rechenserver (`192.168.178.101`):** Ubuntu-Server (`Core i7-4930K`, `16 GB DDR3-2400`, **GTX 1080 8 GB** + **GTX 960**, **Qwen 3.5** + **Whisper**).
4. **Standortbezug:** Optimiert auf den Raum **Julbach / Kirchdorf am Inn / Haiming** (`48,25° N, 12,96° E`, Maidenhead-Locator **`JN68KF`** / **`JN68LF`**) im Grenzgebiet Oberbayern / Niederbayern / Oberösterreich.

---

## 1. Hardware- & Speicherarchitektur (Wie `32 MB` RAM optimal genutzt werden)

Die größte technische Herausforderung auf der **PSP-1001** ist der begrenzte Hauptspeicher von exakt **`32 MB` RAM** (`24 MB` nutzbarer User-Space). Damit das System auch im Dauerbetrieb stabil bleibt und niemals durch Speicherfragmentierung abstürzt, ist der Speicher strikt budgetiert:

* **PSP-Kernel, Grafik (`GU`) & `sceAudio`-Ringpuffer (`~4,5 MB`):** Reservierter Speicher für Betriebssystem, Bildschirmausgabe (`480x272`) und `44,1 kHz` PCM-Audiowiedergabe.
* **Programmcode (`EBOOT.PBP`) & `Falcon-H1-90M-v6` (`~14,8 MB`):** Die `48,2 MB` große 4-Bit-Modelldatei (`model.fhq4`) wird nicht komplett in den RAM geladen, sondern schichtweise (`Layer-by-Layer`) direkt vom Memory Stick gestreamt und in der **VFPU** dequantisiert.
* **Wissensdatenbank `wissen.bin` (`~2,55 MB` für `16.035` Fakten):** Liegt für verzögerungsfreie Suche (`< 5 ms`) komplett im schnellen Hauptspeicher. Damit bleibt ein sicherer **Notfall-Headroom von `~2,1 MB`** gegen Heap-Überläufe erhalten.

---

## 2. Aufbau der Wissensdatenbank (`wissen.bin` / `WDB1`-Binärformat)

### 2.1 Binäres Speicherlayout (`WDB1`)
Um auf der `333-MHz`-MIPS-CPU ohne JSON-Parser-Overhead tausende Fakten in Millisekunden zu durchsuchen, nutzt `wissen.bin` ein kompaktes Little-Endian-Binärformat:
* **Header (`8 Bytes`):** `4 Bytes` Magic (`"WDB1"`) + `4 Bytes` `uint32` Anzahl der Einträge (`16.035` auf SD / `5.992` im GitHub-Repo).
* **Offset-Tabelle (`N × 8 Bytes`):** Für jeden Eintrag `4 Bytes` `uint32` Byte-Offset + `2 Bytes` `uint16` Fragenlänge + `2 Bytes` `uint16` Antwortlänge.
* **UTF-8-Nutzdatenblock:** Direkt adressierbare Fragen und Antworten ohne Trennzeichen-Overhead.

### 2.2 Fachgebiete der `16.035` geprüften Einträge
1. **Regionales Lagebild & Co-Pilot-Entscheidungsregeln (`Julbach / Kirchdorf am Inn / Haiming`):**
   * Einordnung von Luftverkehrsbewegungen im **Inn-Salzach-Korridor** (Anflugrouten **München `EDDM`**, **Salzburg `LOWS`**, **Linz `LOWL`**), Hochwasser-Schwellenwerte von **Inn** (Staustufe Simbach-Braunau) und **Salzach** (Burghausen) sowie lokale Funkinfrastruktur.
2. **Luftfahrt, `ADS-B` & Fluglotsen-Tabellen:**
   * Transponder-Notfallcodes (`7700` Luftnotfall, `7600` Funkausfall, `7500` Entführung), ICAO-24-Bit-Hex-Blöcke (inkl. Bundeswehr `3F0000–3FFFFF` und US-Militär `AE0000–AFFFFF`), Flugflächen-Umrechnungen (`FL100` bis `FL450`), Knoten-zu-km/h-Tabellen sowie **Welt- und DACH-Flughäfen** (`EDMY`, `EDME`, `EDDM`, `LOWS`, `RJAA`, `KJFK` usw.) inklusive exakter **Distanz (`km`) und Kompasspeilung (`Grad`)** ab Julbach/Haiming.
3. **Amateurfunk, Dual-RTL-SDR & Notfunk (`NVIS` / Satelliten):**
   * Bandpläne (`160m` bis `70cm`), `ITU`-Rufzeichen-Präfixblöcke (`DA–DR`, `OE`, `HB`, `JA–JS`, `K`, `VE`, `VK`), **DACH-Amateurfunk-Relais** (`DB0VO` Voigtsberg/Rottal-Inn, `OE2XGR` Gaisberg, `DB0WV` Wendelstein, `DB0ZS` Zugspitze), `CW`-Q-Gruppen, `APRS`, `JS8Call`, `FT8`, `NOAA`-Wettersatelliten (`137,100` / `137,620` / `137,9125 MHz`), `ISS` (`145,800` / `145,825 MHz`), Zeitzeichen **`DCF77` (`77,5 kHz`)** sowie **`4.800+` weltweite Maidenhead-Locator-Quadrate** mit Entfernung und Peilung.
4. **Cockpit-`QRH`-Notfallchecklisten & Erste Hilfe:**
   * Schritt-für-Schritt-Sofortmaßnahmen für **Blackout**, **Hochwasser im Keller**, **Gasgeruch**, **Gewitter-Blitzschutz (Koax-Erdung)**, **Unterkühlung**, **Verbrennungen**, **Herzdruckmassage** und **Notwasser-Aufbereitung**.
5. **Elektronik, Stecker-Pinouts, Werkstatt & Lichttechnik:**
   * 4-Band-Widerstandsfarbcodes, `E24`-Widerstandsreihe, `DMX-512` DIP-Schalter (`1–512`), Belegungen für **`RJ45 T568B`**, **`USB 2.0`**, **`XLR-3`**, **`RS232 DB9`**, **`OBD2`**, **`Raspberry Pi 40-Pin GPIO`**, `ESP32` und `Linux`-/`Python`-Code-Bausteine.
6. **Allgemeines Weltwissen & Naturwissenschaften:**
   * Geprüfte Fakten zu Physik, Chemie, Astronomie, Geografie, Geschichte und Alltag.

---

## 3. Modell-Architektur, Anti-Forgetting-Training & Benchmark-Ergebnisse

### 3.1 Trainings-Lebenszyklus (`Falcon-H1-90M-v6`)
* **Basismodell:** Deutsches `Falcon-H1-90M`-Hybridmodell (Kombination aus linearem `Mamba`-State-Space und `Attention`-Schichten).
* **Stufenweises LoRA-Fine-Tuning (`v3` → `v4` → `v5` → `v6`):** Um das sogenannte *Catastrophic Forgetting* (Verdrängen von allgemeinem Deutsch beim Einlernen von Fachwissen) zu verhindern, wurde das Modell auf einer streng ausbalancierten Mischung trainiert:
  * **40 %** Allgemeines deutsches Weltwissen & klare Satzstruktur
  * **35 %** Co-Pilot-Entscheidungsregeln, Funk, Luftfahrt & `QRH`-Notfallchecklisten
  * **15 %** Umformulierte Fragevarianten (`100k`-Self-Heal-Set)
  * **10 %** Explizite **„Unbekannt“-Ablehnungen** bei Fantasie- oder Echtzeitfragen

### 3.2 Mehrstufiger Anti-Halluzinations-Guardrail (`C` & `Python`)
* **Exakte Zahlen- & Code-Prüfung:** Zahlen (`DMX 17`, `7700`) und Großbuchstaben-Codes (`JA`, `PM95`, `DB0VO`, `EDMY`) werden als exakte Wortgrenzen abgeglichen (`Pflicht-Match`), damit ähnliche Begriffe (z. B. `DA` statt `JA` oder `JM00` statt `PM95`) niemals verwechselt werden.
* **Trefferschwelle (`88` Punkte auf PSP / `78` Punkte mit `50 %` Wortabdeckung auf PC):** Liegt der beste Treffer unterhalb der Schwelle, gibt der Assistent deterministisch aus: *„Dazu habe ich aktuell keinen geprüften Fakt in meiner Offline-Wissensbank gespeichert.“*

### 3.3 Verifizierte `100.000`-Antworten-Benchmark-Bilanz
* **Wissensbank-Umfang:** `16.035` byte-genau geprüfte Fakten (`0` defekte Offsets, `0` Dubletten).
* **Fangfragen-Abwehr (`5.000` Fantasie- & Echtzeitfragen):** **`5.000 / 5.000` (`100,00 %` Abwehr | `0` Halluzinationen)**.
* **Umformulierte Fach- & Co-Pilot-Abfragen (`95.000` Tests):** **`84,09 %` bis `> 90 %`** direkte Trefferquote trotz verschachtelter Satz-Präfixe.

---

## 4. Studio-HD-Sprachausgabe (`44,1 kHz` PCM WAV – Katja & Conrad)

* **Natives PSP-Hardware-Format:** Alle Sprachclips unter `ms0:/PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE/` liegen als unkomprimiertes **`44.100 Hz / 16-Bit Mono PCM WAV`** vor, sodass die PSP-CPU keine MP3-Dekodierlast hat.
* **Zwei-Stimmen-Rollenverteilung:**
  * **`de-DE-KatjaNeural`:** Standard-Wortschatz für Lexikon-, Geografie-, Technik- und Alltagsantworten.
  * **`de-DE-ConradNeural`:** Markante Einsatz-Stimme für Alarm- und Signalwörter (*Achtung, Alarm, Warnung, Luftnotfall, Squawk, Blackout, Hochwasser, Blitzschutz, Gasgeruch*).
* **Audio-Mastering-Kette (`ffmpeg`):** Umlaut-Rückwandlung (`ae` → `ä`, `oe` → `ö`, `ue` → `ü`), präzises Stille-Trimming am Anfang/Ende (`silenceremove`) und Dynamik-Normalisierung (`dynaudnorm`).

---

## 5. Autonomer PC-Co-Pilot & Dual-Server-Verbund (`32` Produktions-Module)

Alle Skripte liegen im Verzeichnis `02_PSP_KI_Assistent_DE/Notfall_Ueberwachungs_Module/` sowie auf dem Memory Stick unter `ms0:/CODE/`.

### 5.1 Hardware-Aufteilung im Heimnetzwerk
* **Server `.100` (`192.168.178.100` – Debian, Core2Duo E8400, `4 GB` RAM, Dual-RTL-SDR):**
  * Betreibt sparsam ohne KI-Last die beiden USB-Tuner (`00001090` für `1090 MHz` ADS-B via `readsb`/`dump1090` auf Port `30003`, `00000100` für Scanner/APRS/Wettersatelliten), `Mosquitto MQTT`, `Node-RED` und `Home Assistant`.
* **Server `.101` (`192.168.178.101` – Ubuntu, i7-4930K, `16 GB` RAM, GTX 1080 + GTX 960):**
  * **GTX 1080 (`8 GB VRAM`):** Führt **Qwen 3.5** (`Ollama` Port `11434`) für tiefgehende Lagebewertungen und Code-Generierung aus.
  * **GTX 960:** Führt **Faster-Whisper** für lokale Funkspruch-Transkription (`121,500` / `145,500 MHz`) aus.
  * **CPU & Web-Server (`Port 8090` / `8091`):** Betreibt das **Unified Command-Center** mit der `16.035`-Fakten-`wissen.bin`, `SQLite`-Blackbox und `Piper`-TTS.

### 5.2 Vollständiges Modulverzeichnis (`01` bis `32`)
1. **`01_adsb_emergency_watch.py`:** Überwacht `dump1090`/`readsb` (`Port 30003`) auf Squawk `7700`/`7600`/`7500` sowie Notsinkflüge (`<= -3.500 ft/min`) und berechnet Distanz/Peilung zu Julbach/Haiming.
2. **`02_emergency_sdr_scan.sh`:** Steuert RTL-SDR Stick 2 (`rtl_fm` + `sox`) auf `121,500 MHz` und Notfunkkanälen mit automatischer Sprachaktivierung (`silence`).
3. **`03_weather_fusion_alert.py`:** Verknüpft Luftdruckabfall (`>= 2,0 hPa/h`), Taupunkt und Kurzwellen-QRN-Rauschen zu Gewitter- und Glättewarnungen.
4. **`04_power_watchdog.py`:** Berechnet `LiFePO4`-Restlaufzeiten und löst bei Netzausfall und `SOC <= 20 %` automatisch Lastabwurf (`QRP 5 W` + Funkwache) aus.
5. **`05_sdr_self_heal.sh`:** Überwacht freien Speicherplatz (`< 5 %` bereinigt älteste Ringpuffer-WAVs) und startet abgestürzte Decoder neu.
6. **`06_offline_time_sync.py`:** Synchronisiert die Systemuhr ohne Internet per `USB-GPS` (`$GPRMC`/`$GNRMC`) auf unter `0,5 s` für `FT8`/`JS8Call`.
7. **`07_js8_aprs_bridge.py`:** Erzeugt `APRS`-Notfallpakete (`WIDE1-1,WIDE2-1`) und sendet `JS8Call`-Schwachsignalnachrichten (`TCP Port 2442`).
8. **`08_cw_beacon_gen.py`:** Generiert ohne Zusatzbibliotheken saubere `800-Hz`-CW-Morse-WAV-Dateien für akustische oder VOX-Funkaussendung.
9. **`09_blackbox_and_hud.py`:** Unveränderliches `SQLite`-Einsatzlogbuch (`copilot_blackbox.db`) mit schlankem Notfall-Web-HUD.
10. **`10_master_copilot_orchestrator.py`:** Zentraler Hintergrund-Dienst, der Wachhund-Threads, Prioritäts-Alarme (`Prio 1–3`) und Offline-Sprachausgabe koordiniert.
11. **`11_pc_copilot_chat_and_api.py`:** Schnelle Wissensbank- & Blackbox-REST-API (`/api/ask?q=...` auf Port `8091`) mit Code-Pflichtabgleich.
12. **`12_live_sensor_adapters.py`:** Liest lokale Festplatten-, RAM- und `NVIDIA`-GPU-Temperatursensoren aus.
13. **`13_satellite_and_band_scheduler.py`:** Plant `NOAA`-/`ISS`-Überflüge (`137` / `145,8 MHz`) und schaltet Stick 2 nach `UTC`-Uhrzeit, `SFI` und `K-Index` zwischen `10m/15m/20m` (Tag) und `40m/80m NVIS` (Nacht).
14. **`14_auto_briefing_and_adif_logger.py`:** Erstellt automatische Lagebriefings und schreibt standardkonforme `ADIF 3.1.4`-Logbücher (`copilot_qso_log.adi`).
15. **`15_interactive_qrh_assistant.py`:** Führt interaktiv Schritt für Schritt durch `QRH`-Notfallchecklisten (*Blackout, Hochwasser, Gasgeruch, Gewitter*).
16. **`16_whisper_radio_transcriber.py`:** Lokale `CUDA`-`Whisper`-Spracherkennung für Funkmitschnitte mit Schlüsselwort-Alarm (*Mayday, Notfall, Hochwasser*).
17. **`17_predictive_pattern_engine.py`:** Lineare Regressions-Prognose (`ETA` bis zur Sturmschwelle) und `ADS-B`-Formationsflug-Erkennung.
18. **`18_mesh_sync_and_deadman.py`:** Multi-Knoten-Synchronisation (`PC` ↔ `PSP` ↔ `LoRa/APRS`) und scharfschaltbarer **Dead-Man-Switch**.
19. **`19_hardware_watchdog_and_recovery.py`:** Hardware-Watchdog-Heartbeat (`/dev/watchdog` / USB-Serial) und `RTL2832U`-USB-Reset.
20. **`20_inn_flood_and_lightning_guard.py`:** Überwacht Keller-Wassermelder, Inn-Pegel und Blitzabstand und schaltet das `12V`-Koaxrelais stromlos **Fail-Safe auf Erde**.
21. **`21_offline_vault_and_backup.py`:** Erstellt `SHA256`-geprüfte Mehrfach-Sicherungen von Blackbox und `ADIF`-Logbuch auf PC, USB und SD-Karte.
22. **`22_unified_command_center.py`:** Vereinigtes Live-Web-Command-Center auf **Port `8090`** (Stick-2-Plan, KI-Chat, `QRH`-Schnellstart-Buttons und Blackbox-Live-Log).
23. **`23_system_integration_selftest.py` bis `32_synth_missing_100k_audio.py`:** Automatisierte Integrations-, Forensik-, `100.000`-Antworten-Self-Heal- und `44,1 kHz` Studio-HD-Audio-Testsuites sowie `config_copilot.json` und Autostart-Installer (`Windows Task` & `Linux systemd`).

---

## 6. Schnellstart-Befehle & Aktuelle Systemgrenzen

### 6.1 Schnellstart auf dem PC
* **Command-Center starten:** `python3 02_PSP_KI_Assistent_DE/Notfall_Ueberwachungs_Module/22_unified_command_center.py` → danach im Browser (oder auf der PSP im Tilefinch-Browser) **`http://localhost:8090`** öffnen.
* **Gesamtsystem-Forensik prüfen:** `python3 02_PSP_KI_Assistent_DE/Notfall_Ueberwachungs_Module/27_extreme_heart_and_soul_check.py`.

### 6.2 Bekannte technische Grenzen & Praxishinweise
1. **Offline-Betrieb ohne Internet:** Ohne Netzverbindung arbeitet das System 100 % autark mit `wissen.bin`, `FHQ4`/`Qwen 3.5` und lokalen `GPS`-/Funk-Sensoren; aktuelle Börsen- oder Nachrichten-Echtzeitdaten stehen offline nicht zur Verfügung.
2. **Speicherbudget der PSP-1001 (`32 MB` RAM):** `wissen.bin` sollte auf der PSP unter `~2,7 MB` (`~16.500` Fakten) bleiben, damit stets ausreichend RAM-Reserve für Chat-Verläufe und `44,1 kHz` Audio-Puffer vorhanden ist.
3. **Hardware-Verdrahtung:** Für automatische Pegel-, USV- und Koaxrelais-Schaltungen müssen die jeweiligen seriellen Ports und Schwellenwerte einmalig in `config_copilot.json` eingetragen werden.
