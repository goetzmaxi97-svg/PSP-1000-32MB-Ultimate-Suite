import glob, json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V25_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_v25_final.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

QA_V25 = [
    ("Wie starte ich das interaktive 5 Runden Wissensquiz?", "Schreibe einfach quiz starten oder pruef mich in den Chat und antworte dann jeweils mit A, B oder C."),
    ("Was bedeutet Stehwellenverhaeltnis SWR bei einer Funkantenne?", "Das Stehwellenverhaeltnis zeigt wie gut Antenne und Kabel an fuenfzig Ohm angepasst sind; ein Wert nahe eins Komma eins bedeutet optimale Abstrahlung ohne Leistungsverlust."),
    ("Wozu dient ein Balun bei einer Dipol Antenne?", "Ein Balun verbindet ein unsymmetrisches Koaxialkabel mit einer symmetrischen Dipol-Antenne und verhindert stoerende Mantelwellen auf dem Kabelschirm."),
    ("Welche Aufgabe hat das Batteriemanagementsystem BMS in einem Lithium Akku?", "Das BMS ueberwacht jede einzelne Zellspannung, schuetzt vor Ueberladung, Tiefentladung und Kurzschluss und gleicht Ladeunterschiede per Balancing aus."),
    ("Worin unterscheiden sich TCP und UDP im Netzwerk?", "TCP prueft jedes Datenpaket auf Vollstaendigkeit und richtige Reihenfolge, waehrend UDP Daten ohne Bestaetigung mit minimaler Verzoegerung fuer Audio, Video und Spiele sendet."),
    ("Welche Aufgabe haben DNS und DHCP im Heimnetzwerk?", "DHCP vergibt automatisch IP-Adressen an neue Geraete im WLAN, waehrend DNS lesbare Internetnamen wie beispiel Punkt de in numerische IP-Adressen uebersetzt."),
    ("Wie funktioniert ein verschluesselter SSH Zugang auf Linux Server?", "Secure Shell baut eine kryptografisch geschuetzte Kommandozeilenverbindung ueber Port zweiundzwanzig auf und erlaubt sichere Fernwartung sowie Dateiuebertragung per SCP."),
    ("Was ist der Jetstream in der oberen Atmosphaere?", "Der Jetstream ist ein starkes Starkwindband in rund neun bis zwoelf Kilometern Hoehe, das Verkehrsflugzeuge in Ostrichtung um ueber zweihundert Stundenkilometer beschleunigen kann."),
    ("Was bedeutet Mach eins bei Flugzeugen?", "Mach eins entspricht genau der aktuellen Schallgeschwindigkeit in der umgebenden Luft, die in Reiseflughoehe bei minus fuenfzig Grad rund eintausendsechzig Stundenkilometer betraegt."),
    ("Wie funktioniert die Enteisung an Tragflaechen und Triebwerken?", "Heisse Zapfluft aus den Triebwerken oder elektrische Heizmatten erwaermen die Fluegelvorderkanten und Lufteinlaesse, damit sich kein gefaehrliches Eis ansetzt."),
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen."
with open(V25_JSONL, "w", encoding="utf-8") as f:
    for q, a in QA_V25:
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
print(f"Wissensbank v25 komplett: {len(merged)} gepruefte Eintraege!")
