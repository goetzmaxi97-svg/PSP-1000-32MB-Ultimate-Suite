import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V13_JSONL = os.path.join(TRAIN_DIR, "psp_kurzfragen_v13.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

KURZ_QA = [
    ("servus hallo gruss", "Servus! Ich bin dein deutscher PSP-Assistent. Stell mir gern eine kurze Frage oder tippe zwei Stichwoerter ein."),
    ("danke passt super merci", "Sehr gerne! Wenn du noch etwas brauchst, melde dich jederzeit wieder."),
    ("foto screenshot machen", "Druecke gleichzeitig die Note-Taste und die rechte Schultertaste R, um sofort ein Bildschirmfoto im Ordner PICTURE zu speichern."),
    ("app wechseln switcher", "Druecke gleichzeitig L, R und die Note-Taste, um den schnellen App-Switcher zu oeffnen."),
    ("copilot overlay oeffnen", "Mit der Tastenkombination L plus R plus Note blendest du das Copilot-Schnellmenue direkt ueber jeder Anwendung ein."),
    ("akku volt spannung pruefen", "Oeffne das PSP Hardware Lab oder den SuiteManager, um deine exakte Akkuspannung in Millivolt und die Zelltemperatur abzulesen."),
    ("akku leer schwach sparen", "Reduziere die Display-Helligkeit mit der Bildschirmtaste, schalte das WLAN links am Gehaeuse aus und senke im VSH-Menue den Takt auf zweihundertzweiundzwanzig Megahertz."),
    ("cpu takt mhz hochstellen", "Druecke im Hauptmenue die Select-Taste fuer das VSH-Menue und stelle den CPU-Takt auf dreihundertdreiunddreissig Megahertz fuer maximale Leistung."),
    ("stick drift kalibrieren", "Oeffne das PSP Hardware Lab fuer den Analog-Stick-Kalibrator oder drehe den Analog-Stick mehrmals vollstaendig im Kreis."),
    ("wlan geht nicht router verbinden", "Pruefe den WLAN-Schalter an der linken Seite der PSP und nutze ein WLAN mit WPA-TKIP oder einen offenen Smartphone-Hotspot, da WPA2 auf der PSP-1000 nicht unterstuetzt wird."),
    ("sd karte exfat gross", "Der DratiniFS-Treiber in der Suite erlaubt es der PSP-1000, auch grosse exFAT-Speicherkarten von vierundsechzig Gigabyte bis zwei Terabyte zu nutzen."),
    ("stimme wechseln katja conrad tts", "In den Einstellungen des KI-Assistenten kannst du jederzeit zwischen der weiblichen HD-Stimme Katja und der maennlichen HD-Stimme Conrad wechseln."),
    ("haiming info ort", "Haiming liegt in Oberbayern im Landkreis Altoetting direkt am Zusammenfluss von Inn und Salzach auf rund dreihundertzweiundsechzig Metern Hoehe."),
    ("burghausen burg laenge", "Die Burg zu Burghausen ist mit eintausendeinuendfuenfzig Metern Laenge die laengste Burganlage der Welt hoch ueber der Salzach."),
    ("3dmark benchmark starten", "Starte das Modul 19 PSP 3DMark 2026 im Spielemenue fuer Fire Strike, Time Spy, Port Royal und den zwanzigfachen Stresstest."),
    ("oszilloskop messen mikrofon", "Starte das Modul 13 PSP Oscilloscope und schliesse ein geschuetztes Audiosignal unter zwei Volt an den Headset-Mikrofoneingang an."),
    ("sdr funk flugzeuge empfangen", "Starte SDRPlusPlus und waehle eintausendneunzig Megahertz fuer Flugzeugradar oder achtundachtzig bis einhundertacht Megahertz fuer UKW-Radio."),
    ("flipper fernbedienung irda", "Starte das Modul 05 PSPFlipper und richte die obere Infrarot-Schnittstelle deiner PSP-1000 direkt auf den Fernseher aus."),
    ("dateien kopieren ftp wlan", "Oeffne den CX File Explorer, aktiviere den WLAN-FTP-Server und greife am PC ueber die angezeigte IP-Adresse auf deine Speicherkarte zu."),
    ("neues wissen merken speichern", "Schreibe merke Doppelpunkt gefolgt von deiner Frage, einem Gleichheitszeichen und der Antwort, um eigenes Wissen dauerhaft zu speichern."),
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V13_JSONL, "w", encoding="utf-8") as f:
    for q, a in KURZ_QA:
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
print(f"Wissensbank v13 (inkl. PSP-Pad Kurzfragen & Umgangssprache) fertig: {len(merged)} Eintraege!")
