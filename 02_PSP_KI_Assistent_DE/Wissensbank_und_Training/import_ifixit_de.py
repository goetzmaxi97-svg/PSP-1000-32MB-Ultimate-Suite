import json, re, time, urllib.parse, urllib.request
from pathlib import Path

OUT_JSONL = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_ifixit_reparaturen_de.jsonl")
API_BASE = "https://" + "de." + "ifixit.com" + "/api/2.0/guides"
HEADERS = {"User-Agent": "PSP1000OfflineRepairKB/1.0 (Educational Homebrew Project)"}

# 1. Praxisnahe Schritt-fuer-Schritt Reparaturanleitungen (PSP, Konsolen, PC, Smartphone, Tonstudio, Elektronik)
CURATED_REPAIRS = [
    ("Wie repariert man Analogstick-Drift bei der PSP-1000?",
     "Reparatur PSP-1000 Analogstick: Frontplate-Schrauben loesen, Leitgummi (Conductive Rubber Pad) zwischen Stick und Mainboard mit Isopropanol reinigen und Schrauben gleichmaessig anziehen."),
    ("Wie reinigt man das UMD-Laufwerk der PSP-1000?",
     "Reparatur PSP UMD-Laufwerk: Laserlinse vorsichtig mit Wattestaebchen und 99% Isopropanol abtupfen und die Fuehrungsschiene des Schlittens minimal mit Silikonfett schmieren."),
    ("Wie tauscht man den Bildschirm der PSP-1000?",
     "Reparatur PSP-1000 Display: Frontcover abnehmen, Tastaturleiste unten vorsichtig aushebeln, die zwei Flachbandkabel (Bild und Backlight) am Mainboard entriegeln und neues LCD einsetzen."),
    ("Wie behebt man kratzende Drehregler am Mischpult oder Verstaerker?",
     "Reparatur kratzende Potis: Geraet stromlos machen, gezielt Tuner- oder Kontaktspray (z.B. Kontakt 61 / DeoxIT) in die Poti-Oeffnung spruehen, Regler 30-mal drehen und auslueften lassen."),
    ("Wie tauscht man aufgeblaehte Elkos auf einer Platine?",
     "Reparatur Elektrolytkondensatoren: Polung (Minusstreifen) merken, alte gewoelbte Elkos ausloeten, Loetaugen mit Entloetlitze reinigen und neue Low-ESR-Elkos gleicher Kapazitaet sowie mindestens gleicher Spannung einloeten."),
    ("Wie reinigt man Elektronik nach einem Wasserschaden?",
     "Reparatur Wasserschaden: Sofort Akku trennen, Platine mit 99-prozentigem Isopropanol und weicher ESD-Buerste von Korrosion reinigen und mindestens 24 Stunden vollstaendig trocknen lassen."),
    ("Wie loest man einen verklebten Smartphone-Akku sicher?",
     "Reparatur Smartphone-Akku: Rueckseite mit Foen oder Heizkissen auf ca. 60 Grad erwaermen, Klebestreifen mit etwas Isopropanol anloesen und Akku niemals mit spitzem Metall hebeln (Brandgefahr)."),
    ("Wie behebt man einen Wackelkontakt an einer USB- oder Ladebuchse?",
     "Reparatur Ladebuchse: Zuerst mit einem nichtleitenden Zahnstocher aus Holz oder Kunststoff festgedrueckte Flusen aus der Buchse holen, bevor man Loetstellen prueft."),
    ("Wie erneuert man Waermeleitpaste bei PC oder Konsole?",
     "Reparatur Kuehlung: Kuehlkoerper abnehmen, alte trockene Paste mit Isopropanol von Chip und Kuehler entfernen, erbsengrossen Klecks frische Waermeleitpaste auftragen und Kuehler ueber Kreuz festschrauben."),
    ("Wie repariert man abgerissene Loetpads auf einer Platine?",
     "Reparatur abgerissenes Loetpad: Naechstgelegene Leiterbahn vorsichtig mit Glasfaserstift freilegen, verzinnen und den Pin mit einem duennen isolierten Kupferlackdraht (Jumper Wire) bruecken."),
    ("Wie prueft man ein defektes Netzteil mit dem Multimeter?",
     "Diagnose Netzteil: Primaersicherung auf Durchgang pruefen, Optokoppler und Gleichrichterdioden im Diodentest messen sowie Ausgangselkos auf Kurzschluss oder Kapazitaetsverlust kontrollieren."),
    ("Wie repariert man klemmende Tasten bei Controllern oder Handhelds?",
     "Reparatur klemmende Tasten: Gehaeuse oeffnen, Tasten und Silikonmatte in warmem Spuelwasser reinigen, Kontaktflaechen auf der Platine mit Isopropanol abwischen und trocken wieder einbauen.")
]

entries = list(CURATED_REPAIRS)
seen = {q.lower() for q, _ in entries}

# 2. Deutsche iFixit-Guides ueber die oeffentliche API abrufen
print("Lade deutschsprachige Reparaturanleitungen von https://ifixit.com ...")
for offset in range(0, 1200, 200):
    try:
        url = f"{API_BASE}?limit=200&offset={offset}"
        req = urllib.request.Request(url, headers=HEADERS)
        with urllib.request.urlopen(req, timeout=15) as resp:
            guides = json.loads(resp.read().decode("utf-8"))
        if not guides:
            break
        for g in guides:
            title = (g.get("title") or "").strip()
            subj = (g.get("subject") or "").strip()
            cat = (g.get("category") or "").strip()
            diff = (g.get("difficulty") or "").strip()
            summary = re.sub(r"\s+", " ", (g.get("summary") or "")).strip()
            if not title or len(title) < 6:
                continue
            q = f"Reparaturanleitung iFixit: {title}"
            if len(q) > 115:
                q = q[:115].rsplit(" ", 1)[0]
            if q.lower() in seen:
                continue
            parts = []
            if cat:
                parts.append(f"Geraet: {cat}")
            if diff:
                parts.append(f"Schwierigkeit: {diff}")
            if summary:
                parts.append(summary)
            elif subj:
                parts.append(f"Anleitung zum Zerlegen und Reparieren von {subj} ({title}).")
            else:
                parts.append(f"Schritt-fuer-Schritt Reparaturanleitung fuer {title}.")
            ans = " | ".join(parts)
            if len(ans) > 235:
                ans = ans[:232].rsplit(" ", 1)[0] + "."
            seen.add(q.lower())
            entries.append((q, ans))
        print(f"  iFixit-Guides gesammelt: {len(entries)} ...")
        time.sleep(0.15)
    except Exception as e:
        print(f"  Hinweis bei Offset {offset}: {e}")
        break

with open(OUT_JSONL, "w", encoding="utf-8") as f:
    for q, a in entries:
        f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

print(f"\nFERTIG! {len(entries)} deutsche iFixit- & Elektronik-Reparaturanleitungen gespeichert!")
