import json, os, subprocess

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
OUT_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_v2_de.jsonl")
SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."

SPEZIAL_V2 = [
    ("Wie funktioniert der 3DMark Benchmark auf der PSP?", "3DMark PSP-1001 berechnet die drei Benchmarks Fire Strike, Time Spy und Port Royal in Echtzeit auf dem Grafikchip der PSP und ermittelt Grafikpunkte, Prozessorpunkte sowie einen Gesamt-Score."),
    ("Was misst der 20-Loop Stress-Test in 3DMark?", "Der Stress-Test wiederholt einen Benchmark zwanzig Mal hintereinander und prueft, ob die Bildrate mindestens siebenundneunzig Prozent stabil bleibt."),
    ("Wie oeffnet man den 3D-Modell-Viewer in 3DMark?", "Im Hauptmenue von 3DMark drueckt man die Viereck-Taste, um alle fuenf High-Poly-Modelle mit dem Analog-Stick frei um dreihundertsechzig Grad zu drehen und mit den Schultertasten heranzuzoomen."),
    ("Wo liegt Haiming und was macht den Ort besonders?", "Haiming liegt in Oberbayern im Landkreis Altoetting genau am Zusammenfluss von Inn und Salzach auf rund dreihundertzweiundsechzig Metern Hoehe."),
    ("Welche Fluesse fliessen bei Haiming zusammen?", "Bei Haiming muendet die aus Salzburg kommende Salzach in den Inn, der weiter in Richtung Passau zur Donau stroemt."),
    ("Wie weit ist Burghausen von Haiming entfernt?", "Burghausen liegt nur wenige Kilometer suedlich von Haiming an der Salzach und ist beruehmt fuer die laengste Burganlage der Welt mit eintausendeinuendfuenfzig Metern Laenge."),
    ("Was macht der SuiteManager auf der PSP?", "Der SuiteManager zeigt Systeminformationen, Taktfrequenz, Akkuspannung und freien Arbeitsspeicher an und verwaltet aktive Plugins sowie die Display-Kalibrierung."),
    ("Wie nutzt man das Oszilloskop auf der PSP-1001?", "Das PSP-Oszilloskop misst Audiosignale ueber den Headset-Mikrofoneingang, zeigt die Wellenform in Echtzeit an und enthaelt einen eingebauten Funktionsgenerator."),
    ("Wofuer dient das Hardware Lab Modul?", "Das Hardware Lab liest ueber einen Kernel-Treiber die exakte Akkuspannung in Millivolt und die Zelltemperatur in Grad Celsius aus dem Syscon-Chip aus und kalibriert den Analog-Stick."),
    ("Was kann der CX File Explorer auf der PSP?", "Der CX File Explorer ist ein vollstaendiger Dateimanager mit Papierkorb, Speicheranalyse sowie Netzwerkzugriff per WLAN ueber FTP, SMB und DLNA."),
    ("Was macht der WaveOS Audio Player?", "WaveOS spielt Musikdateien ab und bietet einen Equalizer, Raumklang-Effekte sowie eine laufende Titelanzeige fuer andere Suite-Module."),
    ("Wozu dient der PSPFlipper?", "PSPFlipper nutzt die Infrarot-Schnittstelle der PSP-1000 als Universalfernbedienung, scannt WLAN-Netzwerke und fuehrt USB-Tastaturmakros aus."),
    ("Wie funktioniert der Tilefinch Browser auf 32 MB RAM?", "Tilefinch ist ein speichersparender Webbrowser fuer die PSP-1000 mit moderner TLS-Verschluesselung und angepasster Seitendarstellung fuer das Breitbilddisplay."),
    ("Was ist DratiniFS auf der PSP?", "DratiniFS ist ein spezieller Dateisystem-Treiber, mit dem die PSP-1000 auch grosse Speicherkarten im exFAT-Format bis zwei Terabyte lesen kann."),
    ("Wie speichere ich mir eigenes Wissen in deinen Speicher?", "Schreibe einfach merke Doppelpunkt gefolgt von deiner Frage, einem Gleichheitszeichen und der gewuenschten Antwort. Ich speichere den Eintrag dauerhaft auf dem Memory Stick."),
    ("Was passiert wenn du eine Antwort nicht sicher weisst?", "Wenn zu einer Frage keine gesicherten Informationen in meiner Offline-Wissensbank vorliegen, sage ich das offen, statt eine falsche Antwort zu erfinden."),
    ("Warum hat die PSP-1000 einen Infrarot-Anschluss?", "Sony hat in die erste Baureihe PSP-1000 oben eine IrDA-Infrarot-Schnittstelle eingebaut, die spaeter bei der PSP-2000 und PSP-3000 eingespart wurde."),
    ("Wie hoch ist der maximale Prozessor-Takt der PSP?", "Der MIPS-R4000-Hauptprozessor der PSP arbeitet standardmaessig mit zweihundertzweiundzwanzig Megahertz und laesst sich per Custom Firmware auf dreihundertdreiunddreissig Megahertz ueberschalten."),
    ("Was ist der Unterschied zwischen Gleichspannung und Wechselspannung?", "Bei Gleichspannung bleibt die Polaritaet zeitlich konstant wie bei einem Akku, waehrend Wechselspannung ihre Polaritaet periodisch wie im Stromnetz mit fuenfzig Hertz aendert."),
    ("Wie berechnet man den elektrischen Widerstand?", "Nach dem Ohmschen Gesetz berechnet man den Widerstand R, indem man die Spannung U durch die Stromstaerke I teilt, also R gleich U geteilt durch I in Ohm."),
    ("Wozu dient ein Kondensator in einer Schaltung?", "Ein Kondensator speichert elektrische Ladung in einem elektrischen Feld, glaettet Versorgungsspannungen und blockiert Gleichstrom, waehrend Wechselstrom passieren kann."),
    ("Was macht ein Transistor?", "Ein Transistor ist ein elektronisches Halbleiterbauteil, das kleine Steuerstroeme verstaerkt oder als schneller elektronischer Schalter arbeitet."),
    ("Wie erkennt man einen Kurzschluss?", "Bei einem Kurzschluss sinkt der elektrische Widerstand nahe null Ohm, sodass ein extrem hoher Strom fliesst und die Spannung zusammenbricht."),
    ("Was bedeutet FFT im SDR-Empfaenger?", "FFT steht fuer schnelle Fourier-Transformation und zerlegt ein empfangenes Funksignal in seine einzelnen Frequenzanteile fuer das Spektrum und Wasserfalldiagramm."),
    ("Was ist der Unterschied zwischen AM und FM Funk?", "Bei Amplitudenmodulation wird die Signalstaerke der Traegerwelle veraendert, waehrend bei Frequenzmodulation die Frequenz veraendert wird, was deutlich stoerungsfester klingt."),
    ("Auf welcher Frequenz senden Flugzeuge ihre Position?", "Flugzeuge senden ihre ADS-B-Positionsdaten auf eintausendneunzig Megahertz aus, sodass sie mit einem SDR-Empfaenger auf einer Karte verfolgt werden koennen."),
    ("Was bedeutet die Einheit Dezibel?", "Dezibel ist ein logarithmisches Verhaeltnismass fuer Signalpegel, Daempfung oder Antennengewinn, wobei drei Dezibel ungefaehr einer Verdopplung der Leistung entsprechen."),
    ("Warum ist der Himmel am Tag blau?", "Die Molekuele der Erdatmosphaere streuen das kurzwellige blaue Sonnenlicht viel staerker in alle Richtungen als das langwellige rote Licht."),
    ("Warum entsteht bei Gewitter erst Blitz und dann Donner?", "Licht breitet sich mit rund dreihunderttausend Kilometern pro Sekunde fast augenblicklich aus, waehrend Schall in der Luft nur etwa dreihundertdreiundvierzig Meter pro Sekunde schafft."),
    ("Wie viel Grad hat kochendes Wasser auf Meereshoehe?", "Reines Wasser siedet auf Meereshoehe bei normalem Luftdruck genau bei einhundert Grad Celsius."),
    ("Was ist der Unterschied zwischen RAM und Flash-Speicher?", "RAM ist ein sehr schneller Arbeitsspeicher, der seinen Inhalt beim Ausschalten verliert, waehrend Flash-Speicher auf der SD-Karte Daten dauerhaft ohne Strom behaelt."),
    ("Wie viel Speicherplatz hat ein Gigabyte?", "Ein Gigabyte entspricht eintausendvierundzwanzig Megabyte beziehungsweise rund einer Milliarde Byte."),
    ("Danke fuer deine Hilfe!", "Sehr gerne! Wenn du weitere Fragen zu deiner PSP, zu Elektronik, Funktechnik oder zur Region hast, helfe ich dir jederzeit weiter."),
    ("Guten Morgen oder Hallo!", "Hallo! Ich bin dein lokaler deutscher PSP-Assistent und stehe dir komplett offline mit schnellen und geprueften Antworten zur Seite.")
]

with open(OUT_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V2:
        rec = {"messages": [{"role": "system", "content": SYS}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]}
        f.write(json.dumps(rec, ensure_ascii=False) + "\n")

print(f"Erzeugt: {OUT_JSONL} ({len(SPEZIAL_V2)} hochpraezise deutsche Spezial-Q&As)")
subprocess.run(["python3", os.path.join(TRAIN_DIR, "merge_all_wissen_bin.py")], check=True)
