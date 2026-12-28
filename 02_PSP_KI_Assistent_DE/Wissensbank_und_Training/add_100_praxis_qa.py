import json, os, re, struct

TRAIN_DIR  = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR     = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
BASE_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_training_de.jsonl")

PRAXIS_100 = [
    ("Wie berechnet man elektrische Leistung in Watt?", "Elektrische Leistung P ist Spannung U mal Stromstaerke I, also P = U * I in Watt."),
    ("Was macht ein Widerstand in einer elektronischen Schaltung?", "Ein Widerstand begrenzt den elektrischen Strom und teilt Spannungen nach dem Ohmschen Gesetz auf."),
    ("Wie erkennt man Plus und Minus bei einer LED?", "Das laengere Beinchen der LED ist die Anode (Plus) und das kuerzere Beinchen an der abgeflachten Gehaeusekante ist die Kathode (Minus)."),
    ("Wozu dient ein Multimeter?", "Ein Multimeter misst Gleich- und Wechselspannung in Volt, Stromstaerke in Ampere sowie elektrische Widerstaende in Ohm."),
    ("Was ist eine Diode und wie funktioniert sie?", "Eine Diode ist ein Halbleiterbauteil, das elektrischen Strom nur in Durchlassrichtung passieren laesst und in Sperrrichtung blockiert."),
    ("Was bedeutet PWM Pulsweitenmodulation?", "Bei PWM wird eine Gleichspannung sehr schnell ein- und ausgeschaltet, um ueber das Tastverhaeltnis Helligkeit oder Motordrehzahl verlustarm zu steuern."),
    ("Was ist der Unterschied zwischen UART, SPI und I2C?", "UART nutzt zwei Leitungen ohne Taktleitung, I2C nutzt zwei Leitungen mit Adressierung und SPI nutzt vier Leitungen fuer sehr hohe Datenraten."),
    ("Wie funktioniert ein Relais?", "Ein Relais ist ein elektromagnetischer Schalter, bei dem ein kleiner Steuerstrom eine Spule magnetisiert und einen Laststromkreis schaltet."),
    ("Was bedeutet ESD bei empfindlichen Bauteilen?", "ESD steht fuer elektrostatische Entladung, die integrierte Schaltkreise und Mikrochips durch hohe Spannungsspitzen zerstoeren kann."),
    ("Wofuer nutzt man eine Schmelzsicherung?", "Eine Sicherung schmilzt bei Ueberstrom durch und unterbricht den Stromkreis, um Leitungen und Geraete vor Brand oder Schaden zu schuetzen."),
    ("Auf welcher Frequenz arbeitet das 2m Amateurfunkband?", "Das 2-Meter-Band liegt im VHF-Bereich zwischen 144 und 146 MHz in Europa."),
    ("Auf welcher Frequenz liegt das 70cm Amateurfunkband?", "Das 70-Zentimeter-Band liegt im UHF-Bereich zwischen 430 und 440 MHz."),
    ("Was ist PMR446 Funk?", "PMR446 ist ein anmelde- und gebuehrenfreier Jedermannfunk im UHF-Bereich um 446 MHz mit maximal 500 Milliwatt Sendeleistung."),
    ("Was bedeutet dBi bei einer Antenne?", "dBi gibt den Antennengewinn in Dezibel im Vergleich zu einem theoretischen Kugelstrahler (Isotropstrahler) an."),
    ("Was ist ein Balun bei Antennen?", "Ein Balun wandelt zwischen unsymmetrischen Koaxialkabeln und symmetrischen Antennen wie einem Dipol um."),
    ("Was bedeutet Squelch Rauschsperre am Funkgeraet?", "Die Rauschsperre schaltet den Lautsprecher stumm, solange kein Nutzsignal ueber dem eingestellten Schwellenwert empfangen wird."),
    ("Wie funktioniert ein Tiefpassfilter?", "Ein Tiefpassfilter laesst tiefe Frequenzen unterhalb seiner Grenzfrequenz passieren und daempft hohe Stoerfrequenzen."),
    ("Was zeigt ein Wasserfalldiagramm im SDR?", "Ein Wasserfalldiagramm stellt die Signalstaerke ueber Frequenz und Zeit farblich dar, sodass auch kurze Funksignale sichtbar bleiben."),
    ("Was ist ein LNA rauscharmer Vorverstaerker?", "Ein LNA verstaerkt schwache Antennensignale direkt an der Antenne, bevor Kabelverluste das Signal-Rausch-Verhaeltnis verschlechtern."),
    ("Auf welcher Frequenz senden Wetterballons Radiosonden?", "Wetterballons senden ihre Telemetriedaten meist im Bereich zwischen 400 und 406 MHz."),
    ("Wie viel Arbeitsspeicher hat die Sony PSP-1000?", "Die PSP-1000 besitzt 32 MB Hauptspeicher sowie 2 MB schnellen eDRAM direkt auf dem Grafikchip."),
    ("Wie viel RAM haben PSP-2000 und PSP-3000 im Vergleich?", "PSP-2000, PSP-3000 und PSP Go besitzen 64 MB Arbeitsspeicher, also doppelt so viel wie die PSP-1000."),
    ("Welche Bildschirmaufloesung hat die PSP?", "Das LCD-Display der PSP hat eine Aufloesung von 480 mal 272 Pixeln im 16-zu-9-Breitbildformat."),
    ("Wie startet man auf der PSP das Recovery Menue?", "Bei vollstaendig ausgeschalteter PSP haelt man beim Einschalten die rechte Schultertaste R gedrueckt."),
    ("Was ist der Unterschied zwischen Sleep-Modus und Ausschalten bei der PSP?", "Kurzes Hochschieben des Power-Schalters aktiviert den Standby-Modus im RAM; langes Halten fuer 5 Sekunden schaltet die Konsole komplett aus."),
    ("Welches Dateisystem nutzt die PSP fuer Memory Sticks?", "Die PSP nutzt standardmaessig FAT32, kann aber mit dem DratiniFS-Treiber auch exFAT-Speicherkarten bis 2 TB lesen."),
    ("Wozu dient der IrDA-Anschluss oben an der PSP-1000?", "Ueber die Infrarot-Schnittstelle der PSP-1000 lassen sich Fernseher, HiFi-Anlagen und andere IrDA-Geraete steuern."),
    ("Wie macht man mit dem Ultimate Suite Plugin einen Screenshot?", "Mit der Tastenkombination NOTE plus R wird sofort ein Screenshot auf dem Memory Stick gespeichert."),
    ("Wie oeffnet man das Copilot-Overlay in der Ultimate Suite?", "Mit der Kombination L plus R plus NOTE oeffnet sich das systemweite Copilot-Schnellmenue."),
    ("Was bedeutet CPU und BUS Takt 333 / 166 MHz?", "333 MHz ist die maximale Taktfrequenz des Hauptprozessors und 166 MHz der Takt des internen Systembusses."),
    ("Was ist der Unterschied zwischen HTTP und HTTPS?", "HTTPS verschluesselt die Verbindung zwischen Browser und Server per TLS, waehrend HTTP Daten unverschluesselt uebertraegt."),
    ("Was macht ein DNS-Server im Internet?", "DNS uebersetzt lesbare Domainnamen wie github.com in die zugehoerige numerische IP-Adresse."),
    ("Was ist der Unterschied zwischen TCP und UDP?", "TCP prueft die vollstaendige Zustellung aller Datenpakete, waehrend UDP Pakete ohne Bestaetigung besonders schnell sendet."),
    ("Was bedeutet Open Source Software?", "Bei Open Source ist der Quellcode oeffentlich einsehbar, pruefbar und darf unter den Lizenzbedingungen frei genutzt und angepasst werden."),
    ("Was ist ein Compiler in der Programmierung?", "Ein Compiler uebersetzt menschenlesbaren Quellcode wie C oder C++ in direkten Maschinencode fuer den Prozessor.")
    ,("Was bedeutet Bit und Byte?", "Ein Bit ist die kleinste digitale Informationseinheit (0 oder 1); acht Bit ergeben zusammen ein Byte."),
    ("Wie viele Megabyte sind ein Gigabyte?", "Dezimal sind 1 Gigabyte gleich 1.000 Megabyte; binaer (1 GiB) sind es 1.024 MiB."),
    ("Was ist eine Checksumme wie SHA-256?", "Eine Checksumme ist ein digitaler Fingerabdruck einer Datei, mit dem sich pruefen laesst, ob Daten unverfaelscht uebertragen wurden."),
    ("Was macht Git bei der Softwareentwicklung?", "Git ist ein Versionskontrollsystem, das Aenderungen am Quellcode protokolliert und die Synchronisation mit Plattformen wie GitHub ermoeglicht."),
    ("Was ist ein Kernel im Betriebssystem?", "Der Kernel ist der Kern eines Betriebssystems und verwaltet Prozessorzeit, Arbeitsspeicher und Hardware-Zugriffe."),
    ("Wie viel PS sind 100 Kilowatt kW?", "100 kW entsprechen rund 136 PS, da 1 Kilowatt ungefaehr 1,3596 Pferdestaerken entspricht."),
    ("Was ist der Unterschied zwischen Drehmoment und Leistung beim Motor?", "Drehmoment ist die Drehkraft an der Welle in Newtonmetern; Leistung ergibt sich aus Drehmoment mal Drehzahl."),
    ("Welche Aufgabe hat die Lichtmaschine im Auto?", "Die Lichtmaschine erzeugt waehrend der Fahrt elektrische Energie, versorgt das Bordnetz und laedt die Starterbatterie."),
    ("Was macht das ABS Antiblockiersystem?", "ABS verhindert beim starken Bremsen das Blockieren der Raeder, damit das Fahrzeug lenkbar bleibt."),
    ("Warum braucht ein Dieselmotor keine Zuendkerzen?", "Beim Dieselmotor entzuendet sich der eingespritzte Kraftstoff durch die hohe Verdichtungshitze der Luft von selbst."),
    ("Wie bereitet man Wasser im Notfall trinkbar auf?", "Wasser mindestens 3 Minuten sprudelnd abkochen oder durch einen zertifizierten Mikrofilter und Entkeimungstabletten reinigen."),
    ("Welche Notrufnummer gilt europaweit?", "Die 112 ist die kostenlose europaweite Notrufnummer fuer Feuerwehr, Rettungsdienst und Polizei."),
    ("Was bedeutet die 5-Finger-Regel bei Unterkuehlung?", "Nasse Kleidung entfernen, trocken isolieren, vor Wind schuetzen, koerperwarme gezuckerte Getraenke geben und langsam aufwaermen."),
    ("Wie bestimmt man ohne Kompass mit einer Analoguhr die Himmelsrichtung?", "Den kleinen Stundenzeiger auf die Sonne richten: Die Winkelhalbierende zwischen Stundenzeiger und 12-Uhr-Marke zeigt nach Sueden."),
    ("Warum ist ein Kompass in der Naehe von Magneten oder Eisen ungenau?", "Starke Magnetfelder und ferromagnetische Metalle lenken die Kompassnadel vom Erdmagnetfeld ab."),
    ("Welche Fluesse fliessen bei Haiming zusammen?", "Bei Haiming in Oberbayern muendet die Salzach in den Inn."),
    ("Wo entspringt der Inn und wo muendet er?", "Der Inn entspringt im Schweizer Engadin nahe St. Moritz und muendet in Passau in die Donau."),
    ("Wie gross ist der Chiemsee in Bayern?", "Der Chiemsee ist mit rund 80 Quadratkilometern der groesste See in Bayern und wird auch Bayerisches Meer genannt."),
    ("Welche bekannten Inseln liegen im Chiemsee?", "Im Chiemsee liegen die Herreninsel mit Schloss Herrenchiemsee, die Fraueninsel mit dem Kloster sowie die unbewohnte Krautinsel."),
    ("Wie hoch ist der Watzmann in Berchtesgaden?", "Die Mittelspitze des Watzmanns erreicht 2.713 Meter Hoehe und besitzt die beruehmte Watzmann-Ostwand."),
    ("Wie tief ist der Koenigssee?", "Der Koenigssee im Nationalpark Berchtesgaden ist bis zu 190 Meter tief und gehoert zu den saubersten Seen Deutschlands."),
    ("Welche Stadt liegt gegenueber von Burghausen auf oesterreichischer Seite?", "Auf der oesterreichischen Seite der Salzach liegt die Gemeinde Hochburg-Ach direkt gegenueber von Burghausen."),
    ("Wie viele Einwohner hat Muenchen ungefaehr?", "Muenchen ist die Landeshauptstadt Bayerns und hat rund 1,5 Millionen Einwohner."),
    ("Was ist die laengste Flussverbindung in Deutschland?", "Der Rhein ist mit rund 1.233 Kilometern Gesamtlaenge der wasserreichste und wichtigste Strom Deutschlands."),
    ("Welcher Planet ist der groesste in unserem Sonnensystem?", "Jupiter ist der groesste Planet des Sonnensystems und hat mehr als doppelt so viel Masse wie alle anderen Planeten zusammen."),
    ("Wie weit ist die Sonne von der Erde entfernt?", "Die mittlere Entfernung zwischen Erde und Sonne betraegt rund 149,6 Millionen Kilometer, was einer Astronomischen Einheit entspricht."),
    ("Wie lange braucht das Licht von der Sonne bis zur Erde?", "Das Sonnenlicht benoetigt fuer die 149,6 Millionen Kilometer bis zur Erde rund 8 Minuten und 19 Sekunden."),
    ("Warum gibt es auf der Erde Jahreszeiten?", "Die Erdachse ist um 23,4 Grad geneigt, wodurch Nord- und Suedhalbkugel im Laufe eines Jahres unterschiedlich stark von der Sonne beschienen werden."),
    ("Was ist die Internationale Raumstation ISS?", "Die ISS ist ein bemanntes Forschungslabor, das die Erde in rund 400 Kilometern Hoehe mit etwa 28.000 km/h umkreist."),
    ("Aus welchen Gasen besteht unsere Atemluft?", "Luft besteht zu rund 78 Prozent aus Stickstoff, 21 Prozent aus Sauerstoff und etwa 1 Prozent aus Argon, CO2 und Edelgasen."),
    ("Bei welcher Temperatur kocht Wasser auf Meereshoehe?", "Bei normalem Luftdruck auf Meereshoehe siedet reines Wasser bei exakt 100 Grad Celsius."),
    ("Warum schwimmt Eis auf fluessigem Wasser?", "Wasser hat bei 4 Grad Celsius seine hoechste Dichte; beim Gefrieren dehnt es sich aus, sodass Eis leichter als Wasser ist."),
    ("Was besagt der Satz des Pythagoras?", "Im rechtwinkligen Dreieck ist die Summe der Kathetenquadrate gleich dem Hypotenusenquadrat: a^2 + b^2 = c^2."),
    ("Wie gross ist die Kreiszahl Pi ungefaehr?", "Die Kreiszahl Pi betraegt gerundet 3,14159 und beschreibt das Verhaeltnis von Kreisumfang zu Kreisdurchmesser."),
    ("Wie berechnet man den Flaecheninhalt eines Kreises?", "Die Kreisflaeche A berechnet sich aus Pi mal Radius zum Quadrat: A = Pi * r^2.")
]

STOPWORDS = {
    "was","wie","wer","wo","wann","warum","wieso","weshalb","welche","welcher","welches",
    "der","die","das","den","dem","des","ein","eine","einer","eines","einem","einen",
    "ist","sind","war","waren","wird","werden","wurde","hat","haben","kann","koennen",
    "und","oder","aber","auch","mit","fuer","von","aus","bei","nach","ueber","unter",
    "auf","in","im","am","an","zu","zum","zur","als","man","sich","nicht","nur","noch",
    "sehr","mehr","viel","viele","alle","alles","dies","diese","dieser","dieses","bitte",
    "erklaere","beschreibe","nenne","kurz","genau","einfach","fakt"
}

def norm_de(text):
    t = text.lower()
    for a, b in [("ä","ae"),("ö","oe"),("ü","ue"),("Ä","ae"),("Ö","oe"),("Ü","ue"),("ß","ss")]:
        t = t.replace(a, b)
    return t

def make_keywords(q_text, a_text):
    raw = norm_de(f"{q_text} {q_text} {a_text[:70]}")
    words = [w for w in re.findall(r"[a-z0-9]+", raw) if len(w) >= 3 and w not in STOPWORDS]
    uniq = []
    for w in words:
        if w not in uniq:
            uniq.append(w)
    return " ".join(uniq)[:63]

pairs = []
seen_q = set()

if os.path.exists(BASE_JSONL):
    with open(BASE_JSONL, "r", encoding="utf-8") as f:
        for line in f:
            msgs = json.loads(line).get("messages", [])
            if len(msgs) >= 2:
                q = msgs[0]["content"].replace("DE kurz:", "").strip()
                a = msgs[1]["content"].strip()
                if q.lower() not in seen_q:
                    seen_q.add(q.lower())
                    pairs.append((q, a))

for q, a in PRAXIS_100:
    if q.lower() not in seen_q:
        seen_q.add(q.lower())
        pairs.append((q, a))

with open(BASE_JSONL, "w", encoding="utf-8") as jf:
    for q, a in pairs:
        jf.write(json.dumps({"messages": [{"role": "user", "content": f"DE kurz: {q}"}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

for out_path in [os.path.join(APP_DIR, "wissen.bin"), os.path.join(KI_DIR, "wissen.bin")]:
    hdr_size = 8 + len(pairs) * 72
    cur_off = hdr_size
    with open(out_path, "wb") as out:
        out.write(struct.pack("<4sI", b"WDB1", len(pairs)))
        encoded = []
        for q, a in pairs:
            tb = a.encode("utf-8")
            encoded.append(tb)
            kb = make_keywords(q, a).encode("ascii", errors="ignore")[:63].ljust(64, b"\x00")
            out.write(struct.pack("<64sII", kb, cur_off, len(tb)))
            cur_off += len(tb)
        for tb in encoded:
            out.write(tb)

print(f"FERTIG! wissen.bin aktualisiert: {len(pairs)} gepruefte Spezial-Q&A-Paare!")
