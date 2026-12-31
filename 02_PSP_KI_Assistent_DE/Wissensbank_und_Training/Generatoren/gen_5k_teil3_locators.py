import json, math
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
QTH_LAT, QTH_LON = 48.2500, 12.9600

def dist_brg(lat2, lon2):
    r = 6371.0
    p1, p2 = math.radians(QTH_LAT), math.radians(lat2)
    dp, dl = math.radians(lat2 - QTH_LAT), math.radians(lon2 - QTH_LON)
    a = math.sin(dp/2)**2 + math.cos(p1)*math.cos(p2)*math.sin(dl/2)**2
    km = int(round(2 * r * math.atan2(math.sqrt(a), math.sqrt(1 - a))))
    brg = int(round((math.degrees(math.atan2(math.sin(dl)*math.cos(p2), math.cos(p1)*math.sin(p2)-math.sin(p1)*math.cos(p2)*math.cos(dl))) + 360) % 360))
    return km, brg

MORE_FIELDS = [
    ("JM", 0.0, 30.0), ("JP", 0.0, 60.0), ("IM", -20.0, 30.0), ("IP", -20.0, 60.0),
    ("KM", 20.0, 30.0), ("LN", 40.0, 40.0), ("LO", 40.0, 50.0), ("LP", 40.0, 60.0),
    ("FM", -80.0, 30.0), ("FO", -80.0, 50.0), ("EM", -100.0, 30.0), ("EN", -100.0, 40.0),
    ("DM", -120.0, 30.0), ("DN", -120.0, 40.0), ("CM", -140.0, 30.0), ("CN", -140.0, 40.0),
    ("OM", 100.0, 30.0), ("ON", 100.0, 40.0), ("PN", 120.0, 40.0), ("QN", 140.0, 40.0),
    ("GG", -60.0, -30.0), ("GF", -60.0, -40.0), ("KG", 20.0, -30.0), ("KF", 20.0, -40.0),
    ("OF", 100.0, -40.0), ("PF", 120.0, -40.0), ("QG", 140.0, -30.0), ("RF", 160.0, -40.0),
    ("HM", -40.0, 30.0), ("HN", -40.0, 40.0), ("HO", -40.0, 50.0), ("HP", -40.0, 60.0),
    ("LM", 40.0, 30.0), ("LL", 40.0, 20.0), ("KL", 20.0, 20.0), ("JL", 0.0, 20.0),
    ("IL", -20.0, 20.0), ("FL", -80.0, 20.0), ("EL", -100.0, 20.0), ("DL", -120.0, 20.0),
    ("BL", -160.0, 20.0), ("OL", 100.0, 20.0), ("PL", 120.0, 20.0), ("QL", 140.0, 20.0),
    ("QK", 140.0, 10.0), ("PK", 120.0, 10.0), ("OK", 100.0, 10.0), ("FK", -80.0, 10.0)
]

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for fld, lon0, lat0 in MORE_FIELDS:
        for d_lon in range(10):
            for d_lat in range(10):
                loc = f"{fld}{d_lon}{d_lat}"
                c_lon = lon0 + d_lon * 2.0 + 1.0
                c_lat = lat0 + d_lat * 1.0 + 0.5
                km, brg = dist_brg(c_lat, c_lon)
                q = f"Wo liegt der Maidenhead-Locator {loc} von Julbach/Haiming aus?"
                a = f"Locator {loc} (Mitte {c_lat:.1f}N, {c_lon:.1f}E): liegt {km} km auf Kompasspeilung {brg} Grad von Julbach/Haiming (JN68KF)."
                if q not in ex:
                    f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
                    add += 1
print(f"Teil 3 fertig: +{add} weltweite DX-Locator-Quadrate gespeichert!")
