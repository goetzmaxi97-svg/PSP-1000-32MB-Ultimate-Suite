import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V6_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v6_de.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

SPEZIAL_V6 = [
    ("Was ist eine Zener Diode und wofuer nutzt man sie?", "Eine Zener-Diode wird in Sperrrichtung betrieben und haelt ab ihrer Durchbruchspannung die Spannung konstant, weshalb sie oft zur Spannungsbegrenzung dient."),
    ("Wie funktioniert ein Optokoppler in der Elektronik?", "Ein Optokoppler uebertraegt Signale ueber eine kleine Leuchtdiode und einen Fototransistor per Licht und trennt dadurch zwei Stromkreise galvanisch voneinander."),
    ("Was bedeutet galvanische Trennung bei Messgeraeten?", "Galvanische Trennung bedeutet, dass zwischen zwei Stromkreisen keine elektrisch leitende Verbindung besteht, was Masseschleifen verhindert und Geraete sowie Anwender schuetzt."),
    ("Wozu dient ein Shunt Widerstand bei der Strommessung?", "Ein sehr niederohmiger Messwiderstand wird in Reihe geschaltet und wandelt den fliessenden Strom in einen kleinen proportionalen Spannungsabfall um."),
    ("Was ist der Unterschied zwischen MOSFET und Bipolartransistor?", "Ein Bipolartransistor wird ueber einen Basisstrom gesteuert, waehrend ein MOSFET nahezu leistungslos ueber eine elektrische Spannung am Gate geschaltet wird."),
    ("Wie funktioniert ein Quarzoszillator auf einer Platine?", "Ein geschliffener Schwingquarz nutzt den piezoelektrischen Effekt und erzeugt ein extrem stabiles Taktsignal fuer Prozessoren und Funkempfaenger."),
    ("Was bedeutet das Rauschmass Noise Figure bei einem SDR Empfaenger?", "Das Rauschmass gibt in Dezibel an, wie stark ein Verstaerker oder Empfaenger das Signal-Rausch-Verhaeltnis durch eigenes Eigenrauschen verschlechtert."),
    ("Was ist ein Balun bei einer Dipolantenne?", "Ein Balun verbindet ein unsymmetrisches Koaxialkabel sauber mit einer symmetrischen Antenne und verhindert stoerende Mantelwellen auf dem Kabelschirm."),
    ("Welche Aufgabe hat ein Mischer im Ueberlagerungsempfaenger?", "Ein Mischer multipliziert das empfangene Hochfrequenzsignal mit einem lokalen Oszillator und setzt es auf eine leichter filterbare Zwischenfrequenz um."),
    ("Was bedeutet AGC automatische Verstaerkungsregelung im Funk?", "Die automatische Verstaerkungsregelung passt die Empfindlichkeit des Empfaengers laufend an, damit starke Ortssender nicht uebersteuern und schwache Stationen gut hoerbar bleiben."),
    ("Wie berechnet man den Energieverbrauch in Kilowattstunden?", "Man multipliziert die elektrische Leistung in Kilowatt mit der Betriebsdauer in Stunden und erhaelt die verbrauchte elektrische Energie in Kilowattstunden."),
    ("Warum wird Hochspannung fuer lange Stromleitungen verwendet?", "Bei hoher Spannung sinkt fuer dieselbe uebertragene Leistung die Stromstaerke, wodurch die Waermeverluste in den Leitungen quadratisch abnehmen."),
    ("Was macht der System Control Chip Syscon in der Sony PSP?", "Der Syscon-Mikrocontroller ueberwacht Tasten, Einschalter, Display-Helligkeit sowie Akkuspannung, Ladestrom und Zelltemperatur selbst im Standby-Betrieb."),
    ("Warum braucht man fuer eigene Homebrew Programme auf der PSP eine Custom Firmware?", "Die originale Sony-Firmware prueft digitale Signaturen, waehrend eine Custom Firmware wie ARK-5 unsignierte Programme sowie volle dreihundertdreiunddreissig Megahertz freischaltet."),
    ("Wie funktioniert die Hardware Dekodierung von MP3 auf der PSP?", "Der eingebaute Media-Engine-Prozessor uebernimmt die Audiodekodierung direkt in Hardware, wodurch die PSP beim Musikhoeren besonders wenig Akku verbraucht."),
    ("Welche Staedte bilden das bayerische Chemiedreieck rund um Haiming?", "Rund um Haiming und den Inn-Salzach-Raum liegen Burghausen, Burgkirchen an der Alz, Toeging, Waldkraiburg und Trostberg als wichtige Industriestandorte."),
    ("Wo muendet die Alz in den Inn?", "Die aus dem Chiemsee abfliessende Alz stroemt durch Altenmarkt und Trostberg und muendet bei Marktl und Stammham nur wenige Kilometer westlich von Haiming in den Inn."),
    ("Wie hoch liegt der Kapellplatz in Altoetting?", "Die Kreisstadt Altoetting liegt auf rund vierhundertdrei Metern Hoehe in der Schotterebene zwischen Inn und Alz."),
    ("Warum entsteht bei einem Gewitter ein elektromagnetischer Impuls?", "Die gewaltige elektrische Entladung eines Blitzes wirkt wie eine riesige Sendeantenne und strahlt starke Radiowellen im Lang- und Mittelwellenbereich ab."),
    ("Was ist der Unterschied zwischen Verdampfen und Verdunsten?", "Verdampfen geschieht beim Erreichen der Siedetemperatur in der gesamten Fluessigkeit, waehrend Verdunsten schon bei niedrigen Temperaturen langsam an der Oberflaeche stattfindet."),
    ("Warum hat Eis auf einem See eine isolierende Wirkung fuer Fische?", "Da Wasser bei vier Grad Celsius seine hoechste Dichte besitzt, sinkt es auf den Seegrund, waehrend die obere Eisschicht das Tiefenwasser vor weiterem Auskuehlen schuetzt."),
    ("Was bedeutet Latenz in einem Computernetzwerk?", "Die Latenz bezeichnet die Verzoegerungszeit in Millisekunden, die ein Datenpaket vom Sender bis zum Empfaenger und wieder zurueck benoetigt."),
    ("Worin unterscheiden sich TCP und UDP bei Netzwerkverbindungen?", "TCP prueft jedes Datenpaket auf Vollstaendigkeit und richtige Reihenfolge, waehrend UDP Pakete ohne Bestaetigung besonders schnell fuer Live-Streams sendet."),
    ("Was ist ein Checksummen Verfahren wie CRC32 oder SHA256?", "Eine Pruefsumme berechnet aus einer Datei einen eindeutigen Fingerabdruck, mit dem sofort erkannt wird, ob Daten bei der Uebertragung beschaedigt wurden.")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V6_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V6:
        f.write(json.dumps({"messages": [{"role": "system", "content": SYS}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

def make_keys(q, a):
    raw = norm_de(f"{q} {q} {a[:75]}")
    out = []
    for w in re.findall(r"[a-z0-9]+", raw):
        if len(w) >= 3 and w not in STOPWORDS:
            w = SYNONYMS.get(w, w)
            if w not in out: out.append(w)
    return " ".join(out)[:63]

merged, seen_k = [], set()
for fn in ["psp_spezial_v6_de.jsonl", "psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Schritt 1B (v6) fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
