import json, re, time, urllib.parse, urllib.request
from pathlib import Path

OUT_JSONL = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_wiki_18k_60_40.jsonl")
API_URL = "https://wikipedia.org"
HEADERS = {"User-Agent": "PSP1000OfflineWikiBuilder/1.0 (Educational Homebrew Project)"}

TECH_CLUSTERS = [
    # Elektronik, Reparatur, Messtechnik & Bauteile
    "Elektronik", "Elektrotechnik", "Halbleiterbauelement", "Schaltungstechnik", "Messtechnik", "Loetverbindung",
    "Platine", "Spannungsversorgung", "Akkumulator", "Sensor", "Aktor", "Elektromotor", "Werkstoff",
    # Funk, HF-Technik & Telekommunikation
    "Amateurfunk", "Funktechnik", "Antennentechnik", "Hochfrequenztechnik", "Nachrichtentechnik", "Satellitenkommunikation",
    # PC, Hardware, Modding, Server, Netzwerk & Software
    "Computerhardware", "Prozessorarchitektur", "Speichermedium", "Rechnernetz", "Serverbetrieb", "Linux",
    "Programmiersprache", "Softwareentwicklung", "Betriebssystem", "Computersicherheit", "Kryptographie", "Open Source",
    # Konsolen, Retro-Computing, Smartphones & Embedded
    "Spielkonsole", "Handheld-Konsole", "Einplatinencomputer", "Mikrocontroller", "Smartphone", "Mobilbetriebssystem",
    "Emulation", "Computerspieltechnik", "Displaytechnik",
    # Smart Home, Automation & Energie
    "Gebaeudeautomation", "Smart Home", "Internet der Dinge", "Photovoltaik", "Energietechnik",
    # Audio, Tonstudio, Musiktechnik, Veranstaltungstechnik & Licht
    "Tontechnik", "Tonstudio", "Musikinstrument", "Elektronisches Musikinstrument", "Akustik", "Lautsprecher",
    "Veranstaltungstechnik", "Buehnentechnik", "Lichttechnik", "Lasertechnik", "Videotechnik",
    # Kamera, Foto & Optik
    "Fototechnik", "Digitalfotografie", "Objektiv", "Optisches Instrument",
    # Naturwissenschaften, Medizin & Geografie als solide Basis
    "Physik", "Chemie", "Astronomie", "Medizin", "Erste Hilfe", "Geografie Deutschlands", "Bayern"
]

seen_titles = set()
core_entries = []
univ_entries = []

def clean_extract(txt):
    if not txt:
        return None
    txt = re.sub(r"\([^)]*\)", "", txt)
    txt = re.sub(r"\s+", " ", txt).strip()
    if len(txt) < 35 or "Begriffsklaerung" in txt or "steht fuer:" in txt:
        return None
    if len(txt) > 185:
        cut = txt[:185].rfind(".")
        txt = txt[:cut + 1] if cut >= 45 else (txt[:182].rsplit(" ", 1)[0] + ".")
    return txt

def fetch_api(params):
    url = API_URL + "?" + urllib.parse.urlencode(params)
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=15) as resp:
        return json.loads(resp.read().decode("utf-8"))

print("=== PHASE 1: Lade 60% breiten Technik-, Maker-, Studio-, IT- & Elektronik-Kosmos (~10.800 Artikel) ===")
for kw in TECH_CLUSTERS:
    if len(core_entries) >= 10800:
        break
    for offset in (0, 50, 100):
        if len(core_entries) >= 10800:
            break
        try:
            data = fetch_api({
                "action": "query", "format": "json",
                "generator": "search", "gsrsearch": kw, "gsrlimit": 50, "gsroffset": offset, "gsrnamespace": 0,
                "prop": "extracts", "exintro": 1, "explaintext": 1, "exsentences": 2
            })
            pages = data.get("query", {}).get("pages", {})
            if not pages:
                break
            for p in pages.values():
                t = p.get("title", "").strip()
                if not t or t in seen_titles or ":" in t:
                    continue
                ext = clean_extract(p.get("extract", ""))
                if ext:
                    seen_titles.add(t)
                    core_entries.append((f"Was ist {t}?", ext))
            time.sleep(0.06)
        except Exception:
            time.sleep(0.25)
    if len(core_entries) % 1000 < 150:
        print(f"  Kernthemen-Kosmos gesammelt: {len(core_entries)} / 10.800 ...")

print(f"Phase 1 fertig: {len(core_entries)} Artikel aus deinem gesamten Technik-/Maker-/Studio-Kosmos!")

print("\n=== PHASE 2: Lade 40% Universal-Lexikon querbeet (~7.200 Artikel) ===")
TARGET_UNIV = max(5000, int(len(core_entries) * (40.0 / 60.0)))
attempts = 0
while len(univ_entries) < TARGET_UNIV and attempts < 450:
    attempts += 1
    try:
        data = fetch_api({
            "action": "query", "format": "json",
            "generator": "random", "grnnamespace": 0, "grnlimit": 50,
            "prop": "extracts", "exintro": 1, "explaintext": 1, "exsentences": 2
        })
        for p in data.get("query", {}).get("pages", {}).values():
            t = p.get("title", "").strip()
            if not t or t in seen_titles or ":" in t:
                continue
            ext = clean_extract(p.get("extract", ""))
            if ext:
                seen_titles.add(t)
                univ_entries.append((f"Was ist {t}?", ext))
        if len(univ_entries) % 1000 < 50:
            print(f"  Universal-Artikel gesammelt: {len(univ_entries)} / {TARGET_UNIV} ...")
        time.sleep(0.06)
    except Exception:
        time.sleep(0.25)

all_wiki = core_entries + univ_entries
with open(OUT_JSONL, "w", encoding="utf-8") as f:
    for q, a in all_wiki:
        f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

print(f"\nFERTIG! {len(all_wiki)} Wikipedia-Eintraege (60% Kosmos: {len(core_entries)}, 40% Universal: {len(univ_entries)}) gespeichert!")
