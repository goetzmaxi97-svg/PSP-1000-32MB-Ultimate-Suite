import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V16_JSONL = os.path.join(TRAIN_DIR, "psp_praxis_v16.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

PRAXIS_V16 = [
    ("Eselsbruecke Reihenschaltung und Parallelschaltung Widerstand Kondensator", "Merksatz: Bei Widerstaenden addieren sich die Werte in Reihe, waehrend bei Kondensatoren sich die Kapazitaeten in Parallelschaltung addieren."),
    ("Eselsbruecke Induktivitaet und Kapazitaet Phasenverschiebung", "Merksatz: Bei Induktivitaeten stroeme sich verspaeten, bei Kondensatoren eilt der Strom der Spannung voraus."),
    ("Eselsbruecke Frequenz und Antennenlaenge Zusammenhang", "Merksatz: Je hoeher die Funkfrequenz in Megahertz, desto kuerzer wird die Wellenlaenge und desto kleiner faellt die passende Antenne aus."),
    ("Eselsbruecke Zunehmender und Abnehmender Mond erkennen", "Merksatz: Bildet die Mondsichel auf der Nordhalbkugel ein geschlossenes kleines a fuer abnehmend oder eine Klammer auf fuer zunehmend, erkennt man die Mondphase sofort."),
    ("Eselsbruecke Stalaktiten und Stalagmiten in Tropfsteinhoehlen", "Merksatz: Stalaktiten haengen wie ein T von der Decke herab, waehrend Stalagmiten wie ein M vom Hoehlenboden emporwachsen."),
    ("Eselsbruecke Luv und Lee Windseite", "Merksatz: Luv ist die dem Wind zugewandte Seite und Lee ist die windabgewandte geschuetzte Seite."),
    ("Eselsbruecke Backbord und Steuerbord am Schiff", "Merksatz: Backbord liegt in Fahrtrichtung links mit rotem Licht und Steuerbord liegt rechts mit gruenem Licht."),
    ("Wie nutzt man den eingebauten Antennen und LED Rechner", "Tippe einfach antenne 145 mhz, led 12v oder 100 kmh in ms ein, dann berechne ich dir sofort Wellenlaenge, Vorwiderstand oder Geschwindigkeit direkt auf der PSP."),
    ("Alle wichtigen Tastenkombinationen der PSP Ultimate Suite", "Select oeffnet das VSH-Menue, Note plus R speichert ein Bildschirmfoto, L plus R plus Note startet das Copilot-Overlay und R beim Einschalten oeffnet das Recovery-Menue."),
    ("Welche Farben haben die vier Aktions Tasten der PlayStation Portable", "Gruenes Dreieck oben, roter Kreis rechts, blaues Kreuz unten und rosa Viereck links bilden die klassischen vier PlayStation-Symbole."),
    ("Warum hat die PSP-1000 ein besonders solides Gehaeuse", "Die erste Baureihe PSP-1000 besitzt einen durchgehenden Metallrahmen im Inneren, einen gefederten UMD-Schacht und eine griffige Gehaeuserueckseite."),
    ("Wie erkennt man die Modellnummer PSP-1001 auf der Konsole", "Auf dem silbernen Aufkleber an der Unterseite oder im Akkufach steht die genaue Modellbezeichnung PSP-1001 fuer die nordamerikanische Erstausgabe."),
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen."
with open(V16_JSONL, "w", encoding="utf-8") as f:
    for q, a in PRAXIS_V16:
        f.write(json.dumps({"messages": [{"role": "system", "content": SYS}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

def make_keys(q, a):
    raw = norm_de(f"{q} {q} {a[:65]}")
    out = []
    for w in re.findall(r"[a-z0-9]+", raw):
        if len(w) >= 3 and w not in STOPWORDS:
            w = SYNONYMS.get(w, w)
            if w not in out: out.append(w)
    return " ".join(out)[:63]

merged, seen_k = [], set()
FILES = [
    "psp_praxis_v16.jsonl", "psp_dialog_v15.jsonl", "psp_troubleshoot_v14.jsonl",
    "psp_kurzfragen_v13.jsonl", "psp_spezial_v11_de.jsonl", "psp_spezial_v10_mega.jsonl",
    "psp_spezial_v9_de.jsonl", "psp_spezial_v8_de.jsonl", "psp_spezial_v7_de.jsonl",
    "psp_spezial_v6_de.jsonl", "psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl",
    "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_v12_ultra.jsonl",
    "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"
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
print(f"Praxis- & Rechner-Wissensbank v16 fertig: {len(merged)} gepruefte Eintraege!")
