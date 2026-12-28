# Changelog – PSP-1000 32MB Ultimate Suite (2026)

## [v2026.17] – 2026-12-28 (14-Module Complete Edition)
### Neu hinzugefügt
- **Modul 13 (`13_PSP_Oscilloscope`):** 2-Kanal-Oszilloskop (Headset-ADC) & Funktionsgenerator (Sinus, Rechteck, Sägezahn, Dreieck) mit Auto-Trigger.
- **Modul 14 (`14_PSP_Hardware_Lab`):** Akku-Syscon-Telemetrie (Spannung in mV, Temperatur in °C, Restlaufzeit) & Analog-Stick-Drift-Kalibrator (`ms0:/seplugins/analog_cal.cfg`).
- **System-Copilot Switcher (`copilot_switcher.prx`):** Direktstart aller Suite-Module per `[L + R + NOTE + Taste]` und verlustfreier In-Game-BMP-Screenshot per `[NOTE + R]` nach `ms0:/PICTURE/`.

### Verbessert
- **PSP Earth Pro 3D (`v4.0`):** Reine VFPU-Matrix-Engine (`-lpspgum_vfpu`), `512×256` EDRAM-Satellitentextur, Echtzeit-Sonnenstand (`RTC`), 3D-Tilt, ISS-Live-Orbit, 3D-Pin-Labels & Koordinaten-Suche (`[L + START]`).
- **SDR++ PSP-1000 (`v9.0`):** WFM-Stereo-Ausgabe, `1090 MHz` ADS-B Flugzeugradar, automatischer CSV-Bandscanner (`ms0:/SDR/bandscan.csv`), IIR-Audio-Notch-Filter & User-Mode USB-RTL2832U/R828D.
- **XMB-Design:** Einheitliche `144×80` Icons (`ICON0.PNG`) und `480×272` Vollbild-Hintergründe (`PIC1.PNG`).
