import json
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")

CODE_KB = [
    ("Wie baut man einen Python-Wachhund fuer dump1090 ADS-B Notfaelle?",
     "Python ADS-B-Watchdog: Verbindet sich per socket.create_connection(('127.0.0.1', 30003)) mit dump1090 SBS, parst MSG-Zeilen, prueft Squawk in {'7700','7600','7500'} oder Sinkrate <= -3500 ft/min und berechnet Haversine-Distanz zu Haiming."),
    ("Wie scannt man mit rtl_fm und sox automatisch Notfunkfrequenzen?",
     "Bash SDR-Notfallscanner: rtl_fm -d 00000100 -M am -f 121.500M -s 16k -l 45 -g 42 | sox -t raw -r 16k -e signed -b 16 -c 1 - out.wav silence 1 0.2 3% 1 2.5 3% zeichnet automatisch nur echte Funksprueche auf."),
    ("Wie programmiert man eine Wetter- und Unwetter-Fusion in Python?",
     "Python Wetter-Fusion: Berechnet Luftdruckabfall (hpa_1h_ago - hpa_now) und Taupunkt (temp - (100 - rh)/5); bei Abfall >= 2,0 hPa/h plus QRN-Rauschen wird sofort PRIO-3-Gewitteralarm zum Antennen-Abstecken ausgeloest."),
    ("Wie programmiert man einen Akku-Lastabwurf Power-Watchdog in Python?",
     "Python Power-Watchdog: Berechnet Restlaufzeit in Stunden = (Volt * Ah * SOC * 0.9) / Watt und beendet bei Netzausfall und SOC <= 20 Prozent per pkill nicht kritische GPU-Prozesse fuer reinen QRP-5W-Notfunkbetrieb."),
    ("Wie baut man ein Linux-Selbstheilungs-Skript fuer RTL-SDR und Speicherplatz?",
     "Bash Watchdog Self-Heal: Prueft mit df freien Speicher (< 5 Prozent loescht aelteste WAV-Mitschnitte im Ringpuffer) und startet abgestuerzte Decoder wie readsb oder dump1090 ueber systemctl restart automatisch neu."),
    ("Wie synchronisiert man die Systemuhr ohne Internet per GPS NMEA in Python?",
     "Python GPS-Zeitsync: Liest mit pyserial $GPRMC/$GNRMC vom USB-GPS, prueft Status 'A' (gueltig), extrahiert UTC-Uhrzeit und Datum und setzt die Systemuhr exakt per sudo date -u -s 'YYYY-MM-DD HH:MM:SS'."),
    ("Wie erzeugt man ein APRS-Notfallpaket und eine JS8Call-Nachricht in Python?",
     "Python APRS/JS8Call-Bridge: Formatiert APRS als 'CALL>APRS,WIDE1-1,WIDE2-1:=4812.81N/01253.49EE_TEXT' und sendet JS8Call-Textnachrichten per JSON {'type':'TX.SEND_MESSAGE','value':text} an TCP-Port 2442."),
    ("Wie generiert man ein CW-Morse-Notruf-WAV in Python ohne Zusatzbibliotheken?",
     "Python CW-Generator: Erzeugt mit math.sin(2*pi*800*i/sr) und dem Standardmodul wave eine 800-Hz-Sinuswelle (Dit = 1.2/WPM Sekunden, Dah = 3*Dit) als 16-Bit-PCM-WAV fuer akustische oder VOX-Funkaussendung."),
    ("Wie baut man ein SQLite-Blackbox-Logbuch und lokales Notfall-Web-HUD in Python?",
     "Python Blackbox & HUD: Speichert Alarme mit UTC-Zeitstempel in sqlite3 (copilot_blackbox.db) und liefert sie ueber http.server auf Port 8090 als schlanke HTML-Statusseite fuer PC, Smartphone und PSP-Browser aus.")
]

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in CODE_KB:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Code-Wissensbausteine gespeichert: +{add} Eintraege!")
