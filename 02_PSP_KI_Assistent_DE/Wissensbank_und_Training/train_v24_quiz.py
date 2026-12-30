import glob, json, os, re, struct
TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V24_JSONL = os.path.join(TRAIN_DIR, "psp_quiz_v24.jsonl")
from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

QUIZ_QA = [
    ("quiz starten pruefung", "Willkommen beim PSP-Wissensquiz! Waehle ein Thema mit quiz elektronik, quiz funk, quiz programmieren, quiz luftfahrt oder quiz bayern."),
    ("quiz elektronik", "Elektronik-Frage: Welchen Vorwiderstand braucht eine rote LED mit ein Komma acht Volt an fuenf Volt bei fuenfzehn Milliampere? Antwort: Rund zweihundertzwanzig Ohm."),
    ("quiz funk sdr", "Funk-Frage: Auf welcher Frequenz senden Verkehrsflugzeuge ihre ADS-B-Positionsdaten? Antwort: Auf eintausendneunzig Megahertz mit AM-Modulation."),
    ("quiz programmieren code", "Programmier-Frage: Welches Schluesselwort verhindert in C, dass der Compiler ein Hardware-Register wegoptimiert? Antwort: Das Schluesselwort volatile."),
    ("quiz luftfahrt piloten", "Luftfahrt-Frage: Welchen Transpondercode Squawk stellt ein Pilot bei einem allgemeinen Luftnotfall ein? Antwort: Den Notfallcode siebentausendsiebenhundert."),
    ("quiz bayern heimat", "Heimat-Frage: Welche beiden Fluesse treffen direkt bei Haiming in Oberbayern zusammen? Antwort: Der Inn und die Salzach am Europareservat Unterer Inn."),
    ("quiz pc hardware bios", "PC-Hardware-Frage: Mit welchem guenstigen USB-Programmiergeraet beschreibt man einen BIOS-Flash-Chip direkt per Klemme? Antwort: Mit einem SPI-Flasher wie dem CH341A."),
    ("quiz android modding", "Android-Frage: Welche Partition speichert bei Android Verified Boot die Pruefsummen und wird fuer GSIs deaktiviert? Antwort: Die Partition vbmeta."),
]
SYS = "Du bist ein praeziser deutscher Quiz- und Technik-Assistent auf der Sony PSP-1001."
with open(V24_JSONL, "w", encoding="utf-8") as f:
    for q, a in QUIZ_QA:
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
for fp in sorted(glob.glob(os.path.join(TRAIN_DIR, "psp_*.jsonl")), reverse=True):
    if "babylm" in fp or "master" in fp: continue
    for line in open(fp, encoding="utf-8"):
        obj = json.loads(line)
        msgs = obj.get("messages", [])
        if len(msgs) < 3: continue
        q, a = msgs[1].get("content", ""), msgs[2].get("content", "")
        if any(b in a for b in ["Marieke", "Max weiß", "Leo, das ist", "einsperren"]): continue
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
print(f"Wissensbank v24 komplett: {len(merged)} gepruefte Eintraege!")
