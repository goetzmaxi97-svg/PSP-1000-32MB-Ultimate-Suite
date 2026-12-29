import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V5_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v5_de.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

SPEZIAL_V5 = [
    ("Wie funktioniert die Infrarot Fernbedienung in der PSP-1000?", "Die PSP-1000 sendet ueber ihre obere IrDA-Diode modulierte Infrarotimpulse auf rund achtunddreissig Kilohertz aus und kann damit Fernseher und HiFi-Geraete steuern."),
    ("Was macht der Media Engine Co Prozessor in der PSP?", "Der zweite Hauptprozessor der PSP uebernimmt die Hardware-Dekodierung von MP3-, ATRAC3- und H264-Videos, sodass der Hauptprozessor fuer Spiele und Anwendungen frei bleibt."),
    ("Warum braucht man fuer den Memory Stick Pro Duo Adapter eine FAT32 Formatierung?", "Die originale Systemsoftware der PSP erkennt Speicherkarten nur mit einem sauberen Master Boot Record und FAT32-Dateisystem, sofern kein exFAT-Treiber wie DratiniFS geladen ist."),
    ("Wie ueberprueft man den Zustand der CMOS Stuetzbatterie in der PSP-1000?", "Wenn die PSP nach jedem Herausnehmen des Hauptakkus sofort wieder nach Datum und Uhrzeit fragt, ist der kleine interne Goldcap-Speicherkondensator auf der Hauptplatine erschoepft."),
    ("Wozu dient der goldene Kopfhoerer Fernbedienungsanschluss neben der Klinkenbuchse?", "Ueber die serielle sechs-polige Schnittstelle neben dem Kopfhoererausgang kommuniziert die PSP mit Kabelfernbedienungen sowie mit dem Headset-Mikrofon."),
    ("Was ist der Unterschied zwischen einseitiger und doppelseitiger Leiterplatte?", "Eine einseitige Platine traegt Kupferbahnen nur auf der Unterseite, waehrend eine doppelseitige Leiterplatte beide Seiten nutzt und durch metallisierte Bohrungen verbindet."),
    ("Wofuer verwendet man eine Freilaufdiode parallel zu einer Relaisspule?", "Beim Abschalten einer Spule entsteht eine hohe Induktionsspannung, die durch die Freilaufdiode sicher abgebaut wird und den Schalttransistor vor Zerstoerung schuetzt."),
    ("Was bedeutet der Begriff Impedanz bei Lautsprechern und Antennen?", "Die Impedanz ist der frequenzabhaengige Wechselstromwiderstand in Ohm, der bei Lautsprechern meist vier oder acht Ohm und bei Funkantennen fuenfzig Ohm betraegt."),
    ("Wie unterscheidet sich ein Schrittmotor von einem normalen Gleichstrommotor?", "Ein Schrittmotor dreht sich durch gezielte Stromimpulse in exakten Winkelschritten und haelt seine Position ohne zusaetzlichen Sensor sehr genau fest."),
    ("Was leistet ein Logikanalysator im Vergleich zum Oszilloskop?", "Ein Logikanalysator zeichnet viele digitale Leitungen gleichzeitig als Nullen und Einsen auf und dekodiert Protokolle wie I2C, SPI oder UART direkt im Klartext."),
    ("Auf welcher Frequenz arbeiten europaeische Auto Funkschluessel und Wetterstationen?", "Viele drahtlose Wettersensoren, Garagentore und Funkschluessel senden im lizenzfreien ISM-Band auf vierhundertdreiunddreissig Komma neun zwei Megahertz."),
    ("Was bedeutet squelch bei einem Funkempfaenger?", "Die Rauschsperre unterdrueckt das laute Hintergrundrauschen bei freiem Kanal und oeffnet den Lautsprecher erst dann, wenn ein echtes Funksignal empfangen wird."),
    ("Wie funktioniert die Dopplerverschiebung bei Satelliten und Flugzeugen?", "Bewegt sich ein Sender auf den Empfaenger zu, erscheint seine Funkfrequenz leicht erhoeht, und entfernt er sich wieder, sinkt die empfangene Frequenz etwas ab."),
    ("Was ist ein Dipol in der Antennentechnik?", "Ein Dipol ist eine symmetrische Antenne aus zwei gleich langen Leiterhaelften, deren Gesamtlaenge meist der halben Wellenlaenge der gewuenschten Funkfrequenz entspricht."),
    ("Welche Aufgabe hat ein Bandpassfilter vor einem Empfaenger?", "Ein Bandpassfilter laesst nur das gewuenschte Frequenzband passieren und blockiert starke Nachbarsender, damit der Empfaenger nicht uebersteuert."),
    ("Welche Stadt liegt direkt gegenueber von Simbach am Inn?", "Auf der bayerischen Seite des Inns liegt Simbach am Inn und direkt gegenueber auf der oesterreichischen Seite befindet sich die Stadt Braunau am Inn."),
    ("Wo liegt das Kloster Raitenhaslach bei Burghausen?", "Das ehemalige Zisterzienserkloster Raitenhaslach liegt idyllisch oberhalb der Salzach wenige Kilometer suedlich der Altstadt von Burghausen."),
    ("Welche Autobahn verbindet Muenchen ueber Altoetting mit dem Raum Passau?", "Die Bundesautobahn A94 fuehrt von Muenchen ueber Muehldorf und Altoetting in Richtung Simbach und weiter zum Anschluss an das niederbayerische Autobahnnetz."),
    ("Wie entsteht Nebel ueber Fluessen wie Inn und Salzach im Herbst?", "Wenn kuehle Nachtluft ueber das noch relativ warme Flusswasser stroemt, kondensiert die aufsteigende Feuchtigkeit zu dichtem Verdunstungsnebel."),
    ("Warum bleibt ein Flugzeug trotz seines hohen Gewichts in der Luft?", "Durch die gewoelbte Tragflaechenform und die Vorwaertsgeschwindigkeit stroemt die Luft oben schneller als unten, wodurch ein dynamischer Auftrieb nach oben entsteht."),
    ("Was bedeutet Mach eins in der Luftfahrt?", "Mach eins entspricht genau der lokalen Schallgeschwindigkeit, die auf Meereshoehe bei zwanzig Grad Celsius rund eintausendzweihundertvierunddreissig Kilometer pro Stunde betraegt."),
    ("Warum leuchtet Polarlicht in verschiedenen Farben wie Gruen und Rot?", "Energiereiche Teilchen des Sonnenwinds regen in der oberen Erdatmosphaere Sauerstoff- und Stickstoffatome zum Leuchten in gruenem und rotem Licht an."),
    ("Was ist der Unterschied zwischen einem Kometen und einem Asteroiden?", "Asteroiden bestehen vorwiegend aus Gestein und Metall, waehrend Kometen viel Eis und Staub enthalten und in Sonnennaehe einen leuchtenden Schweif entwickeln."),
    ("Wie viel wiegt ein Kubikmeter reines Wasser?", "Ein Kubikmeter reines Wasser entspricht eintausend Litern und hat bei vier Grad Celsius eine Masse von genau eintausend Kilogramm."),
    ("Warum dehnt sich Wasser beim Gefrieren aus?", "Beim Erstarren ordnen sich die Wassermolekuele in einer offenen sechseckigen Kristallstruktur an, die rund neun Prozent mehr Raum einnimmt als fluessiges Wasser."),
    ("Was ist der Unterschied zwischen Arbeitsspeicher RAM und Festplatte oder SSD?", "Der Arbeitsspeicher haelt laufende Programme extrem schnell bereit und leert sich beim Ausschalten, waehrend SSD und Speicherkarte Daten dauerhaft sichern."),
    ("Wofuer steht die Abkuerzung BIOS oder UEFI beim Computerstart?", "Das System startet zuerst die grundlegende Firmware auf der Hauptplatine, welche alle Hardwarekomponenten prueft und anschliessend das Betriebssystem laedt."),
    ("Wie schuetzt man seine Daten am besten vor ploetzlichem Verlust?", "Nach der Drei-Zwei-Eins-Regel haelt man drei Kopien auf zwei verschiedenen Datentraegern und bewahrt mindestens eine Sicherung getrennt vom Hauptgeraet auf."),
    ("Was bedeutet Open Source bei Software wie der PSP Ultimate Suite?", "Open Source bedeutet, dass der gesamte Quellcode offen einsehbar ist, frei geprueft, verbessert und an eigene Hardwarewuensche angepasst werden kann."),
    ("Kannst du mir helfen wenn ich unterwegs keine Internetverbindung habe?", "Ja, genau dafuer wurde ich entwickelt. Meine komplette Wissensdatenbank, der Rechner und beide deutschen Stimmen funktionieren zu hundert Prozent offline auf deiner PSP.")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V5_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V5:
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
for fn in ["psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Schritt 1A (v5) fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V5_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V5:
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
for fn in ["psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Schritt 1A (v5) fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
