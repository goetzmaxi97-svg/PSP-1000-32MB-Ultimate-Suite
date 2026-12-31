import json, re, time, urllib.parse, urllib.request
from pathlib import Path

OUT_JSONL = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_wiki_18k_60_40.jsonl")
API_URL = "https://" + "de." + "wikipedia.org" + "/w/api.php"
HEADERS = {"User-Agent": "PSP1000OfflineWikiBuilder/2.0 (Educational Homebrew Project)"}

TECH_CLUSTERS = [
    # Elektronik, Bauteile, Reparatur & Messtechnik
    "Elektronik", "Elektrotechnik", "Halbleiterbauelement", "Schaltungstechnik", "Messtechnik", "Loeten",
    "Leiterplatte", "Spannungsversorgung", "Akkumulator", "Sensor", "Aktor", "Elektromotor", "Werkstoff",
    "Transistor", "Kondensator", "Widerstand", "Spule", "Diode", "Oszillator", "Verstaerker", "Mikrocontroller",
    "Netzteil", "Schaltnetzteil", "SMD", "Multimeter", "Oszilloskop", "Transformator", "Relais",
    # Amateurfunk, HF & Telekommunikation
    "Amateurfunk", "Funktechnik", "Antennentechnik", "Hochfrequenztechnik", "Nachrichtentechnik", "Satellitenkommunikation",
    "Kurzwelle", "Frequenz", "Modulation", "Dipol", "SDR", "Transceiver", "Koaxialkabel", "Wellenausbreitung",
    # PC, Hardware, Modding, Server, Netzwerk & Programmieren
    "Computerhardware", "Prozessorarchitektur", "Speichermedium", "Rechnernetz", "Server", "Linux",
    "Programmiersprache", "Softwareentwicklung", "Betriebssystem", "Computersicherheit", "Kryptographie", "Open Source",
    "Personal Computer", "Hauptplatine", "Prozessor", "Arbeitsspeicher", "Grafikkarte", "Wasserkuehlung",
    "BIOS", "UEFI", "Festplatte", "Solid-State-Drive", "Compiler", "Python", "C Programmiersprache", "Firmware",
    # Konsolen, Retro-Computing, Smartphones & Embedded
    "Spielkonsole", "Handheld-Konsole", "Einplatinencomputer", "Smartphone", "Android", "iOS",
    "Emulation", "Computerspiel", "Displaytechnik", "PlayStation", "Raspberry Pi", "ESP32", "Custom-ROM",
    # Smart Home, Automation & Energie
    "Gebaeudeautomation", "Smart Home", "Internet der Dinge", "Photovoltaik", "Energietechnik", "MQTT", "KNX",
    # Audio, Tonstudio, Musik, Veranstaltungstechnik & Licht
    "Tontechnik", "Tonstudio", "Musikinstrument", "Elektronisches Musikinstrument", "Akustik", "Lautsprecher",
    "Veranstaltungstechnik", "Buehnentechnik", "Lichttechnik", "Lasertechnik", "Videotechnik",
    "Mischpult", "Mikrofon", "Synthesizer", "MIDI", "Endstufe", "Equalizer", "DMX Lichttechnik",
    # Kamera, Foto & Optik
    "Fototechnik", "Digitalfotografie", "Objektiv", "Optisches Instrument", "Bildsensor", "Digitalkamera",
    # Naturwissenschaften, Medizin, KFZ & Geografie
    "Physik", "Chemie", "Astronomie", "Medizin", "Erste Hilfe", "Kraftfahrzeugtechnik", "Verbrennungsmotor",
    "Geografie Deutschlands", "Bayern", "Oberbayern", "Alpen", "Donau"
]

seen_titles = set()
core_entries = []
univ_entries = []

if OUT_JSONL.exists():
    for line in open(OUT_JSONL, encoding="utf-8"):
        try:
            obj = json.loads(line)
            msgs = obj.get("messages", [])
            if len(msgs) >= 2:
                q, a = msgs[-2]["content"], msgs[-1]["content"]
                t = q.replace("Was ist ", "").rstrip("?")
                seen_titles.add(t)
                core_entries.append((q, a))
        except Exception:
            pass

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

TARGET_CORE = 9000
TARGET_UNIV = 6000

print(f"=== PHASE 1: Skaliere 60% Kernthemen-Kosmos auf {TARGET_CORE} Artikel (Start: {len(core_entries)}) ===")
for kw in TECH_CLUSTERS:
    if len(core_entries) >= TARGET_CORE:
        break
    for offset in range(0, 350, 50):
        if len(core_entries) >= TARGET_CORE:
            break
        try:
            data = fetch_api({
                "action": "query", "format": "json",
                "generator": "search", "gsrsearch": kw, "gsrlimit": 50, "gsroffset": offset, "gsrnamespace": 0,
                "prop": "extracts", "exintro": 1, "explaintext": 1, "exsentences": 2, "exlimit": "max"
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
            time.sleep(0.05)
        except Exception:
            time.sleep(0.25)
    if len(core_entries) % 1000 < 180:
        print(f"  Kernthemen-Kosmos: {len(core_entries)} / {TARGET_CORE} ...")

print(f"Phase 1 fertig: {len(core_entries)} Kernthemen-Artikel!")

print(f"\n=== PHASE 2: Lade 40% Universal-Lexikon auf {TARGET_UNIV} Artikel ===")
attempts = 0
while len(univ_entries) < TARGET_UNIV and attempts < 600:
    attempts += 1
    try:
        data = fetch_api({
            "action": "query", "format": "json",
            "generator": "random", "grnnamespace": 0, "grnlimit": 50,
            "prop": "extracts", "exintro": 1, "explaintext": 1, "exsentences": 2, "exlimit": "max"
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
            print(f"  Universal-Lexikon: {len(univ_entries)} / {TARGET_UNIV} ...")
        time.sleep(0.05)
    except Exception:
        time.sleep(0.25)

all_wiki = core_entries + univ_entries
with open(OUT_JSONL, "w", encoding="utf-8") as f:
    for q, a in all_wiki:
        f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

print(f"\nFERTIG! {len(all_wiki)} Wikipedia-Eintraege (60% Kosmos: {len(core_entries)}, 40% Universal: {len(univ_entries)}) gespeichert!")
