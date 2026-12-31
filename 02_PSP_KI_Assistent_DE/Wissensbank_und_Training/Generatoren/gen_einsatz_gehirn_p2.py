import json
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
facts = list()

# 3. Energie-Autarkie, LiFePO4-Schutz & NVIS-Notfunk-Planung
ENERGY_NVIS = [
    ("Wie berechnet der Co-Pilot die verbleibende Akkulaufzeit einer 12V-Station?",
     "Akku-Laufzeitformel: Kapazitaet in Amperestunden mal Nennspannung (12,8V bei LiFePO4) mal 0,9 Wirkungsgrad geteilt durch aktuelle Leistungsaufnahme in Watt ergibt die sicheren Betriebsstunden."),
    ("Wie lange laeuft eine 12V 50Ah LiFePO4-Batterie bei 12 Watt Funkwache?",
     "12,8V mal 50Ah = 640 Wh (ca. 576 Wh nutzbar); bei 12 Watt Empfangs- und PC-Wachbetrieb reicht der Akku rund 48 Stunden ohne Nachladen."),
    ("Wann schaltet der Co-Pilot automatisch in den Lastabwurf-Sparmodus?",
     "Lastabwurf-Regel: Sinkt die LiFePO4-Spannung unter 12,0 Volt (ca. 15–20 Prozent Restkapazitaet), schaltet der Co-Pilot GPU-Tasks und Zusatzmonitore ab und haelt nur Funkwache und Logbuch aktiv."),
    ("Warum darf ein LiFePO4-Akku bei Frost unter 0 Grad nicht geladen werden?",
     "Kaelteschutz LiFePO4: Laden unter 0 Grad Celsius verursacht metallisches Lithium-Plating an der Anode und zerstoert die Zelle dauerhaft; Entladen ist dagegen bis -20 Grad moeglich."),
    ("Wann waehlt der Co-Pilot NVIS-Steilstrahlung statt UKW-Direktfunk?",
     "Reichweiten-Entscheidung: Fuer den Nahbereich bis 30 km nutzt man 2m/70cm FM (145,500 / 433,500 MHz); fuer 30 bis 400 km ueber Alpen und Mittelgebirge ohne tote Zone nutzt man 80m/40m NVIS-Steilstrahlung."),
    ("Welche Aufbauhoehe braucht ein NVIS-Dipol fuer optimale Steilstrahlung?",
     "NVIS-Geometrie: Ein Halbwellendipol fuer 80m (ca. 38 m) oder 40m (ca. 19 m) wird in nur 4 bis 7 Metern Hoehe ueber dem Boden gespannt, damit der Erdboden die Welle steil nach oben reflektiert."),
    ("Warum ist JS8Call auf Kurzwelle ideal fuer Notfunk-Textnachrichten?",
     "JS8Call dekodiert Signale noch bei -24 dB unter dem Rauschen (hoerbar laengst verschwunden), unterstuetzt automatische Empfangsbestaetigungen und kann Nachrichten in entfernten Stationen zwischenspeichern."),
    ("Wie leitet der Co-Pilot eine strukturierte Notfunk-Runde als Net Control?",
     "Net-Control-Ablauf: 1. Frequenz auf Belegung pruefen, 2. Prioritaetsruf fuer MAYDAY/PAN-PAN-Meldungen, 3. Stationen geordnet einchecken, 4. Durchgaenge unter 15 Sekunden halten und Break-In-Pausen lassen."),
    ("Welche Notfunk-Frequenzen ueberwacht Stick 2 im Krisenfall vorrangig?",
     "Krisen-Scanliste Stick 2: 145,500 MHz (2m Anruf), 433,500 MHz (70cm Anruf), 144,800 MHz (APRS), 3.760 kHz LSB (80m IARU Notfunk), 7.110 kHz LSB (40m IARU Notfunk) und 14.300 kHz USB (20m Notfunk)."),
    ("Wie spart man bei portablen Funkgeraeten im Einsatz am meisten Strom?",
     "Stromspar-Regeln Funk: Sendeleistung auf QRP (5 bis 15 Watt) reduzieren, Displaybeleuchtung dimmen, Squelch sauber einstellen und schmale digitale Modi (CW, JS8Call, FT8) statt Dauer-SSB nutzen.")
]
for q, a in ENERGY_NVIS:
    facts.append((q, a))

# 4. Regionales Lagebild Oberbayern (Haiming / Inn-Salzach / EDDM / LOWS / Alpen-Relais)
REGIONAL_OBB = [
    ("Wie ordnet der Co-Pilot einen Ueberflug ueber Haiming auf Westkurs 265 Grad ein?",
     "Regionales Lagebild Inn-Salzach: Ein Jet auf Westkurs (260–275 Grad) im Sinkflug unter FL180 ueber Haiming befindet sich im westlichen Anflugkorridor auf Flughafen Muenchen (EDDM, Bahnen 26R/26L)."),
    ("Wie ordnet der Co-Pilot einen Ueberflug ueber Haiming auf Suedkurs 170 Grad ein?",
     "Regionales Lagebild Inn-Salzach: Ein Flugzeug auf Suedkurs (160–180 Grad) im Sinkflug unter FL120 ueber Haiming steuert meist den Endanflug auf Flughafen Salzburg (LOWS, Bahn 15) an."),
    ("Welche Flugplaetze liegen im unmittelbaren 30-km-Nahbereich um Haiming?",
     "Nahbereich Haiming (JN68KF): Verkehrslandeplatz Muehldorf (EDMY, ca. 28 km westlich, Graspiste 08/26) und Verkehrslandeplatz Eggenfelden (EDME, ca. 25 km noerdlich, Asphaltbahn 08/26)."),
    ("Welche Fluesse bestimmen das Hochwasser-Lagebild in Haiming?",
     "Hydrologie Haiming: Haiming liegt direkt am Zusammenfluss von Inn und Salzach; starke Dauerregen oder Schneeschmelze in Tirol und Salzburg lassen beide Alpenfluesse schnell ansteigen."),
    ("Welche UKW- und UHF-Alpenrelais sind von Haiming aus besonders gut erreichbar?",
     "Top-Relais ab Haiming: Gaisberg bei Salzburg (OE2XGR, 438,925 MHz, 46 km auf 165 Grad), Untersberg (OE2XZR, 145,600 MHz, 55 km Sued), Wendelstein (DB0WV, 145,700 MHz, 82 km auf 232 Grad) und Hochries (DB0HR, 439,125 MHz)."),
    ("Welche bayerischen Militaerflugplaetze liegen im Radar-Erfassungsbereich?",
     "Militaerflugplaetze Bayern im ADS-B-Radius: Neuburg an der Donau (ETSN, Eurofighter-Geschwader), Ingolstadt/Manching (ETSI, Erprobungsstelle), Lechfeld (ETSL) und Landsberg/Penzing (ETSA)."),
    ("Welche Rettungs- und Polizeihubschrauber fliegen regelmaessig im Raum Inn-Salzach?",
     "Regionale Hubschrauber: Christoph 14 (Traunstein, EC135), Christoph 1 (Muenchen, H145), Christophorus 6 (Salzburg, H135) sowie Polizeihubschrauber Edelweiss (Muenchen/Roth) meist mit Squawk 0020–0037."),
    ("Wie lautet die komplette QTH-Referenz von Haiming fuer Logbuecher und Antennen?",
     "QTH-Referenz Haiming: 48,2135 Grad Nord, 12,8915 Grad Ost, Hoehe 365 m MSL, Maidenhead-Locator JN68KF, CQ-Zone 14, ITU-Zone 28, magnetische Deklination ca. +3,8 Grad Ost.")
]
for q, a in REGIONAL_OBB:
    facts.append((q, a))

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in facts:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Modul 3 & 4 fertig: +{add} Energie-, NVIS- & Regional-Lagebild-Regeln gespeichert!")
