import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V4_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v4_de.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

SPEZIAL_V4 = [
    ("Wie erkennt man einen defekten Elektrolytkondensator?", "Ein defekter Elektrolytkondensator zeigt oft einen aufgewoelbten Deckel, ausgetretenes Elektrolyt oder eine stark gesunkene Kapazitaet mit hohem Innenwiderstand."),
    ("Was macht ein Oszilloskop Trigger genau?", "Der Trigger stabilisiert ein periodisches Signal auf dem Bildschirm, indem jede Aufzeichnung exakt beim Durchlaufen einer eingestellten Spannungsschwelle startet."),
    ("Was ist der Unterschied zwischen AC und DC Kopplung am Oszilloskop?", "Die Gleichspannungskopplung zeigt das gesamte Signal samt Gleichanteil an, waehrend die Wechselspannungskopplung den Gleichanteil ueber einen Kondensator herausfiltert."),
    ("Wie berechnet man die Kapazitaet bei parallel geschalteten Kondensatoren?", "Bei einer Parallelschaltung addieren sich die einzelnen Kapazitaeten direkt zur Gesamtkapazitaet, waehrend die Spannungsfestigkeit durch den kleinsten Wert begrenzt bleibt."),
    ("Wozu dient ein Ferritkern um ein USB oder Antennenkabel?", "Ein Ferritkern daempft hochfrequente Mantelwellen und elektromagnetische Stoerungen auf dem Kabel, ohne das eigentliche Nutzsignal zu beeintraechtigen."),
    ("Was bedeutet das Nyquist Shannon Abtasttheorem?", "Um ein Signal fehlerfrei digital aufzuzeichnen, muss die Abtastrate mindestens doppelt so hoch sein wie die hoechste im Signal vorkommende Frequenz."),
    ("Welche Aufgabe hat der Tiefpassfilter vor einem Analog Digital Wandler?", "Ein Anti-Aliasing-Tiefpassfilter schneidet Frequenzen oberhalb der halben Abtastrate ab, damit keine falschen Spiegelfrequenzen im digitalen Signal entstehen."),
    ("Wie funktioniert ein Hall Sensor?", "Ein Hall-Sensor misst mithilfe des Hall-Effekts die Staerke eines Magnetfeldes beruehrungslos und wird haeufig zur Drehzahl- und Positionsmessung eingesetzt."),
    ("Was ist der Unterschied zwischen Lithium Ionen und Lithium Polymer Akkus?", "Beide nutzen dieselbe Zellchemie mit rund drei Komma sechs Volt Nennspannung, jedoch steckt ein Lithium-Polymer-Akku in einer flexiblen Folientasche statt in einem festen Metallbecher."),
    ("Warum sollte man Lithium Akkus nicht tiefentladen?", "Sinkt die Zellspannung dauerhaft unter etwa zwei Komma fuenf Volt, zersetzt sich die innere Struktur des Akkus und es droht ein dauerhafter Kapazitaetsverlust oder Kurzschluss."),
    ("Was macht die PSP-1000 wenn man sie ohne Akku nur am Netzteil betreibt?", "Die Sony PSP-1000 startet problemlos direkt ueber das fuenf Volt Netzteil ganz ohne eingelegten Akku, was ideal fuer stationaere Tests und Benchmarks ist."),
    ("Wozu dient eine Pandora Batterie bei der PSP-1000?", "Eine Pandora-Batterie versetzt die PSP-1000 ueber den Service-Modus in den Direktstart vom Memory Stick, um selbst beschaedigte Systemsoftware wiederherzustellen."),
    ("Warum funktionieren Pandora Batterien nur bei der PSP-1000 und fruehen PSP-2000?", "Ab spaeteren Mainboards der PSP-2000 sowie bei der PSP-3000 hat Sony das Auslesen der Batterie-Seriennummer im Hardware-Bootloader deaktiviert."),
    ("Welche Besonderheit hat das LCD Display der PSP-1000?", "Das scharfe Sharp-TFT-Display der PSP-1000 bietet satte Farben und eine gute Blickwinkelstabilitaet, neigt aber bei schnellen Bewegungen zu leichtem Nachziehen."),
    ("Wie schont man den UMD Laser der PlayStation Portable?", "Wenn man eigene Spiele als Sicherheitskopie direkt vom schnellen Memory Stick startet, wird das mechanische UMD-Laufwerk geschont und die Ladezeiten verkuerzen sich deutlich."),
    ("Wo liegt das Naturschutzgebiet Untere Salzach?", "Das Naturschutzgebiet Untere Salzach erstreckt sich entlang der Salzach zwischen Burghausen und der Muendung in den Inn bei Haiming und schuetzt seltene Auenvoegel und Kiesbaenke."),
    ("Welche Stadt liegt gegenueber von Burghausen auf der oesterreichischen Seite?", "Direkt gegenueber von Burghausen auf dem oesterreichischen Ufer der Salzach liegt die Gemeinde Hochburg-Ach in Oberoesterreich."),
    ("Durch welche drei Laender fliesst der Inn?", "Der Inn entspringt in der Schweiz, fliesst danach durch Oesterreich und Bayern und muendet schliesslich in Passau in die Donau."),
    ("Was ist das Besondere am Dreiflusseeck in Passau?", "In Passau treffen die aus dem Schwarzwald kommende Donau, der gruenliche Alpenfluss Inn und die dunkle Ilz aus dem Bayerischen Wald zusammen."),
    ("Wie entsteht Föhnwind an den Nordalpen?", "Feuchte Luft steigt an der Alpensuedseite auf, kuehlt ab und regnet sich aus, bevor sie auf der Nordseite als trockener, auffallend warmer Fallwind herabstroemt."),
    ("Warum funkeln Sterne am Nachthimmel waehrend Planeten ruhig leuchten?", "Sterne sind so weit entfernt, dass sie als winzige Lichtpunkte erscheinen und durch Luftturbulenzen flackern, waehrend Planeten als kleine Scheibchen ruhiger leuchten."),
    ("Was ist ein Lichtjahr genau?", "Ein Lichtjahr ist kein Zeitmass, sondern die Strecke, die das Licht im Vakuum in einem Jahr zuruecklegt, naemlich rund neun Komma vier sechs Billionen Kilometer."),
    ("Warum hat ein Jahr alle vier Jahre einen Schalttag?", "Die Erde benoetigt fuer einen Umlauf um die Sonne rund dreihundertfuenfundsechzig Komma zwei vier Tage, was durch den neunundzwanzigsten Februar ausgeglichen wird."),
    ("Wie funktioniert ein GPS Satellitenempfaenger?", "Ein GPS-Empfaenger misst die Laufzeit der Funksignale von mindestens vier Satelliten und berechnet daraus auf wenige Meter genau seine Position auf der Erde."),
    ("Was ist der Unterschied zwischen Wetter und Klima?", "Wetter beschreibt den aktuellen Zustand der Atmosphaere an einem Ort ueber Stunden oder Tage, waehrend Klima den durchschnittlichen Verlauf ueber mindestens dreissig Jahre bezeichnet."),
    ("Warum gefriert Salzwasser erst bei tieferen Temperaturen als Suesswasser?", "Geloeste Salzteilchen stoeren die Bildung eines regelmaessigen Kristallgitters, sodass Meerwasser erst bei etwa minus zwei Grad Celsius zu Eis wird."),
    ("Wie schnell breitet sich Schall in Wasser im Vergleich zur Luft aus?", "In Wasser breitet sich Schall mit rund eintausendvierhundertachtzig Metern pro Sekunde mehr als viermal so schnell aus wie in der Luft."),
    ("Was bedeutet der pH Wert einer Fluessigkeit?", "Der pH-Wert gibt auf einer Skala von null bis vierzehn an, ob eine waessrige Loesung sauer, neutral bei sieben oder basisch reagiert."),
    ("Welche Aufgabe hat ein Katalysator bei einer chemischen Reaktion?", "Ein Katalysator senkt die benoetigte Aktivierungsenergie und beschleunigt eine chemische Reaktion, ohne dabei selbst verbraucht zu werden."),
    ("Wie merkst du dir neue Informationen wenn ich dir etwas beibringe?", "Wenn du mir eine Nachricht mit merke Doppelpunkt, deiner Frage, einem Gleichheitszeichen und der Antwort schreibst, speichere ich dieses Wissen dauerhaft auf deiner Speicherkarte.")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V4_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V4:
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
for fn in ["psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Schritt 1A (v4) fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
