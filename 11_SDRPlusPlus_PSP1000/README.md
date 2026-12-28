# SDR++ PSP-1000 v7.0 (32MB Ultimate Edition)

## Empfangsquellen
1. **Interner SDR-Empfaenger (Offline):** Sofort einsatzbereit inkl. UKW-, Flugfunk- und 2m-Testsignalen.
2. **Eigener USB RTL2832U + R820T2 Treiber (`[L + O]`):** Nutzt das native PSP-USB-Subsystem (`usb_rtlsdr.h` mit `VID 0x0BDA / PID 0x2838`, erfordert OTG-Y-Kabel mit externer 5V-Einspeisung).
3. **WLAN `rtl_tcp` Streaming (`[SELECT]` / `[L + SELECT]` IP):** Streamt Live-Funk vom Windows-PC oder Raspberry Pi auf die PSP.
   - Auf Windows einmalig mit **Zadig** den Treiber des RTL2832U-Sticks auf **WinUSB** umstellen.
   - Danach `rtl_tcp_start.bat` starten und auf der PSP mit `[L + SELECT]` die PC-IP eingeben.
