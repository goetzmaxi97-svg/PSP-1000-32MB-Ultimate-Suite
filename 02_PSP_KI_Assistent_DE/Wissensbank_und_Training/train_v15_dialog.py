import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V15_JSONL = os.path.join(TRAIN_DIR, "psp_dialog_v15.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

DIALOG_QA = [
    ("Was kannst du alles hilfe uebersicht", "Ich beantworte dir Fachfragen zu Technik, Funk, Elektronik, Geografie und deiner PSP-1001, rechne Formeln aus, lese Live-Daten aus WaveOS und 3DMark und merke mir neues Wissen per merke Doppelpunkt."),
    ("Das stimmt nicht korrektur falsch", "Danke fuer den wichtigen Hinweis! Bitte schreibe mir den richtigen Sachverhalt mit merke Doppelpunkt Frage Gleichheitszeichen Antwort, dann speichere ich die korrigierte Version sofort ab."),
    ("Kannst du das bitte genauer oder einfacher erklaeren", "Sehr gerne! Formuliere deine Frage einfach mit dem konkreten Stichwort wie Spannung, Frequenz oder Takt, dann gebe ich dir eine direkte, leicht verstaendliche Erklaerung."),
    ("Welche Spannung meinst du akku oder netzteil", "Zur Klarstellung: Der Lithium-Ionen-Akku der PSP arbeitet mit drei Komma sechs bis vier Komma zwei Volt, waehrend das aeussere Steckernetzteil genau fuenf Volt Gleichspannung liefert."),
    ("Welchen Speicher meinst du ram oder sd karte", "Zur Klarstellung: Die PSP-1000 hat zweiunddreissig Megabyte schnellen Arbeitsspeicher RAM und nutzt zusaetzlich deine eingesteckte Memory-Stick- oder SD-Karte als dauerhaften Datenspeicher."),
    ("Ist das gefaehrlich sicherheit hochspannung netzspannung", "Arbeite niemals an geoeffneten Geraeten unter zweihundertdreissig Volt Netzspannung und halte beim Messen am PSP-Mikrofoneingang immer die Grenze von hoechstens zwei Volt ein."),
    ("Wie kann ich eine Rechenaufgabe stellen", "Gib einfach eine Rechnung wie zwölf mal acht oder vierundzwanzig V und zwei A ein, dann berechne ich dir sofort Ergebnis, Leistung in Watt und Widerstand in Ohm."),
    ("Wie frage ich nach dem aktuellen Lied in WaveOS", "Frage mich einfach welches Lied laeuft gerade oder was spielt WaveOS, dann lese ich den aktuellen Titel direkt von deiner Speicherkarte aus."),
    ("Wie frage ich nach meinem letzten 3DMark Ergebnis", "Frage mich nach deinem letzten Benchmark Ergebnis oder 3DMark Score, dann lese ich die gespeicherten Punkte direkt aus der Ergebnisdatei vor."),
    ("Gute Nacht oder bis morgen", "Gute Nacht und bis zum naechsten Mal! Deine neuen Eintraege und Einstellungen bleiben sicher auf der Speicherkarte gespeichert."),
]

SYS = "Du bist ein praeziser, hoeflicher deutscher Offline-Assistent auf der Sony PSP-1001."
with open(V15_JSONL, "w", encoding="utf-8") as f:
    for q, a in DIALOG_QA:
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
    "psp_dialog_v15.jsonl", "psp_troubleshoot_v14.jsonl", "psp_kurzfragen_v13.jsonl",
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
print(f"Dialog- & Live-Suite-Wissensbank v15 fertig: {len(merged)} gepruefte Eintraege!")
