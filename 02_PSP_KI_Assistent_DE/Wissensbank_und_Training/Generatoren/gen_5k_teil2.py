import json, math
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
facts = list()

for kt in range(60, 660, 6):
    facts.append((
        f"Wie viel km/h sind {kt} Knoten Geschwindigkeit?",
        f"Luftfahrt-Umrechnung: {kt} Knoten (kt) entsprechen exakt {int(round(kt * 1.852))} km/h."
    ))

for fl in range(10, 460, 5):
    ft = fl * 100
    facts.append((
        f"Welche Hoehe hat Flugflaeche FL{fl:03d}?",
        f"Flugflaeche FL{fl:03d}: entspricht {ft} Fuss beziehungsweise {int(round(ft * 0.3048))} Metern ueber Standarddruck 1013,25 hPa."
    ))

DIRS = ["Nord", "Nord-Nordost", "Nordost", "Ost-Nordost", "Ost", "Ost-Suedost", "Suedost", "Sued-Suedost",
        "Sued", "Sued-Suedwest", "Suedwest", "West-Suedwest", "West", "West-Nordwest", "Nordwest", "Nord-Nordwest"]
for deg in range(0, 360):
    rec = (deg + 180) % 360
    himm = DIRS[int(((deg + 11.25) % 360) // 22.5)]
    facts.append((
        f"Was ist der Gegenkurs zu Kompasskurs {deg} Grad?",
        f"Kurs {deg:03d} Grad ({himm}): der exakte Gegenkurs (Reciprocal Heading) betraegt {rec:03d} Grad."
    ))

for i in range(105, 505, 5):
    swr = i / 100.0
    rho = (swr - 1.0) / (swr + 1.0)
    facts.append((
        f"Wie hoch ist der Leistungsverlust bei SWR {swr:.2f}?",
        f"Bei SWR {swr:.2f} betraegt die Rueckflussdaempfung {round(-20.0 * math.log10(rho), 1)} dB und {round((rho ** 2) * 100.0, 2)} Prozent Leistung werden reflektiert."
    ))

for dbm in range(-120, 51):
    mw = 10.0 ** (dbm / 10.0)
    v_rms = math.sqrt((mw / 1000.0) * 50.0)
    p_str = f"{mw/1000.0:.3g} W" if mw >= 1000.0 else (f"{mw:.3g} mW" if mw >= 0.001 else (f"{mw*1000.0:.3g} uW" if mw >= 1e-6 else f"{mw*1e6:.3g} nW"))
    v_str = f"{v_rms:.3g} V" if v_rms >= 0.1 else (f"{v_rms*1000.0:.3g} mV" if v_rms >= 0.0001 else f"{v_rms*1e6:.3g} uV")
    facts.append((
        f"Wie viel Watt und Volt sind {dbm} dBm an 50 Ohm?",
        f"HF-Pegel {dbm} dBm an 50 Ohm: entspricht {p_str} Leistung und {v_str} Effektivspannung."
    ))

for ch in range(1, 17):
    fq = 446.00625 + (ch - 1) * 0.0125
    facts.append((f"Welche Frequenz hat PMR446 Kanal {ch}?", f"PMR446 Kanal {ch}: liegt bei {fq:.5f} MHz (12,5 kHz Raster, 0,5 W ERP lizenzfrei)."))

for ch_idx in range(0, 80):
    fq_2m = 145.000 + ch_idx * 0.0125
    facts.append((f"Welche Betriebsart gilt auf 2m Frequenz {fq_2m:.4f} MHz?", f"2m-Band {fq_2m:.4f} MHz: IARU Region 1 FM-Bereich (12,5 kHz Raster)."))

for cidr in range(1, 33):
    mask_int = (0xFFFFFFFF << (32 - cidr)) & 0xFFFFFFFF
    mask_str = ".".join(str((mask_int >> s) & 255) for s in (24, 16, 8, 0))
    hosts = max(1, (1 << (32 - cidr)) - 2) if cidr < 31 else (2 if cidr == 31 else 1)
    facts.append((f"Welche Subnetzmaske gehoert zu CIDR /{cidr}?", f"IPv4 CIDR /{cidr}: Subnetzmaske {mask_str} ({hosts} nutzbare Host-Adressen)."))

for exp in range(0, 33):
    facts.append((f"Wie viel ist 2 hoch {exp}?", f"Zweierpotenz 2^{exp}: ergibt exakt {1 << exp}."))

for a in range(8):
    for b in range(8):
        for c in range(8):
            sq = f"{a}{b}{c}0"
            if sq == "7700": role = "Internationaler Luftnotfall (Emergency)"
            elif sq == "7600": role = "Funkausfall (Radio Failure)"
            elif sq == "7500": role = "Flugzeugentfuehrung (Hijacking)"
            elif sq == "7000": role = "Standard-VFR-Sichtflugcode in Europa/Deutschland"
            elif sq == "2000": role = "Standard-IFR-Code vor Radaridentifizierung"
            elif sq == "1000": role = "Mode-S-IFR-Standardcode in Mitteleuropa"
            elif sq.startswith("002"): role = "Deutscher Sonder-Squawk fuer Rettungshubschrauber (SAR/ADAC)"
            elif sq.startswith("003"): role = "Deutscher Sonder-Squawk fuer Polizeihubschrauber"
            elif sq.startswith("000"): role = "Deutscher Sonder-Squawk fuer militaerische Tieffluege"
            elif a in (1, 2, 3, 4, 5, 6): role = f"Zugewiesener ATC-Radar-Transpondercode im Block {a}000-{a}777"
            else: role = f"Sonder- und Test-Transponderblock {a}000-{a}777"
            facts.append((f"Welche Bedeutung hat Transponder-Squawk {sq}?", f"Transponder-Code {sq}: {role}."))

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in facts:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Teil 2 fertig: +{add} Luftfahrt-, Kurs-, HF-Pegel-, Netzwerk- & Squawk-Fakten gespeichert!")
