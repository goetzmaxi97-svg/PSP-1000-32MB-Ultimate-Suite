import json
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
facts = list()

RELAIS = [
    ("OE2XGR", "Gaisberg Salzburg (1.287 m)", "438,925 MHz (-7,6 MHz Ablage, FM/C4FM, 45 km Sued von Julbach/Haiming)"),
    ("OE2XZR", "Untersberg Salzburg (1.776 m)", "145,600 MHz (-600 kHz Ablage, 2m FM-Alpenrelais)"),
    ("OE5XBL", "Lichtenberg bei Linz", "438,950 MHz (-7,6 MHz Ablage, Oberoesterreich)"),
    ("DB0WV", "Wendelstein (1.838 m)", "145,700 MHz (-600 kHz Ablage, weite Reichweite in ganz Oberbayern)"),
    ("DB0HR", "Hochries Chiemgau (1.569 m)", "439,125 MHz (-7,6 MHz Ablage, FM / DMR)"),
    ("DB0ZS", "Zugspitze (2.962 m)", "438,725 MHz (-7,6 MHz Ablage, hoechstes Relais Deutschlands)"),
    ("DB0MUC", "Muenchen Olympiaturm", "439,225 MHz (-7,6 MHz Ablage, Stadtgebiet Muenchen)"),
    ("DB0PAS", "Passau / Oberhaus", "438,875 MHz (-7,6 MHz Ablage, Niederbayern Ost)"),
    ("DB0ARB", "Grosser Arber Bayerischer Wald (1.456 m)", "145,725 MHz (-600 kHz Ablage, Ostbayern-Abdeckung)"),
    ("DB0VO", "Voigtsberg / Rottal-Inn", "438,625 MHz (-7,6 MHz Ablage, Direktabdeckung Pfarrkirchen/Julbach)")
]
for call, site, specs in RELAIS:
    facts.append((f"Welche Frequenz hat das Amateurfunk-Relais {call}?", f"Relais {call} ({site}): arbeitet auf {specs}."))

ITU_BLOCKS = [
    ("DA", "DR", "Deutschland (Bundesnetzagentur)"),
    ("OE", "OE", "Oesterreich (Fernmeldebuero)"),
    ("HB", "HB", "Schweiz und Fuerstentum Liechtenstein"),
    ("F", "F", "Frankreich und Ueberseegebiete"),
    ("G", "G", "Grossbritannien (England)"),
    ("I", "I", "Italien (inkl. Sizilien IT9 und Sardinien IS0)"),
    ("EA", "EH", "Spanien (inkl. Balearen EA6 und Kanaren EA8)"),
    ("CT", "CU", "Portugal (inkl. Madeira CT3 und Azoren CU)"),
    ("PA", "PI", "Niederlande"),
    ("ON", "OT", "Belgien"),
    ("OZ", "OZ", "Daenemark (inkl. Groenland OX)"),
    ("SM", "SM", "Schweden (auch SA-SI)"),
    ("LA", "LN", "Norwegen (inkl. Spitzbergen JW)"),
    ("OH", "OH", "Finnland (inkl. Aland-Inseln OH0)"),
    ("SP", "SR", "Polen"),
    ("OK", "OL", "Tschechien"),
    ("OM", "OM", "Slowakei"),
    ("HA", "HG", "Ungarn"),
    ("YO", "YR", "Rumaenien"),
    ("LZ", "LZ", "Bulgarien"),
    ("SV", "SZ", "Griechenland (inkl. Kreta SV9)"),
    ("9A", "9A", "Kroatien"),
    ("S5", "S5", "Slowenien"),
    ("UA", "UI", "Russland (Europa und Asien)"),
    ("UR", "UZ", "Ukraine"),
    ("K", "K", "Vereinigte Staaten von Amerika (USA, auch N, W, AA-AL)"),
    ("VE", "VO", "Kanada (auch VA-VG, VY)"),
    ("PY", "PY", "Brasilien (auch PP-PX)"),
    ("LU", "LU", "Argentinien (auch LO-LW)"),
    ("ZS", "ZS", "Suedafrika"),
    ("VU", "VU", "Indien"),
    ("BY", "BY", "Volksrepublik China"),
    ("JA", "JS", "Japan"),
    ("VK", "VK", "Australien"),
    ("ZL", "ZL", "Neuseeland")
]
for p1, p2, land in ITU_BLOCKS:
    lbl = p1 if p1 == p2 else f"{p1} bis {p2}"
    facts.append((f"Welches Land nutzt das ITU-Rufzeichen-Praefix {lbl}?", f"ITU-Rufzeichenblock {lbl}: zugewiesen an {land}."))

PINOUTS = [
    ("RJ45 Ethernet T568B Belegung", "T568B: 1 Weiss-Orange (TX+), 2 Orange (TX-), 3 Weiss-Gruen (RX+), 4 Blau, 5 Weiss-Blau, 6 Gruen (RX-), 7 Weiss-Braun, 8 Braun."),
    ("USB 2.0 Typ A Stecker Belegung", "USB 2.0 Typ-A: Pin 1 +5V VBUS (Rot), Pin 2 D- (Weiss), Pin 3 D+ (Gruen), Pin 4 GND Masse (Schwarz)."),
    ("XLR 3-Pol Audio Belegung", "XLR-3 Standard: Pin 1 Masse/Schirm (GND), Pin 2 Signal + (Hot), Pin 3 Signal - (Cold)."),
    ("RS232 DB9 Sub-D Belegung", "DB9 RS232: Pin 2 RXD (Empfang), Pin 3 TXD (Senden), Pin 5 GND (Masse), Pin 7 RTS, Pin 8 CTS."),
    ("OBD2 Kfz-Diagnosestecker Belegung", "OBD2 16-Pol: Pin 4 Karosserie-Masse, Pin 5 Signal-Masse, Pin 6 CAN-High, Pin 14 CAN-Low, Pin 16 +12V Dauerplus."),
    ("Raspberry Pi 40-Pin GPIO Pins", "GPIO: Pin 1/17 = 3,3V, Pin 2/4 = 5V, Pin 6/9/14/20 = GND, Pin 3 = SDA1 (I2C), Pin 5 = SCL1 (I2C), Pin 8 = TXD, Pin 10 = RXD."),
    ("PL-259 UHF Koaxstecker Eigenschaften", "PL-259 eignet sich fuer Kurzwelle und 2m; fuer 70cm und GHz nutzt man verlustarme N- oder SMA-Stecker."),
    ("Verbrennung Erste Hilfe", "Kleinflaechige Verbrennungen 10-15 Min. mit handwarmem Wasser (15-20 Grad) kuehlen, steril abdecken, Blasen nie oeffnen."),
    ("Stabile Seitenlage Anwendung", "Wird angewendet, wenn eine Person bewusstlos ist, aber noch normal atmet, um die Atemwege freizuhalten."),
    ("Herzdruckmassage Takt und Tiefe", "Bei Atemstillstand sofort Notruf 112 rufen und 100 bis 120 Mal pro Minute ca. 5 bis 6 cm tief mitten auf den Brustkorb druecken.")
]
for title, desc in PINOUTS:
    facts.append((f"Wie lautet die Regel oder Belegung fuer {title}?", f"{title}: {desc}"))

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in facts:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Teil 2 fertig: +{add} DACH-Relais, ITU-Bloecke, Pinouts & Erste-Hilfe-Fakten gespeichert!")
