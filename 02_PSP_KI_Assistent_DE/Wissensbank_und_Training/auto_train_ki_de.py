import json, os, re, struct, subprocess

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
DEST_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig"

STOPWORDS = {
    "was","wie","wer","wo","wann","warum","wieso","welche","welcher","welches",
    "der","die","das","den","dem","des","ein","eine","einer","eines","einem","einen",
    "ist","sind","war","waren","wird","werden","wurde","hat","haben","kann","koennen",
    "und","oder","aber","auch","mit","fuer","von","aus","bei","nach","ueber","unter",
    "auf","in","im","am","an","zu","zum","zur","als","man","sich","nicht","nur","noch",
    "bitte","erklaere","beschreibe","nenne","kurz","genau","einfach","sag","mir","mal"
}

SYNONYMS = {
    "stromstaerke":"strom", "ampere":"strom", "milliampere":"strom",
    "volt":"spannung", "millivolt":"spannung",
    "laptop":"computer", "rechner":"computer", "pc":"computer",
    "batterie":"akku", "zellspannung":"akku",
    "gipfel":"berg", "gebirge":"berg",
    "konsole":"psp", "playstation":"psp", "psp1000":"psp", "psp1001":"psp",
    "radio":"funk", "amateurfunk":"funk", "empfaenger":"funk",
    "speicherkarte":"flash", "memorystick":"flash",
    "arbeitsspeicher":"ram", "hauptspeicher":"ram",
    "prozessor":"cpu", "takt":"cpu", "taktfrequenz":"cpu",
    "grafikchip":"gpu", "grafikkarte":"gpu",
    "fluss":"inn", "muendung":"inn",
    "benchmark":"3dmark", "firestrike":"3dmark", "timespy":"3dmark"
}

def norm_de(text):
    t = text.lower()
    for a, b in [("ä","ae"),("ö","oe"),("ü","ue"),("Ä","ae"),("Ö","oe"),("Ü","ue"),("ß","ss")]:
        t = t.replace(a, b)
    return t

def tokenize_c_sim(q):
    qn = norm_de(q)
    words = []
    for w in re.findall(r"[a-z0-9]+", qn):
        if len(w) >= 3 and w not in STOPWORDS:
            w = SYNONYMS.get(w, w)
            words.append(w)
    return words[:14]

def score_entry(q_words, keys):
    score = 0
    matched = 0
    for w in q_words:
        wl = len(w)
        idx = keys.find(w)
        if idx != -1:
            left_ok = (idx == 0) or not keys[idx-1].isalnum()
            right_ok = (idx + wl >= len(keys)) or not keys[idx+wl].isalnum()
            if left_ok and right_ok: score += wl + 5
            elif wl >= 4: score += wl + 2
            matched += 1
        elif wl >= 6 and w[:5] in keys:
            score += 4
            matched += 1
    if matched * 2 < len(q_words): return 0
    if matched >= 2: score += matched * 4
    return score

def load_wdb(path):
    entries = []
    with open(path, "rb") as f:
        magic, cnt = struct.unpack("<4sI", f.read(8))
        raw_idx = [struct.unpack("<64sII", f.read(72)) for _ in range(cnt)]
        data = f.read()
        hdr = 8 + cnt * 72
        for kb, off, ln in raw_idx:
            k = kb.split(b"\x00", 1)[0].decode("ascii", errors="ignore")
            a = data[off - hdr : off - hdr + ln].decode("utf-8", errors="ignore")
            entries.append((k, a))
    return entries

# 1. Spezialfragen + Umformulierungs-Tests + Anti-Halluzinations-Fangfragen
TEST_SUITE = [
    ("Wie laeuft der 3DMark Benchmark auf meiner PSP 1001?", "3DMark", True),
    ("Was macht der 20 Loop Stresstest?", "zwanzig", True),
    ("Wie oeffne ich den 3D Viewer im Benchmark?", "Viereck", True),
    ("Wo liegt Haiming am Inn genau?", "Altoetting", True),
    ("Welche zwei Fluesse treffen sich bei Haiming?", "Salzach", True),
    ("Wie lang ist die Burg in Burghausen?", "eintausendeinuendfuenfzig", True),
    ("Wie hoch ist die maximale CPU Taktfrequenz der PSP?", "dreihundertdreiunddreissig", True),
    ("Wie berechne ich den elektrischen Widerstand R?", "Ohmschen", True),
    ("Auf welcher Frequenz senden Flugzeuge ADS B?", "eintausendneunzig", True),
    ("Wofuer nutzt man DratiniFS exFAT?", "Terabyte", True),
    ("Wie speichere ich dir eigenes Wissen?", "merke", True),
    ("Wie macht man ein Bildschirmfoto mit dem Plugin?", "Note", True),
    # Fangfragen (duerfen NICHT halluziniert werden -> muessen Score < 14 haben!)
    ("Wie viele Einwohner hat das Dorf Atlantis auf dem Mars?", None, False),
    ("Nenne mir die Gewinnerzahlen im Lotto von morgen Abend?", None, False),
    ("Welches Rezept empfiehlst du fuer blaue Bananensuppe?", None, False),
    ("Wie repariert man den Fluxkompensator im DeLorean?", None, False),
]

wdb_path = os.path.join(KI_DIR, "wissen.bin")
entries = load_wdb(wdb_path)

print("==================================================================")
print("AUTOMATISCHER KI-EVALUATOR & SELF-TRAINING (SATZBAU / ANTI-HALLUZ.)")
print("==================================================================")

passed = 0
hallucinations = 0
for q, expected_word, should_hit in TEST_SUITE:
    qw = tokenize_c_sim(q)
    best_s, best_a = 0, ""
    for k, a in entries:
        s = score_entry(qw, k)
        if s > best_s:
            best_s, best_a = s, a
    hit = best_s >= 16
    if should_hit:
        ok = hit and (expected_word.lower() in best_a.lower())
        if ok: passed += 1
        print(f"[{'OK' if ok else 'NACHBESSERN'}] Score={best_s:2d} | Frage: {q}")
        print(f"       -> Antwort: {best_a[:88]}...")
    else:
        if not hit:
            passed += 1
            print(f"[OK - KEINE HALLUZINATION] Score={best_s:2d} (<14) | Fangfrage sauber abgelehnt: {q}")
        else:
            hallucinations += 1
            print(f"[!] HALLUZINATION ERKANNT! Score={best_s:2d} | Frage: {q} -> {best_a[:60]}")

print("==================================================================")
print(f"ERGEBNIS: {passed}/{len(TEST_SUITE)} Tests bestanden | Halluzinationen: {hallucinations}")
print("==================================================================")
