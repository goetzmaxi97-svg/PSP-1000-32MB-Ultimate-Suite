import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V7_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v7_de.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

SPEZIAL_V7 = [
    ("Wie funktioniert der GeTurboDriver auf der PSP-1001?", "Der GeTurboDriver optimiert die Befehlswarteschlangen des Grafikchips und verkuerzt Wartezeiten zwischen zwei Einzelbildern, wodurch komplexe 3D-Szenen fluessiger laufen."),
    ("Was bewirkt das Plugin MsTurboDriver beim Laden von der SD Karte?", "MsTurboDriver vergroessert den Lesepuffer des Memory-Stick-Controllers und buendelt kleine Dateizugriffe, sodass Spiele und Kartendaten spuerbar schneller laden."),
    ("Wozu dient das Plugin pspfatsave auf der PlayStation Portable?", "pspfatsave sichert geaenderte Speicherstaende sofort sauber im Dateisystem ab und schuetzt das FAT32-Verzeichnis vor Fehlern beim schnellen Ausschalten."),
    ("Wie nutzt man das App Switcher Plugin mit der Tastenkombination?", "Durch gleichzeitiges Druecken von linker Schultertaste, rechter Schultertaste und Note-Taste oeffnet sich das Schnellmenue zum direkten Wechseln zwischen laufenden Anwendungen."),
    ("Was macht der ColorLedPulse Treiber an den LEDs der PSP?", "ColorLedPulse steuert die grüne Power-LED sowie die orangene Memory-Stick-Anzeige dynamisch passend zur Prozessorlast und zum Akkustand."),
    ("Warum verwendet die PSP-1000 ein 16 zu 9 Breitbildformat?", "Das vierhundertachtzig mal zweihundertzweiundsiebzig Pixel grosse Breitbilddisplay entspricht exakt dem Kinoformat sechzehn zu neun und eignet sich ideal fuer Filme und Panoramabilder."),
    ("Was ist der Unterschied zwischen Abtastrate und Bittiefe bei digitalem Audio?", "Die Abtastrate gibt an wie oft pro Sekunde gemessen wird, etwa vierundvierzigtausendeinhundert Hertz, waehrend die Bittiefe wie sechzehn Bit die Lautstaerkeabstufungen festlegt."),
    ("Warum klingt eine Abtastrate von 44100 Hertz deutlich klarer als 22050 Hertz?", "Nach dem Abtasttheorem uebertraegt vierundvierzigtausendeinhundert Hertz Toene bis ueber zwanzig Kilohertz und erhaelt dadurch alle feinen Zischlaute und Obertöne der menschlichen Stimme."),
    ("Was bewirkt ein Equalizer bei Musik und Sprachausgabe?", "Ein Equalizer hebt oder senkt gezielt bestimmte Frequenzbereiche wie tiefe Baesse, Mitten fuer klare Stimmen oder brillante Hoehen an."),
    ("Was ist Klirrfaktor bei einem Audioverstaerker?", "Der Klirrfaktor beschreibt in Prozent, wie stark ein Verstaerker durch nichtlineare Verzerrungen unerwuenschte Obertöne zum Originalsignal hinzufuegt."),
    ("Wie funktioniert ein Piezo Summer?", "Ein Piezo-Element verformt sich beim Anlegen einer Wechselspannung mechanisch und erzeugt dadurch einen klaren Ton bei sehr geringem Stromverbrauch."),
    ("Was ist der Unterschied zwischen Drehmoment und Leistung bei einem Motor?", "Das Drehmoment beschreibt die Drehkraft an der Welle in Newtonmetern, waehrend die mechanische Leistung das Produkt aus Drehmoment und Drehzahl in Watt darstellt."),
    ("Warum verwendet man bei Getrieben oft schraegverzahnte Zahnraeder?", "Schraegverzahnte Zahnraeder greifen sanfter ineinander als gerade Verzahnungen, laufen dadurch deutlich leiser und koennen hoehere Kraefte uebertragen."),
    ("Was besagt das Archimedische Prinzip ueber den Auftrieb?", "Ein in eine Fluessigkeit eingetauchter Koerper erfaehrt eine Auftriebskraft nach oben, die genau der Gewichtskraft der von ihm verdraengten Fluessigkeitsmenge entspricht."),
    ("Warum steigt ein Heissluftballon in den Himmel auf?", "Die erwaermte Luft im Inneren der Ballonhuelle dehnt sich aus, hat eine geringere Dichte als die kuehle Umgebungsluft und erzeugt dadurch Auftrieb."),
    ("Welche Staedte liegen entlang der Salzach zwischen Salzburg und Haiming?", "Von Salzburg aus fliesst die Salzach vorbei an Laufen, Oberndorf, Tittmoning und Burghausen bis zu ihrer Muendung in den Inn bei Haiming."),
    ("Was ist das Besondere an der Altstadt von Tittmoning an der Salzach?", "Tittmoning liegt auf dem bayerischen Salzachufer suedlich von Burghausen und besitzt einen weitlaeufigen historischen Stadtplatz sowie eine mittelalterliche Burg."),
    ("Welche Rolle spielte die Salzschifffahrt auf Salzach und Inn frueher?", "Ueber Jahrhunderte hinweg wurde das weisse Salz aus Hallein und Reichenhall auf flachen Holzschiffen ueber Salzach und Inn nach Passau und weiter transportiert."),
    ("Warum sind Edelgase wie Helium, Neon und Argon chemisch so reaktionstraege?", "Edelgase besitzen eine vollstaendig besetzte aeussere Elektronenschale und gehen deshalb unter normalen Bedingungen kaum chemische Verbindungen ein."),
    ("Was passiert beim Rosten von Eisen?", "Eisen reagiert bei Anwesenheit von Wasser mit dem Sauerstoff der Luft zu braunem Eisenoxid, wodurch das Metall langsam zerfressen wird."),
    ("Wie unterscheidet sich ein Algorithmus von einer Heuristik?", "Ein Algorithmus liefert nach festen Schritten garantiert das exakte Ergebnis, waehrend eine Heuristik eine schnelle Naeherungsloesung fuer sehr komplexe Probleme findet."),
    ("Was ist ein Ringpuffer in der Systemprogrammierung?", "Ein Ringpuffer ist ein Speicherbereich fester Groesse, bei dem neue Daten nach dem Erreichen des Endes wieder am Anfang einsortiert werden, ideal fuer Audio- und Sensorstroeme."),
    ("Warum nutzt man Festkomma Arithmetik oder die VFPU auf der PSP?", "Die Hardware-Vektoreinheit der PSP berechnet Gleitkommavektoren extrem schnell parallel, waehrend Festkomma-Ganzzahlen auf einfachen Prozessoren ohne Rechenwerk Zeit sparen."),
    ("Kannst du mir einen kurzen Tipp geben wie wir gemeinsam noch besser werden?", "Stelle mir gerne gezielte Fachfragen oder speichere eigene Fakten mit merke Doppelpunkt ab. So waechst unsere Offline-Wissensbank genau nach deinen Wuenschen weiter.")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V7_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V7:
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
for fn in ["psp_spezial_v7_de.jsonl", "psp_spezial_v6_de.jsonl", "psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Schritt 1B (v7) fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
