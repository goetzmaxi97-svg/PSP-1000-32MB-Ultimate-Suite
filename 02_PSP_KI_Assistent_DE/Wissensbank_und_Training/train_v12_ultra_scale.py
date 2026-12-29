import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V12_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_v12_ultra.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

qa_pairs = []

BANDS = [
    ("27 Megahertz CB Funk", 27.0, 11.10, 277.5, "lizenzfreien Jedermannfunk im Kurzwellenbereich"),
    ("88 bis 108 Megahertz UKW Rundfunk", 98.0, 3.06, 76.5, "analogen Stereo-Hoerfunk mit RDS-Kennung"),
    ("118 bis 137 Megahertz Flugfunk", 127.5, 2.35, 58.8, "amplitudenmodulierte Sprachkommunikation zwischen Piloten und Flugsicherung"),
    ("144 bis 146 Megahertz Zwei-Meter-Band", 145.0, 2.07, 51.7, "den regionalen VHF-Amateurfunk und Relaisbetrieb"),
    ("156 bis 162 Megahertz Seefunk", 159.0, 1.89, 47.2, "den UKW-Sprechfunk auf Binnenwasserstrassen und Meeren"),
    ("400 bis 406 Megahertz Wettersonden", 403.0, 0.74, 18.6, "aufsteigende Wetterballons mit Temperatur- und Windtelemetrie"),
    ("430 bis 440 Megahertz Siebzig-Zentimeter-Band", 435.0, 0.69, 17.2, "den UHF-Amateurfunk sowie digitale Betriebsarten"),
    ("433 Komma 92 Megahertz ISM Band", 433.92, 0.69, 17.3, "drahtlose Wettersensoren, Garagentore und Funkschluessel"),
    ("446 Megahertz PMR446 Funk", 446.0, 0.67, 16.8, "anmeldefreie Handfunkgeraete bis fuenfhundert Milliwatt Sendeleistung"),
    ("868 Megahertz LoRa und Smart Home", 868.0, 0.35, 8.6, "energiesparende Funksensoren und LoRaWAN-Netzwerke"),
    ("1090 Megahertz ADS-B Flugzeugradar", 1090.0, 0.275, 6.9, "automatische Positions- und Hoehenmeldungen von Verkehrsflugzeugen"),
    ("1575 Komma 42 Megahertz GPS Satelliten", 1575.42, 0.19, 4.8, "die weltweite Satellitennavigation ohne Internetverbindung"),
    ("2400 Megahertz WLAN und Bluetooth", 2412.0, 0.124, 3.1, "drahtlose Heimnetzwerke und die WLAN-Schnittstelle der PSP-1000"),
]
for name, f_mhz, lam_m, q_cm, desc in BANDS:
    qa_pairs.append((f"Wofuer wird der Frequenzbereich {name} genutzt?", f"Der Frequenzbereich um {name} dient fuer {desc}. Die volle Wellenlaenge betraegt rund {str(lam_m).replace('.', ' Komma ')} Meter."))
    qa_pairs.append((f"Wie lang ist eine Viertelwellen Antenne fuer {name}?", f"Fuer {name} hat ein Viertelwellen-Strahler eine optimale Laenge von rund {str(q_cm).replace('.', ' Komma ')} Zentimetern."))

MODULES = [
    ("01 ARK-5 Lite32 CFW", "angepasste Custom Firmware mit vierhundertdreiundvierzig Megahertz VSH-Unterstuetzung, Recovery-Menue und direkt integrierten Flash-Plugins fuer die PSP-1000"),
    ("02 PSP KI Assistent DE", "vollstaendig lokaler deutscher Offline-Assistent mit Anti-Halluzinations-Wissensbank, Taschenrechner und zwei Neural-HD-Stimmen"),
    ("03 Plugins 32MB Optimiert", "speicherschonende Hintergrund-Treiber fuer Bildschirmfotos per Note plus R, den App-Switcher per L plus R plus Note sowie Grafik- und Speicherkarten-Beschleunigung"),
    ("04 Tilefinch 2026 Browser", "moderner TLS-1.3-Webbrowser mit Extra-Speicher-Nutzung und Kachel-Darstellung fuer die zweiunddreissig Megabyte RAM der PSP-1000"),
    ("05 PSPFlipper 32MB", "kompaktes Multifunktionswerkzeug mit Infrarot-Universalfernbedienung ueber den IrDA-Port, WLAN-Scanner und USB-Tastaturmakros"),
    ("06 SuiteManager 32MB", "zentrale Systemverwaltung mit Echtzeit-Diagnose, Display-Kalibrierung, Plugin-Steuerung und Programmstarter"),
    ("07 Windows PSP Card Formatter", "automatisches Einrichtungswerkzeug am PC zum Formatieren und Abgleichen der Speicherkarte fuer die PSP-1000"),
    ("08 WaveOS Audio 2026", "komfortabler Musikspieler mit mehrbandigem Equalizer, Raumklang-Effekt, ATRAC3-Unterstuetzung und automatischer Fortsetzung"),
    ("09 Cx File Explorer 2026", "umfangreicher Dateimanager mit Papierkorb, Speicherplatzanalyse sowie drahtlosem Zugriff per FTP, SMB und DLNA"),
    ("10 DratiniFS exFAT Treiber", "spezieller Dateisystem-Treiber, mit dem die PSP-1000 auch grosse SD-Karten im exFAT-Format bis zwei Terabyte lesen kann"),
    ("11 SDRPlusPlus PSP1000", "Software-Defined-Radio-Empfaenger mit schneller Fourier-Transformation, Wasserfalldiagramm, UKW-Stereo, ADS-B-Dekoder und USB-RTL2832U-Unterstuetzung"),
    ("12 PSP Earth Pro 3D", "dreidimensionaler Offline-Globus mit hochaufloesenden Oberbayern- und Haiming-Kacheln, GPX-Routen und 3D-Ortsmarken"),
    ("13 PSP Oscilloscope", "Zweikanal-Oszilloskop ueber den Headset-Mikrofoneingang mit Trigger, Frequenzmessung und eingebautem Funktionsgenerator"),
    ("14 PSP Hardware Lab", "Hardware-Diagnoseprogramm mit Kernel-Treiber fuer echte Akku-Millivolt, Zelltemperatur in Grad Celsius und Analog-Stick-Kalibrierung"),
    ("15 PSP Earth Android M3", "moderner 3D-Globus im Material-3-Design mit KML-Kamerapfaden und lokalen HD-Karten fuer Haiming und den Inn-Salzach-Raum"),
    ("16 ARK-5 Firmware Configurator", "grafischer Konfigurator zum bequemen Umschalten von Taktfrequenzen, Speicheroptionen und aktiven Plugins direkt auf der PSP"),
    ("17 PSP DirectX9 Demo", "native 3D-Grafikdemo mit Echtzeit-Beleuchtung und Shader-Effekten auf dem Grafikprozessor der PSP-1000"),
    ("18 PSP USB DirectX Stream", "USB-Streaming-Bruecke zur Live-Uebertragung von PC-Bildschirminhalten ueber Mini-USB auf das Display der PSP"),
    ("19 PSP 3DMark 2026", "vollstaendige 3D-Benchmark-Suite mit Fire Strike, Time Spy, Port Royal, 20-Loop-Stresstest, 3D-Modell-Viewer und Highscore-Speicher"),
]
for mname, mdesc in MODULES:
    qa_pairs.append((f"Was macht das Modul {mname} in der Ultimate Suite?", f"Das Modul {mname} ist eine {mdesc}."))
    qa_pairs.append((f"Wofuer nutzt man {mname} auf der PSP-1001?", f"Auf der PSP-1001 nutzt man {mname} als {mdesc}."))

LEDS = [("rote", 1.8), ("gelbe", 2.0), ("gruene", 2.1), ("blaue", 3.1), ("weisse", 3.2)]
for us in [5, 9, 12, 24]:
    for col, uf in LEDS:
        r_ohm = int(round((us - uf) / 0.015))
        qa_pairs.append((f"Welchen Vorwiderstand braucht eine {col} LED an {us} Volt?",
                         f"Fuer eine {col} LED mit rund {str(uf).replace('.', ' Komma ')} Volt Durchlassspannung an {us} Volt empfiehlt sich bei fuenfzehn Milliampere ein Vorwiderstand von etwa {r_ohm} Ohm."))

DB_STEPS = [
    (3, "doppelten Leistung", "eins Komma vierfachen Spannung"),
    (6, "vierfachen Leistung", "doppelten Spannung"),
    (10, "zehnfachen Leistung", "drei Komma sechzehnfachen Spannung"),
    (20, "einhundertfachen Leistung", "zehnfachen Spannung"),
    (30, "eintausendfachen Leistung", "einunddreissig Komma sechsfachen Spannung"),
]
for db, p_fac, u_fac in DB_STEPS:
    qa_pairs.append((f"Was bedeutet eine Verstaerkung um {db} Dezibel?",
                     f"Ein Gewinn von {db} Dezibel entspricht genau der {p_fac} beziehungsweise der {u_fac} des Ausgangssignals."))

PLACES = [
    ("Haiming am Inn", "Oberbayern im Landkreis Altoetting", "dreihundertzweiundsechzig Metern", "liegt direkt am Zusammenfluss von Inn und Salzach und grenzt an das Europareservat Unterer Inn"),
    ("Burghausen", "Oberbayern an der Salzach", "vierhundertzwanzig Metern", "besitzt mit eintausendeinuendfuenfzig Metern Laenge die laengste Burganlage der Welt"),
    ("Altoetting", "Oberbayern", "vierhundertdrei Metern", "ist als traditionsreicher Wallfahrtsort mit der Gnadenkapelle auf dem Kapellplatz bekannt"),
    ("Neuoetting", "Oberbayern suedlich des Inns", "dreihundertsiebzig Metern", "bietet einen historischen Stadtplatz mit Arkaden und liegt nahe dem Inn-Radweg"),
    ("Marktl am Inn", "Oberbayern zwischen Inn und Alz", "dreihundertfuenfundsiebzig Metern", "liegt nahe der Alzmuendung in den Inn wenige Kilometer westlich von Haiming"),
    ("Simbach am Inn", "Niederbayern gegenueber von Braunau", "dreihundertachtundvierzig Metern", "ist ueber die Innbruecke direkt mit der oesterreichischen Stadt Braunau am Inn verbunden"),
    ("Tittmoning", "Oberbayern am linken Salzachufer", "dreihundertachtundachtzig Metern", "liegt suedlich von Burghausen und besitzt einen weitlaeufigen historischen Stadtplatz samt Burg"),
    ("Passau", "Niederbayern an der Grenze zu Oesterreich", "dreihundertzwölf Metern", "wird als Dreifluessestadt bezeichnet, weil dort Donau, Inn und Ilz zusammenfliessen"),
    ("Chiemsee", "Oberbayern im Chiemgau", "fuenfhundertachtzehn Metern", "ist mit rund achtzig Quadratkilometern der groesste See in Bayern"),
    ("Watzmann", "den Berchtesgadener Alpen", "zweitausendsiebenhundertdreizehn Metern", "ist der hoechste komplett auf deutschem Boden stehende Gebirgsstock"),
    ("Zugspitze", "dem Wettersteingebirge", "zweitausendneunhundertzweiundsechzig Metern", "ist der hoechste Berggipfel Deutschlands an der Grenze zu Tirol"),
]
for pname, preg, palt, pfact in PLACES:
    qa_pairs.append((f"Wo liegt {pname} und was zeichnet den Ort aus?", f"{pname} liegt in {preg} auf rund {palt} Hoehe und {pfact}."))
    qa_pairs.append((f"Auf welcher Hoehe liegt {pname}?", f"{pname} liegt auf einer Hoehe von rund {palt} ueber dem Meeresspiegel in {preg}."))

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V12_JSONL, "w", encoding="utf-8") as f:
    for q, a in qa_pairs:
        f.write(json.dumps({"messages": [{"role": "system", "content": SYS}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

def make_keys(q, a):
    raw = norm_de(f"{q} {q} {a[:75]}")
    out = []
    for w in re.findall(r"[a-z0-9]+", raw):
        if len(w) >= 3 and w not in STOPWORDS:
            w = SYNONYMS.get(w, w)
            if w not in out: out.append(w)
    return " ".join(out)[:63]

merged, seen_k = [], set()
FILES = [
    "psp_spezial_v11_de.jsonl", "psp_spezial_v10_mega.jsonl", "psp_spezial_v9_de.jsonl",
    "psp_spezial_v8_de.jsonl", "psp_spezial_v7_de.jsonl", "psp_spezial_v6_de.jsonl",
    "psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl",
    "psp_spezial_v2_de.jsonl", "psp_spezial_v12_ultra.jsonl", "psp_spezial_training_de.jsonl",
    "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"
]
for fn in FILES:
    fp = os.path.join(TRAIN_DIR, fn)
    if not os.path.exists(fp): continue
    for line in open(fp, encoding="utf-8"):
        obj = json.loads(line)
        msgs = obj.get("messages", [])
        if len(msgs) < 3: continue
        q, a = msgs[1].get("content", ""), msgs[2].get("content", "")
        if any(bad in a for bad in ["Marieke", "Max weiß", "Leo, das ist", "einsperren"]): continue
        k = make_keys(q, a)
        if k and k not in seen_k and len(merged) < 2380:
            seen_k.add(k)
            merged.append((k, a))

for out_p in [os.path.join(APP_DIR, "wissen.bin"), os.path.join(KI_DIR, "wissen.bin"), os.path.join(GAME_DIR, "wissen.bin")]:
    os.makedirs(os.path.dirname(out_p), exist_ok=True)
    off = 8 + len(merged) * 72
    with open(out_p, "wb") as f:
        f.write(struct.pack("<4sI", b"WDB1", len(merged)))
        enc = []
        for k, a in merged:
            tb = a.encode("utf-8")
            enc.append(tb)
            f.write(struct.pack("<64sII", k.encode("ascii")[:63].ljust(64, b"\x00"), off, len(tb)))
            off += len(tb)
        for tb in enc: f.write(tb)

print(f"ULTRA-WISSENSBANK v12 fertig: {len(merged)} gepruefte Spezial-Eintraege in wissen.bin gespeichert!")
