# PSP-KI-Assistent DE & Autonomer Co-Pilot – Wissens-, Trainings- & Systemdokumentation (v2026.31)

Dieses Dokument beschreibt den aktuellen Gesamtaufbau des lokalen deutschen Sprachmodells (**Falcon-H1-90M-v6**), der deduplizierten Wissensdatenbank (**`wissen.bin`** mit **16.035** Fakten auf der Speicherkarte bzw. **5.992** selbst verfassten Fakten im GitHub-Repository), der **44,1 kHz Studio-HD-Sprachausgabe** sowie der **32 autonomen PC-Co-Pilot- & Dual-RTL-SDR-Module** für den Standort **Julbach / Kirchdorf am Inn / Haiming (JN68KF)**.

---

## 1. Live-System- & Echtzeit-Funktionen auf der PSP-1001 (`32 MB` RAM)

* **Syscon-Hardware- & Akku-Telemetrie:** Auslesen von Batteriespannung (`mV`), Ladestand (`%`), Zelltemperatur (`°C`) und Netzbetrieb über `scePower`.
* **Systemtakt & Speicherbudget:** Live-Anzeige von CPU- (`333 MHz` / `443 MHz`) und Systembus-Takt sowie Heap-Verbrauch (`wissen.bin` belegt nur `~2,5 MB` im `32-MB`-RAM).
* **Echtzeituhr (`RTC`) & HF-Wellenlängenrechner:** Exakte Berechnung von Wellenlänge $\lambda$, Halbwellendipol-Länge, `SWR`, `dBm`/`Watt`, Ohmschem Gesetz und `LiFePO4`-Restlaufzeiten.
* **Eigenes Offline-Wissen (`user_wissen.txt`):** Über den Chat-Befehl `merke: Frage = Antwort` lassen sich direkt auf der PSP neue Fakten dauerhaft speichern.
* **WLAN-Brücke zum PC-Co-Piloten:** Über den **Tilefinch-Browser** greift die PSP direkt auf das PC-Command-Center (`Port 8090` / `8091`) zu.

---

## 2. Aufbau der Wissensdatenbank (`wissen.bin` / `WDB1`-Format)

Die Wissensbank wurde vollständig dedupliziert, von unstrukturierten Dialog-Fragmenten bereinigt und in folgende Fachgebiete gegliedert:

1. **Co-Pilot-Entscheidungsregeln & Lagebild Inn-Salzach (`Julbach / Kirchdorf am Inn / Haiming`):**
   * Einordnung von Überflügen, Anflugkorridoren (**München `EDDM`**, **Salzburg `LOWS`**), **Maidenhead-Locatoren (`JN68KF` / `JN68LF`)**, Hochwasser-Pegeln von **Inn & Salzach** sowie lokalen Relais (**`DB0VO`**, **`OE2XGR`**, **`DB0WV`**).
2. **Luftfahrt, `ADS-B` & Fluglotsen-Referenz:**
   * Transponder-Notfallcodes (**`7700`**, **`7600`**, **`7500`**), ICAO-Hex-Blöcke (inkl. Bundeswehr **`3F0000–3FFFFF`**), Flugflächen (`FL100`–`FL450`), Knoten-zu-km/h-Tabellen und **Welt- & DACH-Flughäfen** mit Kompasspeilung und Entfernung.
3. **Amateurfunk, Dual-RTL-SDR & Notfunk (`NVIS` / Satelliten):**
   * Bandpläne (`160m` bis `70cm`), `ITU`-Rufzeichen-Präfixblöcke (`DA–DR`, `OE`, `HB`, `JA–JS`, `K`, `VK`), `CW`-Q-Gruppen, `APRS`, `JS8Call`, `FT8`, `NOAA`-Wettersatelliten (`137 MHz`), `ISS` (`145,800` / `145,825 MHz`) und Zeitzeichen **`DCF77` (`77,5 kHz`)**.
4. **Cockpit-`QRH`-Notfallchecklisten & Krisenvorsorge:**
   * Sofortmaßnahmen für **Blackout**, **Hochwasser im Keller**, **Gasgeruch**, **Gewitter-Blitzschutz (Koax-Erdung)**, **Unterkühlung**, **Verbrennungen**, **Herzdruckmassage** und **Notwasser-Aufbereitung**.
5. **Elektronik, Pinouts, Werkstatt & Lichttechnik:**
   * 4-Band-Widerstandsfarbcodes, `E24`-Normwerte, `DMX-512` DIP-Schalter (`1–512`), Stecker-Belegungen (**`RJ45 T568B`**, **`USB`**, **`XLR`**, **`RS232`**, **`OBD2`**, **`Raspberry Pi GPIO`**), `ESP32` und `Linux`-/`Python`-Code-Snippets.
6. **Allgemeines Weltwissen & Geografie:**
   * Geprüfte Fakten zu Physik, Chemie, Astronomie, Geografie, Geschichte und Alltag.

---

## 3. Modell-Architektur, Training (`v1` bis `v6`) & `VFPU`-Beschleunigung

* **Stufenweises Anti-Forgetting-Training (`Falcon-H1-90M-v6`):**
  * Basierend auf dem deutschen `Falcon-H1-90M`-Hybridmodell (`Mamba` + `Attention`) wurde das Modell über mehrere LoRA-Stufen (`v3` → `v4` → `v5` → `v6`) auf einer ausgewogenen Mischung aus Weltwissen, Co-Pilot-/Funkregeln, `100k`-Healed-Formulierungen und expliziten **„Unbekannt“-Ablehnungen** trainiert.
* **4-Bit-Quantisierung (`model.fhq4`) & `VFPU`-Kernels (`falcon_q4_psp.c`):**
  * Alle Matrix-Vektor-Multiplikationen und Aufmerksamkeits-Scores laufen direkt in den Hardware-Vektorregistern (`VFPU`) der Sony PSP-1001.
* **88-Punkte-Anti-Halluzinations-Guardrail (`psp_knowledge.c` & `11_pc_copilot_chat_and_api.py`):**
  * Exakte Wortgrenzenprüfung für Zahlen (`DMX 17`), Pflichtabgleich für Großbuchstaben-Codes (`JA`, `PM95`, `DB0VO`) und eine Mindest-Trefferschwelle (`88` bzw. `78` Punkte) verhindern Halluzinationen bei Fangfragen (`100 %` Abwehr in `5.000` Fangfragen-Tests).

---

## 4. Studio-HD-Sprachausgabe (`44,1 kHz` PCM WAV – Katja & Conrad)

* **Natives PSP-Hardware-Audio (`44.100 Hz / 16-Bit Mono PCM`):** Alle Sprachschnipsel in `TTS_VOICE/` werden über `edge-tts` (`de-DE-KatjaNeural` für Standardwörter, `de-DE-ConradNeural` für Co-Pilot- & Notfall-Signalwörter) mit Umlaut-Rekonstruktion, Stille-Trimming (`silenceremove`) und Dynamik-Normalisierung (`dynaudnorm`) erzeugt.

---

## 5. Autonome PC-Co-Pilot- & Dual-RTL-SDR-Architektur (`Notfall_Ueberwachungs_Module/`)

Für den 24/7-Einsatz auf dem PC-Verbund (**`.100` Debian Dual-RTL-SDR-Node** + **`.101` Ubuntu Dual-GPU KI-Server**) stehen **32 modulare Skripte** bereit:

* **Sensorik & Funk (`01`–`08`, `13`, `20`):** `ADS-B`-Notfall-Wachhund (`Squawk 7700/7600/7500`), `rtl_fm`-Notfunkscanner, Satelliten- & Tag/Nacht-Band-Scheduler, `GPS`-NMEA-Zeitsync, `APRS`/`JS8Call`-Bridge, `CW`-Morse-Generator und Inn-Hochwasser-/Blitzschutz-Koaxrelais-Steuerung (Fail-Safe geerdet).
* **KI, Prognose & Selbstheilung (`10`–`12`, `14`–`19`, `21`–`22`):** Master-Orchestrator, `RTX`-`Whisper`-Funkspruch-Transkription, prädiktive Trend- & Formationsflug-Engine, Multi-Knoten-Mesh & Dead-Man-Switch, interaktive `QRH`-Schritt-für-Schritt-Führung, `SQLite`-Blackbox, `ADIF-3.1.4`-Logger, `SHA256`-Multi-Backup und das vereinigte **Web-Command-Center (`Port 8090`)**.
* **Qualitätssicherung & Benchmarks (`23`–`32`):** Automatisierte System-Audits, Byte-Forensik für `WDB1`, Live-HTTP-Socket-Tests und `100.000`-Antworten-Self-Healing-Benchmarks.

---

## 6. Aktuelle Systemgrenzen & Praxishinweise

1. **Offline-Betrieb ohne Internet:** Ohne aktive Netzverbindung nutzt der Co-Pilot ausschließlich seine lokale `wissen.bin`, `FHQ4`/`Qwen`-Modelle sowie lokale `GPS`-, `DCF77`- und `RTL-SDR`-Sensoren.
2. **Speicherbudget der PSP-1001 (`32 MB` RAM):** `wissen.bin` sollte auf der `32-MB`-Konsole unter `~2,7 MB` (`~16.500` Einträge) bleiben, damit stets genug Heap-Reserve für Chat-Verläufe und `44,1 kHz` Audio-Puffer frei bleibt.
3. **Echtzeit-Sensorik:** Für Pegel-, Wetter- und Relais-Automationen müssen die jeweiligen lokalen COM-/USB-Ports in `config_copilot.json` hinterlegt sein.
