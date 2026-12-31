import json, math
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
facts = list()

for addr in range(1, 513):
    bits = [str(bit + 1) for bit in range(9) if (addr & (1 << bit))]
    facts.append((
        f"Welche DIP-Schalter stehen bei DMX-Adresse {addr} auf ON?",
        f"DMX-Startadresse {addr} am 9-Pol-DIP-Schalter: DIP {', '.join(bits)} auf ON stellen."
    ))

COLORS = ["Schwarz", "Braun", "Rot", "Orange", "Gelb", "Gruen", "Blau", "Violett", "Grau", "Weiss"]
E24_BASE = [
    (1,0),(1,1),(1,2),(1,3),(1,5),(1,6),(1,8),(2,0),(2,2),(2,4),(2,7),(3,0),
    (3,3),(3,6),(3,9),(4,3),(4,7),(5,1),(5,6),(6,2),(6,8),(7,5),(8,2),(9,1)
]
MULTS = [
    ("Gold", 0.1, "Ohm"), ("Schwarz", 1, "Ohm"), ("Braun", 10, "Ohm"), ("Rot", 100, "Ohm"),
    ("Orange", 1, "kOhm"), ("Gelb", 10, "kOhm"), ("Gruen", 100, "kOhm"), ("Blau", 1, "MOhm")
]
for d1, d2 in E24_BASE:
    for m_col, m_val, unit in MULTS:
        val = (d1 * 10 + d2) * m_val
        val_str = f"{val:.1f}".rstrip("0").rstrip(".") + f" {unit}"
        c1, c2 = COLORS[d1], COLORS[d2]
        facts.append((
            f"Widerstand Farbcode {c1} {c2} {m_col} Gold?",
            f"4-Band-Widerstand {c1}-{c2}-{m_col}-Gold: Wert {val_str} (+/- 5 Prozent Toleranz)."
        ))

QTH_LAT, QTH_LON = 48.2135, 12.8915
def haversine_km_brg(lat2, lon2):
    r = 6371.0
    p1, p2 = math.radians(QTH_LAT), math.radians(lat2)
    dp, dl = math.radians(lat2 - QTH_LAT), math.radians(lon2 - QTH_LON)
    a = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    dist = int(round(2 * r * math.atan2(math.sqrt(a), math.sqrt(1 - a))))
    y = math.sin(dl) * math.cos(p2)
    x = math.cos(p1) * math.sin(p2) - math.sin(p1) * math.cos(p2) * math.cos(dl)
    brg = int(round((math.degrees(math.atan2(y, x)) + 360.0) % 360.0))
    return dist, brg

FIELDS_10 = [
    ("JN", 0.0, 40.0), ("JO", 0.0, 50.0), ("IO", -20.0, 50.0), ("IN", -20.0, 40.0),
    ("KN", 20.0, 40.0), ("KO", 20.0, 50.0), ("KP", 20.0, 60.0), ("FN", -80.0, 40.0),
    ("PM", 120.0, 30.0), ("QF", 140.0, -40.0)
]
for fld, lon0, lat0 in FIELDS_10:
    for d_lon in range(10):
        for d_lat in range(10):
            loc = f"{fld}{d_lon}{d_lat}"
            c_lon = lon0 + d_lon * 2.0 + 1.0
            c_lat = lat0 + d_lat * 1.0 + 0.5
            km, brg = haversine_km_brg(c_lat, c_lon)
            facts.append((
                f"Wo liegt der Maidenhead-Locator {loc} von Haiming aus?",
                f"Locator {loc} (Mitte {c_lat:.1f}N, {c_lon:.1f}E): liegt {km} km auf Kompasspeilung {brg} Grad von Haiming (JN68KF)."
            ))

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in facts:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Teil 1 fertig: +{add} DMX-, E24- & Locator-Fakten gespeichert!")
