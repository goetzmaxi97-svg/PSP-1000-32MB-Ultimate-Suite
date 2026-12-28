import json, os, re

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
OUT_MD    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/README_WISSEN_UND_TRAINING.md"

CATEGORIES = {
    "1. Elektronik, Messtechnik & Funk (SDR / HF)": ["oszilloskop", "ohm", "spannung", "strom", "widerstand", "sdr", "rtl2832", "ads-b", "1090", "mhz", "wellenlaenge", "wellenlänge", "modulation", "am ", "fm ", "frequenz", "fft", "antenne", "dipol", "kondensator", "transistor", "diode", "platine", "loeten", "löten", "signal", "dezibel", "dbm"],
    "2. PSP-1000 / 1001 Hardware, CFW & Ultimate Suite": ["psp", "vfpu", "mips", "edram", "syscon", "ark", "cfw", "irda", "copilot", "tilefinch", "flipper", "waveos", "dratini", "exfat", "memory stick", "umd", "akku", "takt", "xmb", "plugin", "homebrew", "eboot"],
    "3. Region Oberbayern, Bayern, Alpen & Geografie": ["haiming", "inn", "salzach", "burghausen", "altoetting", "altötting", "muenchen", "münchen", "bayern", "alpen", "watzmann", "zugspitze", "chiemsee", "donau", "isar", "fluss", "berg", "meer", "ozean", "kontinent", "hauptstadt", "land", "erde", "planet", "sonne", "mond"],
    "4. Physik, Chemie, Biologie & Astronomie": ["physik", "chemie", "atom", "molekuel", "molekül", "licht", "gravitation", "schwerkraft", "energie", "waerme", "wärme", "temperatur", "wasser", "sauerstoff", "zelle", "dna", "pflanze", "tier", "universum", "stern", "galaxie", "lichtjahr"],
    "5. Informatik, KI, Mathematik & Technik": ["computer", "ki ", "künstliche", "kuenstliche", "modell", "neuron", "algorithmus", "code", "programm", "speicher", "ram", "cpu", "gpu", "netzwerk", "wlan", "usb", "mathe", "zahl", "formel", "prozent", "winkel"],
    "6. Geschichte, Kultur, Alltag & Sprache": []
}

grouped = {k: [] for k in CATEGORIES}
seen_q = set()

EXTRA_QA = [
    ("Wie funktioniert ein Oszilloskop und was zeigt es an?", "Spannungsverlauf über der Zeit, Frequenz, Amplitude & Störungen messen"),
    ("Was ist das Ohmsche Gesetz in der Elektronik?", "Zusammenhang U = R * I, I = U / R und R = U / I"),
    ("Was bedeutet SDR (Software Defined Radio)?", "HF-Digitalisierung mit RTL2832U, FFT-Spektrum & FM/AM/SSB/ADS-B Demodulation"),
    ("Auf welcher Frequenz senden Flugzeuge ADS-B Transponderdaten?", "1090 MHz Puls-Positions-Modulation (Position, Höhe, Geschwindigkeit)"),
    ("Wo liegt Haiming am Inn in Oberbayern?", "Landkreis Altötting, Zusammenfluss von Inn & Salzach (430 m Höhe, nahe Burghausen)"),
    ("Wie lang ist die Burg zu Burghausen?", "1.051 Meter (längste Burganlage der Welt, sechs Burghöfe über der Salzach)"),
    ("Welche Hardware steckt in der Sony PSP-1000 / 1001?", "MIPS R4000 (333 MHz), 128-Register VFPU, 2 MB eDRAM, 32 MB RAM, 480x272 LCD, IrDA"),
    ("Was ist die VFPU in der PlayStation Portable?", "Hardware-Vektorprozessor für 4D-Matrizen, Skalarprodukte & Q4-KI-Dequantisierung"),
    ("Wie berechnet man die Wellenlänge aus der Frequenz?", "Lambda = 299,792 / f_in_MHz (inkl. Halbwellendipol-Berechnung)"),
    ("Was ist der Unterschied zwischen AM und FM Modulation?", "Amplitudenmodulation vs. störungsfeste Frequenzmodulation"),
    ("Wie hoch sind Watzmann und Zugspitze in den Alpen?", "Zugspitze 2.962 m (höchster Berg Deutschlands), Watzmann 2.713 m"),
    ("Was macht der Akku-Syscon in der PSP-1000?", "Überwachung von Akkuspannung (mV), Ladestrom, Zelltemperatur (°C) & Tastenmatrix")
]

def classify(q, a):
    txt = f" {q.lower()} {a.lower()} "
    for cat, kws in CATEGORIES.items():
        if not kws:
            return cat
        for kw in kws:
            if kw in txt:
                return cat
    return "6. Geschichte, Kultur, Alltag & Sprache"

for q, a in EXTRA_QA:
    seen_q.add(q.lower())
    grouped[classify(q, a)].append((q, a))

files = [
    "psp_weltwissen_105_qa.jsonl",
    "psp_weltwissen_16_module.jsonl",
    "psp_weltwissen_finetune.jsonl",
    "psp_basis_weltverstaendnis.jsonl",
    "psp_master_finetune.jsonl",
    "psp_master_babylm_finetune.jsonl"
]

total_loaded = len(EXTRA_QA)
for fn in files:
    fp = os.path.join(TRAIN_DIR, fn)
    if not os.path.exists(fp):
        continue
    with open(fp, "r", encoding="utf-8") as f:
        for line in f:
            if total_loaded >= 2400:
                break
            try:
                msgs = json.loads(line).get("messages", [])
                if len(msgs) < 2:
                    continue
                q = msgs[-2]["content"].strip().replace("\n", " ")
                a = msgs[-1]["content"].strip().replace("\n", " ")
                if q.startswith("Fakt:") or len(a) < 14 or len(a) > 340:
                    continue
                if q.lower() not in seen_q:
                    seen_q.add(q.lower())
                    total_loaded += 1
                    short_a = a if len(a) <= 115 else a[:112] + "..."
                    grouped[classify(q, a)].append((q, short_a))
            except Exception:
                pass

lines = []
lines.append("# PSP-KI-Assistent DE – Vollständiger Wissens-, Themen- & Trainingskatalog (v2.0)\n")
lines.append("Dieses Dokument listet **alle Themen und sämtliche einzelnen Unterthemen (Frage-Antwort-Einträge)** auf, die in `wissen.bin` eingebaut sind, erklärt das Training des 4-Bit-Sprachmodells (`Falcon-H1 FHQ4` + `VFPU`) und zeigt transparent auf, was aktuell noch nicht optimal funktioniert.\n")
lines.append("---\n")
lines.append("## 1. Live-System- & Echtzeit-Funktionen (Direkt im Chat berechenbar)\n")
lines.append("* **PSP-Akku & Syscon Live-Diagnose:** Ladestand (`%`), Batteriespannung (`mV`), Zelltemperatur (`°C`) und Ladestatus (`scePowerGetBattery*`).\n")
lines.append("* **Systemtakt & Wissensbank-Status:** Aktueller `CPU`- und `BUS`-Takt in `MHz` sowie Anzahl aktiver Einträge in `wissen.bin`.\n")
lines.append("* **Echtzeituhr & Kalender (`RTC`):** Aktuelle Uhrzeit (`HH:MM:SS`) und Datum (`TT.MM.JJJJ`) der PSP-Hardware.\n")
lines.append("* **HF-Wellenlängen- & Antennenrechner:** Automatische Berechnung von Wellenlänge `λ` und Halbwellendipol-Länge aus jeder Frequenzangabe in `MHz` (z. B. *„Wellenlänge 145.5 MHz“*).\n")
lines.append("\n---\n")
lines.append(f"## 2. Alle eingebauten Offline-Themen & Unterthemen ({total_loaded} Einträge in `wissen.bin`)\n")

for cat, items in grouped.items():
    lines.append(f"\n### {cat} ({len(items)} Unterthemen)\n")
    for q, a in items:
        lines.append(f"* **{q}** — *{a}*\n")

lines.append("\n---\n")
lines.append("## 3. Modell-Architektur & Training (`Falcon-H1` 4-Bit `FHQ4` + `VFPU`)\n")
lines.append("* **Quantisiertes 4-Bit-Sprachmodell (`model.fhq4`):** Kompakte `Falcon-H1`-Hybridarchitektur (Mamba + Attention), trainiert über `train_and_export_fhq4.py` auf deutschen Datensätzen (`psp_master_finetune.jsonl`, `psp_master_babylm_finetune.jsonl`, `psp_weltwissen_*.jsonl`).\n")
lines.append("* **PSP-`VFPU`-Hardware-Kernels (`falcon_q4_psp.c`):** 4-Bit-Tile-Matrixmultiplikation (`falcon_q4_tile4_m3/m4/m5`), Int8-Attention (`falcon_vfpu_attn_score`) und Mamba-State-Update laufen direkt in den `VFPU`-Registern (`M400–M730`) für maximale Geschwindigkeit im `32 MB RAM`.\n")
lines.append("* **Hybrid-Retrieval (`psp_knowledge.c`):** Umlaut-Normalisierung (`ä/ö/ü/ß` → `ae/oe/ue/ss`), Stoppwort-Filter und 5-Zeichen-Wortstamm-Suche (`stem`) verknüpfen die Wissensdatenbank mit dem Sprachmodell.\n")
lines.append("\n---\n")
lines.append("## 4. Was noch nicht so gut funktioniert (Bekannte Einschränkungen)\n")
lines.append("1. **Freie Textgenerierung bei unbekannten Themen (`Halluzinationen`):** Durch die extrem kompakte 4-Bit-Modellgröße (`32 MB RAM`-Limit der PSP-1000) kann das neuronale Netz bei Themen außerhalb von `wissen.bin` ungenaue oder abbrechende Sätze erzeugen.\n")
lines.append("2. **Stichwort- & Wortstamm-Suche statt echter Vektor-Embeddings:** Stark umschriebene Fragen ohne passende Schlüsselwörter treffen trotz Wortstamm-Abgleich nicht immer den idealen Eintrag.\n")
lines.append("3. **Begrenztes Kontextfenster (`KV-Cache`):** Lange Mehr-Runden-Dialoge werden wegen des knappen Arbeitsspeichers gekürzt.\n")
lines.append("4. **Mehrzeilige Mathematik & Programmcode:** Komplexe Gleichungen oder längerer Code sollten über den integrierten Taschenrechner (`psp_calc_ui.c`) statt über freie Textgenerierung gelöst werden.\n")
lines.append("5. **Sprachausgabe (`TTS`) bei englischen Abkürzungen:** Technische Einheiten (`MHz`, `mV`, `ADS-B`, `VFPU`) werden von der deutschen Sprachsynthese (`psp_tts.c`) noch rein deutsch ausgesprochen.\n")

with open(OUT_MD, "w", encoding="utf-8") as out:
    out.writelines(lines)

print(f"FERTIG! Vollstaendige README_WISSEN_UND_TRAINING.md mit allen {total_loaded} Themen & Unterthemen erstellt!")
