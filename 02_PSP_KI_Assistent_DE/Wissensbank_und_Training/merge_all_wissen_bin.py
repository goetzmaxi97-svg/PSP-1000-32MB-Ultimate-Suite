import json, os, re, struct, glob

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"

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

# Zusaetzliches Fachwissen (Elektronik, Funk/SDR, Oberbayern/Alpen, PSP-1000 Hardware, Physik)
EXTRA_QA = [
    ("Wie funktioniert ein Oszilloskop und was zeigt es an?", "Ein Oszilloskop misst elektrische Spannungen ueber der Zeit und stellt den Signalverlauf als Kurve dar. Damit lassen sich Frequenz, Amplitude, Gleichanteil und Stoerungen sichtbar machen."),
    ("Was ist das Ohmsche Gesetz in der Elektronik?", "Das Ohmsche Gesetz beschreibt den Zusammenhang zwischen Spannung U, Strom I und Widerstand R: U = R * I. Daraus folgt I = U / R und R = U / I."),
    ("Was bedeutet SDR Software Defined Radio?", "Bei einem SDR (Software Defined Radio) wie dem RTL2832U-Stick wird das Hochfrequenzsignal direkt digitalisiert und per FFT-Signalverarbeitung demoduliert (FM, AM, SSB, ADS-B)."),
    ("Auf welcher Frequenz senden Flugzeuge ADS-B Transponderdaten?", "Zivile Flugzeuge senden ihre ADS-B-Positions-, Hoehen- und Geschwindigkeitsdaten weltweit auf 1090 MHz mit 1 Mbit/s Puls-Positions-Modulation."),
    ("Wo liegt Haiming am Inn in Oberbayern?", "Haiming liegt im oberbayerischen Landkreis Altoetting direkt am Zusammenfluss von Inn und Salzach auf rund 430 m Hoehe nahe Burghausen."),
    ("Wie lang ist die Burg zu Burghausen?", "Die Burg zu Burghausen ist mit 1.051 Metern Laenge die laengste Burganlage der Welt und erstreckt sich ueber sechs Burghoefe oberhalb der Salzach."),
    ("Welche Hardware steckt in der Sony PSP-1000 / 1001?", "Die PSP-1000 nutzt eine MIPS R4000 CPU (bis 333 MHz), eine VFPU-Vektoreinheit, 2 MB eDRAM, 32 MB Hauptspeicher, ein 480x272 LCD und eine IrDA-Infrarotschnittstelle."),
    ("Was ist die VFPU in der PlayStation Portable?", "Die VFPU (Vector Floating Point Unit) ist ein 128-Register-Vektorprozessor der PSP, der 4D-Matrizen, Skalarprodukte und KI-De-Quantisierung parallel in Hardware berechnet."),
    ("Wie berechnet man die Wellenlaenge aus der Frequenz?", "Die Wellenlaenge Lambda ergibt sich aus Lichtgeschwindigkeit c (ca. 300.000 km/s) geteilt durch die Frequenz f: Lambda = 300 / f_in_MHz (in Metern)."),
    ("Was ist der Unterschied zwischen AM und FM Modulation?", "Bei AM (Amplitudenmodulation) wird die Signalstaerke im Takt der Information veraendert; bei FM (Frequenzmodulation) wird die Traegerfrequenz verschoben, was deutlich stoerungsfester ist."),
    ("Wie hoch sind Watzmann und Zugspitze in den Alpen?", "Die Zugspitze ist mit 2.962 m der hoechste Berg Deutschlands; der Watzmann in den Berchtesgadener Alpen erreicht 2.713 m Hoehe."),
    ("Was macht der Akku-Syscon in der PSP-1000?", "Der Syscon-Mikrocontroller ueberwacht Akkuspannung in mV, Ladestrom, Zelltemperatur in Grad Celsius und steuert die Stromversorgung sowie Tastenabfragen.")
]

seen_answers = set()
merged_entries = []

for q, a in EXTRA_QA:
    seen_answers.add(a.lower())
    merged_entries.append((make_keywords(q, a), a))

priority_files = [
    "psp_weltwissen_105_qa.jsonl",
    "psp_weltwissen_16_module.jsonl",
    "psp_weltwissen_finetune.jsonl",
    "psp_basis_weltverstaendnis.jsonl",
    "psp_master_finetune.jsonl",
    "psp_master_babylm_finetune.jsonl"
]

for fn in priority_files:
    fp = os.path.join(TRAIN_DIR, fn)
    if not os.path.exists(fp):
        continue
    before = len(merged_entries)
    with open(fp, "r", encoding="utf-8") as f:
        for line in f:
            if len(merged_entries) >= 2400:
                break
            try:
                obj = json.loads(line)
                msgs = obj.get("messages", [])
                if len(msgs) < 2:
                    continue
                q = msgs[-2]["content"].strip()
                a = msgs[-1]["content"].strip()
                if q.startswith("Fakt:") or len(a) < 14 or len(a) > 340:
                    continue
                norm_a = a.lower()
                if norm_a not in seen_answers:
                    keys = make_keywords(q, a)
                    if len(keys) >= 4:
                        seen_answers.add(norm_a)
                        merged_entries.append((keys, a))
            except Exception:
                pass
    print(f"Eingelesen aus {fn}: +{len(merged_entries) - before} Eintraege (Gesamt: {len(merged_entries)})")

for out_path in [os.path.join(APP_DIR, "wissen.bin"), os.path.join(KI_DIR, "wissen.bin")]:
    hdr_size = 8 + len(merged_entries) * 72
    cur_off = hdr_size
    with open(out_path, "wb") as out:
        out.write(struct.pack("<4sI", b"WDB1", len(merged_entries)))
        encoded = []
        for keys, ans in merged_entries:
            tb = ans.encode("utf-8")
            encoded.append(tb)
            kb = keys.encode("ascii", errors="ignore")[:63].ljust(64, b"\x00")
            out.write(struct.pack("<64sII", kb, cur_off, len(tb)))
            cur_off += len(tb)
        for tb in encoded:
            out.write(tb)

print(f"FERTIG! Neue wissen.bin erstellt: {len(merged_entries)} Eintraege ({os.path.getsize(os.path.join(APP_DIR, 'wissen.bin')) // 1024} KB)!")
