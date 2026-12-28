import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
OUT_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_training_de.jsonl")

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

# Hochwertige Spezialfragen: Konversation, Technik, Funk, Elektronik, PSP, Physik, Alltag & klare Fallbacks
SPEZIAL_QA = [
    ("Hallo, wer bist du und was kannst du?", "Ich bin dein lokaler deutscher PSP-KI-Assistent. Ich beantworte Fragen zu Technik, Funk, Elektronik, Geografie, Physik und deiner PSP-1000 komplett offline."),
    ("Wie geht es dir heute?", "Mir geht es bestens! Meine VFPU-Recheneinheit und die Wissensdatenbank sind bereit fuer deine Fragen."),
    ("Was kannst du mir alles beantworten?", "Ich helfe dir bei Elektronik, Oszilloskop-Messungen, Funk und SDR, PSP-Hardware, Geografie, Mathematik sowie Live-Abfragen zu Akku, Uhrzeit und Wellenlaengen."),
    ("Wie funktioniert ein Oszilloskop?", "Ein Oszilloskop misst elektrische Spannungen ueber der Zeit und zeigt den Signalverlauf als Kurve auf dem Bildschirm an."),
    ("Was ist das Ohmsche Gesetz?", "Das Ohmsche Gesetz lautet Spannung U gleich Widerstand R mal Stromstaerke I, also U = R * I."),
    ("Was ist der Unterschied zwischen Gleichspannung und Wechselspannung?", "Gleichspannung (DC) behaelt ihre Polaritaet konstant bei, waehrend Wechselspannung (AC) ihre Richtung periodisch aendert, wie im 50-Hz-Stromnetz."),
    ("Wofuer braucht man einen Kondensator in einer Schaltung?", "Ein Kondensator speichert elektrische Ladung, glaettet Versorgungsspannungen und laesst Wechselstrom durch, waehrend er Gleichstrom blockiert."),
    ("Was macht ein Transistor?", "Ein Transistor arbeitet als elektronischer Schalter oder Verstaerker, indem ein kleiner Steuerstrom einen groesseren Hauptstrom regelt."),
    ("Was bedeutet SDR Software Defined Radio?", "Bei einem SDR wie dem RTL2832U-Stick wird das Funksignal direkt digitalisiert und per FFT-Signalverarbeitung auf dem Prozessor demoduliert."),
    ("Auf welcher Frequenz senden Flugzeuge ADS-B?", "Zivile Flugzeuge senden ihre ADS-B-Positions- und Hoehendaten weltweit auf 1090 MHz."),
    ("Wie berechnet man die Wellenlaenge einer Funkfrequenz?", "Man teilt 300 durch die Frequenz in Megahertz. Bei 100 MHz betraegt die Wellenlaenge zum Beispiel genau 3 Meter."),
    ("Was ist der Unterschied zwischen AM und FM?", "Bei AM wird die Signalstaerke veraendert, bei FM die Frequenz. FM ist dadurch deutlich unempfindlicher gegen Stoerungen."),
    ("Warum ist eine gute Stehwelle SWR bei Antennen wichtig?", "Ein niedriges SWR nahe 1 zu 1 bedeutet, dass fast die gesamte Sendeleistung abgestrahlt wird und kaum Energie zum Sender zuruecklaeuft."),
    ("Wo liegt Haiming am Inn?", "Haiming liegt in Oberbayern im Landkreis Altoetting direkt am Zusammenfluss von Inn und Salzach nahe Burghausen."),
    ("Wie lang ist die Burg zu Burghausen?", "Die Burg zu Burghausen ist mit 1.051 Metern die laengste Burganlage der Welt und liegt oberhalb der Salzach."),
    ("Welcher Berg ist der hoechste in Deutschland?", "Die Zugspitze im Wettersteingebirge ist mit 2.962 Metern der hoechste Berg Deutschlands."),
    ("Welche Hardware hat die Sony PSP-1000?", "Die PSP-1000 besitzt einen MIPS-R4000-Prozessor mit bis zu 333 MHz, eine VFPU-Vektoreinheit, 32 MB RAM, 2 MB eDRAM und eine IrDA-Infrarotschnittstelle."),
    ("Wofuer ist die VFPU in der PSP gut?", "Die VFPU berechnet Vektoren, 3D-Matrizen und neuronale Netzwerke in Hardware und macht 3D-Grafik sowie Offline-KI auf der PSP moeglich."),
    ("Warum hat die PSP-1000 manchmal weniger freien Speicher?", "Die PSP-1000 hat 32 MB Gesamtspeicher, wovon ein Teil fuer das Betriebssystem reserviert ist. Mit aktivem Large-Memory-Modus stehen rund 24 MB zur Verfuegung."),
    ("Was ist die Lichtgeschwindigkeit?", "Die Lichtgeschwindigkeit im Vakuum betraegt rund 299.792 Kilometer pro Sekunde."),
    ("Warum ist der Himmel tagsueber blau?", "Kurzwelliges blaues Sonnenlicht wird in der Erdatmosphaere an Luftmolekuelen staerker gestreut als langwelliges rotes Licht."),
    ("Wie entsteht ein Gewitter?", "Durch starke Aufwinde in Gewitterwolken reiben Eis- und Wasserteilchen aneinander, trennen elektrische Ladungen und entladen sich als Blitz."),
    ("Was ist der Unterschied zwischen RAM und Flash-Speicher?", "RAM ist ein sehr schneller Arbeitsspeicher, der seine Daten beim Ausschalten verliert. Flash-Speicher auf der SD-Karte behaelt Daten dauerhaft."),
    ("Was bedeutet IP-Adresse im Netzwerk?", "Eine IP-Adresse ist eine eindeutige Kennnummer, mit der Geraete im lokalen WLAN oder im Internet angesprochen werden."),
    ("Wie leistet man bei Bewusstlosigkeit Erste Hilfe?", "Atmung pruefen, bei normaler Atmung die Person in die stabile Seitenlage bringen und sofort den Notruf 112 waehlen.")
]

# Saubere Quellen (OHNE BabyLM-Rauschen!)
clean_files = [
    "psp_weltwissen_105_qa.jsonl",
    "psp_weltwissen_16_module.jsonl",
    "psp_weltwissen_finetune.jsonl",
    "psp_basis_weltverstaendnis.jsonl",
    "psp_master_finetune.jsonl"
]

pairs = []
seen_q = set()

for q, a in SPEZIAL_QA:
    seen_q.add(q.lower())
    pairs.append((q, a))

for fn in clean_files:
    fp = os.path.join(TRAIN_DIR, fn)
    if not os.path.exists(fp):
        continue
    with open(fp, "r", encoding="utf-8") as f:
        for line in f:
            try:
                msgs = json.loads(line).get("messages", [])
                if len(msgs) < 2:
                    continue
                q = msgs[-2]["content"].strip().replace("\n", " ")
                a = msgs[-1]["content"].strip().replace("\n", " ")
                if q.startswith("Fakt:") or len(a) < 16 or len(a) > 280:
                    continue
                # Nur saubere, vollstaendige deutsche Saetze mit Satzzeichen am Ende uebernehmen
                if a[-1] not in ".!?":
                    continue
                if q.lower() not in seen_q:
                    seen_q.add(q.lower())
                    pairs.append((q, a))
            except Exception:
                pass

# 1. Trainingsdatei exakt im Prompt-Stil von main_psp.c ("DE kurz: <Frage>") schreiben
with open(OUT_JSONL, "w", encoding="utf-8") as jf:
    for q, a in pairs:
        rec = {
            "messages": [
                {"role": "user", "content": f"DE kurz: {q}"},
                {"role": "assistant", "content": a}
            ]
        }
        jf.write(json.dumps(rec, ensure_ascii=False) + "\n")

# 2. Neue saubere wissen.bin schreiben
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

print(f"FERTIG! Sauberer Spezial-Datensatz & wissen.bin erstellt: {len(pairs)} gepruefte deutsche Q&A-Paare (BabyLM-Rauschen entfernt)!")
