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

AIRPORTS = [
    ("EDMY", "---", "Verkehrslandeplatz Muehldorf", 48.28, 12.50, "Grasbahn 08/26 (850 m)"),
    ("EDME", "---", "Verkehrslandeplatz Eggenfelden", 48.40, 12.72, "Asphaltbahn 08/26 (1.160 m)"),
    ("EDMS", "---", "Flugplatz Straubing-Wallmuehle", 48.90, 12.52, "Asphaltbahn 10/28 (1.350 m)"),
    ("EDMV", "---", "Flugplatz Vilshofen an der Donau", 48.64, 13.19, "Asphaltbahn 12/30 (1.116 m)"),
    ("EDMA", "AGB", "Flughafen Augsburg", 48.43, 10.93, "Asphaltbahn 07/25 (1.594 m)"),
    ("EDMO", "OBF", "Sonderflughafen Oberpfaffenhofen", 48.08, 11.28, "Asphaltbahn 04/22 (2.286 m)"),
    ("EDJA", "FMM", "Flughafen Memmingen Allgaeu", 47.99, 10.24, "Asphaltbahn 06/24 (2.981 m)"),
    ("EDNY", "FDH", "Flughafen Friedrichshafen Bodensee", 47.67, 9.51, "Asphaltbahn 06/24 (2.356 m)"),
    ("EDDR", "SCN", "Flughafen Saarbruecken", 49.21, 7.11, "Asphaltbahn 09/27 (2.000 m)"),
    ("EDFH", "HHN", "Flughafen Frankfurt-Hahn", 49.95, 7.26, "Asphaltbahn 03/21 (3.800 m)"),
    ("EDDG", "FMO", "Flughafen Muenster/Osnabrueck", 52.13, 7.68, "Asphaltbahn 07/25 (2.170 m)"),
    ("EDLP", "PAD", "Flughafen Paderborn/Lippstadt", 51.61, 8.62, "Asphaltbahn 06/24 (2.180 m)"),
    ("EDLW", "DTM", "Flughafen Dortmund", 51.52, 7.61, "Asphaltbahn 06/24 (2.000 m)"),
    ("EDDC", "DRS", "Flughafen Dresden", 51.13, 13.77, "Asphaltbahn 04/22 (2.850 m)"),
    ("EDDE", "ERF", "Flughafen Erfurt-Weimar", 50.98, 10.96, "Asphaltbahn 10/28 (2.600 m)"),
    ("ETNL", "RLG", "Flughafen Rostock-Laage", 53.92, 12.28, "Zivil- und Militaerflugplatz Eurofighter"),
    ("LOAN", "---", "Flugplatz Wiener Neustadt Ost", 47.84, 16.26, "Niederoesterreich"),
    ("LOKL", "---", "Flugplatz Lienz-Nikolsdorf", 46.80, 12.88, "Osttirol"),
    ("LOIH", "---", "Flugplatz Hohenems-Dornbirn", 47.38, 9.70, "Vorarlberg"),
    ("LSZR", "ACH", "Flughafen St. Gallen-Altenrhein", 47.49, 9.56, "Bodensee Schweiz"),
    ("LSZB", "BRN", "Flughafen Bern-Belp", 46.91, 7.50, "Bundeshauptstadt Schweiz"),
    ("LSZA", "LUG", "Flughafen Lugano-Agno", 46.00, 8.91, "Tessin Schweiz"),
    ("ELLX", "LUX", "Flughafen Luxemburg Findel", 49.62, 6.20, "Grossherzogtum Luxemburg"),
    ("EIDW", "DUB", "Flughafen Dublin", 53.42, -6.27, "Hauptstadt Irland"),
    ("EGCC", "MAN", "Flughafen Manchester", 53.35, -2.27, "Nordwestengland"),
    ("EGPH", "EDI", "Flughafen Edinburgh", 55.95, -3.37, "Schottland"),
    ("LFPO", "ORY", "Flughafen Paris-Orly", 48.72, 2.36, "Suedparis Frankreich"),
    ("LFMN", "NCE", "Flughafen Nizza Cote d Azur", 43.66, 7.22, "Suedfrankreich"),
    ("LFLL", "LYS", "Flughafen Lyon Saint-Exupery", 45.73, 5.08, "Frankreich"),
    ("LIML", "LIN", "Flughafen Mailand-Linate", 45.45, 9.28, "Stadtflughafen Mailand"),
    ("LIME", "BGY", "Flughafen Bergamo Orio al Serio", 45.67, 9.70, "Norditalien"),
    ("LIPE", "BLQ", "Flughafen Bologna", 44.54, 11.29, "Emilia-Romagna Italien"),
    ("LIRN", "NAP", "Flughafen Neapel Capodichino", 40.89, 14.29, "Sueditalien"),
    ("LICC", "CTA", "Flughafen Catania Fontanarossa", 37.47, 15.07, "Sizilien Italien"),
    ("LEPA", "PMI", "Flughafen Palma de Mallorca", 39.55, 2.74, "Balearen Spanien"),
    ("LEMG", "AGP", "Flughafen Malaga Costa del Sol", 36.67, -4.49, "Andalusien Spanien"),
    ("GCLP", "LPA", "Flughafen Gran Canaria", 27.93, -15.39, "Kanarische Inseln"),
    ("LPPR", "OPO", "Flughafen Porto", 41.24, -8.68, "Nordportugal"),
    ("LGTS", "SKG", "Flughafen Thessaloniki", 40.52, 22.97, "Nordgriechenland"),
    ("LGIR", "HER", "Flughafen Heraklion", 35.34, 25.18, "Kreta Griechenland"),
    ("LROP", "OTP", "Flughafen Bukarest Henri Coanda", 44.57, 26.10, "Rumaenien"),
    ("LBSF", "SOF", "Flughafen Sofia", 42.70, 23.41, "Bulgarien"),
    ("LDZA", "ZAG", "Flughafen Zagreb", 45.74, 16.07, "Kroatien"),
    ("LJLJ", "LJU", "Flughafen Ljubljana", 46.22, 14.46, "Slowenien"),
    ("LZIB", "BTS", "Flughafen Bratislava", 48.17, 17.21, "Slowakei"),
    ("EPKK", "KRK", "Flughafen Krakau", 50.08, 19.78, "Suedpolen"),
    ("EPGD", "GDN", "Flughafen Danzig", 54.38, 18.47, "Ostseekueste Polen"),
    ("BIKF", "KEF", "Flughafen Reykjavik Keflavik", 63.99, -22.61, "Island Nordatlantik"),
    ("LLBG", "TLV", "Flughafen Tel Aviv Ben Gurion", 32.01, 34.89, "Israel"),
    ("HECA", "CAI", "Flughafen Kairo International", 30.12, 31.41, "Aegypten"),
    ("FAOR", "JNB", "Flughafen Johannesburg", -26.14, 28.25, "Suedafrika"),
    ("VIDP", "DEL", "Flughafen Neu-Delhi", 28.56, 77.10, "Indien"),
    ("VTBS", "BKK", "Flughafen Bangkok Suvarnabhumi", 13.69, 100.75, "Thailand"),
    ("VHHH", "HKG", "Flughafen Hongkong International", 22.31, 113.91, "China"),
    ("ZBAA", "PEK", "Flughafen Peking Capital", 40.08, 116.58, "China"),
    ("RKSI", "ICN", "Flughafen Seoul Incheon", 37.46, 126.44, "Suedkorea"),
    ("RJAA", "NRT", "Flughafen Tokio Narita", 35.76, 140.39, "Japan"),
    ("YSSY", "SYD", "Flughafen Sydney", -33.95, 151.18, "Australien"),
    ("CYYZ", "YYZ", "Flughafen Toronto Pearson", 43.68, -79.63, "Kanada"),
    ("KORD", "ORD", "Flughafen Chicago O Hare", 41.98, -87.90, "USA Midwest"),
    ("KATL", "ATL", "Flughafen Atlanta", 33.64, -84.43, "USA Suedosten"),
    ("KSFO", "SFO", "Flughafen San Francisco", 37.62, -122.38, "USA Kalifornien"),
    ("KMIA", "MIA", "Flughafen Miami International", 25.79, -80.29, "USA Florida"),
    ("SBGR", "GRU", "Flughafen Sao Paulo Guarulhos", -23.43, -46.47, "Brasilien")
]

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for icao, iata, name, lat, lon, rwy in AIRPORTS:
        km, brg = dist_brg(lat, lon)
        q = f"Wo liegt der Flughafen {icao} ({name})?"
        a = f"Flughafen {icao} (IATA {iata}): {name}, {rwy}, liegt {km} km auf Kompasspeilung {brg} Grad von Julbach/Haiming."
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Teil 1 fertig: +{add} Flughaefen gespeichert!")
