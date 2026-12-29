import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V3_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v3_de.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

SPEZIAL_V3 = [
    ("Wie starte ich das Recovery Menue auf der PSP-1001?", "Schalte die PSP vollstaendig aus, halte die rechte Schultertaste R gedrueckt und schiebe den Power-Schalter nach oben, bis das Recovery-Menue erscheint."),
    ("Was macht der Tastkopf Teiler 1x und 10x am Oszilloskop?", "In der Stellung zehn zu eins teilt der Tastkopf die Eingangsspannung durch zehn, vergroessert den Messbereich und belastet die Schaltung deutlich weniger."),
    ("Was ist ein Pull Up Widerstand an einem Mikrocontroller?", "Ein Pull-Up-Widerstand zieht einen offenen digitalen Eingang definiert auf die Versorgungsspannung, damit kein zufaelliges Rauschen geschaltet wird."),
    ("Worin unterscheiden sich Keramikkondensator und Elektrolytkondensator?", "Keramikkondensatoren sind ungepolt und ideal fuer hohe Frequenzen, waehrend Elektrolytkondensatoren gepolt sind und grosse Kapazitaeten zur Spannungs-Glaettung bieten."),
    ("Was bedeutet PWM Pulsweitenmodulation genau?", "Bei der Pulsweitenmodulation wird eine Gleichspannung schnell ein- und ausgeschaltet, sodass ueber das Verhaeltnis von Einschaltzeit zu Periodendauer die Leistung stufenlos gesteuert wird."),
    ("Wie unterscheiden sich UART, I2C und SPI?", "UART arbeitet asynchron mit zwei Datenleitungen, I2C nutzt zwei Leitungen mit Adressen fuer viele Sensoren und SPI uebertraegt Daten mit vier Leitungen besonders schnell."),
    ("Was bewirkt ein rauscharmer Vorverstaerker LNA am SDR?", "Ein rauscharmer Vorverstaerker hebt schwache Antennensignale direkt an der Antenne an, bevor Daempfungsverluste im Koaxialkabel das Signal verschlechtern."),
    ("Auf welcher Frequenz senden Wetterballons Radiosonden?", "Wetterballons senden ihre Messdaten zu Temperatur, Luftdruck und Wind meistens im Frequenzbereich zwischen vierhundert und vierhundertsechs Megahertz."),
    ("Was ist PMR446 Funk?", "PMR446 ist ein anmeldefreier Nahbereichsfunk im UHF-Band um vierhundertsechsundvierzig Megahertz mit maximal fuenfhundert Milliwatt Sendeleistung."),
    ("Welche Frequenzen nutzt das 2-Meter und 70-Zentimeter Amateurfunkband?", "In Europa liegt das Zwei-Meter-Band zwischen einhundertvierundvierzig und einhundertsechsundvierzig Megahertz und das Siebzig-Zentimeter-Band zwischen vierhundertdreissig und vierhundertvierzig Megahertz."),
    ("Wie berechnet man die elektrische Leistung in Watt?", "Die elektrische Leistung P in Watt ergibt sich aus der Multiplikation von elektrischer Spannung U in Volt und Stromstaerke I in Ampere."),
    ("Warum braucht man beim Loeten von Mikrochips ESD Schutz?", "Elektrostatische Entladungen koennen unsichtbar feine Isolierschichten in integrierten Schaltkreisen durchschlagen und Bauteile dauerhaft beschaedigen."),
    ("Was ist der Unterschied zwischen Sleep Modus und komplettem Ausschalten der PSP?", "Kurzes Antippen des Power-Schalters versetzt die PSP in den stromsparenden Standby-Modus im Arbeitsspeicher, waehrend fuenf Sekunden Halten das System vollstaendig herunterfaehrt."),
    ("Wie nutzt man die USB Streaming Bridge auf der PSP?", "Man verbindet die PSP per Mini-USB-Kabel mit dem Windows-Rechner und startet die USB-Streaming-Anwendung, um Live-Bilddaten direkt auf das PSP-Display zu uebertragen."),
    ("Welche Berge sind die hoechsten in Deutschland und den Berchtesgadener Alpen?", "Die Zugspitze ist mit zweitausendneunhundertzweiundsechzig Metern der hoechste Berg Deutschlands, und der Watzmann erreicht in den Berchtesgadener Alpen zweitausendsiebenhundertdreizehn Meter."),
    ("Wie gross ist der Chiemsee in Oberbayern?", "Der Chiemsee ist mit rund achtzig Quadratkilometern Flaeche der groesste See in Bayern und wird deshalb oft das Bayerische Meer genannt."),
    ("Welche Wallfahrtsstadt liegt nahe Haiming im Landkreis Altoetting?", "Nur wenige Kilometer westlich von Haiming liegt Altoetting mit der beruehmten Gnadenkapelle auf dem Kapellplatz."),
    ("Was ist der Unterschied zwischen KML und GPX Dateien im PSP Earth Globus?", "GPX-Dateien speichern aufgezeichnete Wegpunkte und Hoehenprofile von Wander- oder Radtouren, waehrend KML-Dateien dreidimensionale Ortsmarken und Kameraperspektiven beschreiben."),
    ("Wie berechnet man die Wellenlaenge einer Funkfrequenz?", "Man teilt die Lichtgeschwindigkeit von rund dreihunderttausend Kilometern pro Sekunde durch die Frequenz in Hertz und erhaelt die Wellenlaenge in Metern."),
    ("Was bedeutet SNR Signal Rausch Verhaeltnis?", "Das Signal-Rausch-Verhaeltnis beschreibt in Dezibel, wie deutlich sich ein gewuenschtes Nutzsignal vom Hintergrundrauschen abhebt."),
    ("Warum ist Kupfer das wichtigste Metall fuer elektrische Leitungen?", "Kupfer besitzt nach Silber die zweithoechste elektrische Leitfaehigkeit aller Metalle, ist gut formbar und deutlich preiswerter als Edelmetalle."),
    ("Was passiert bei einer Resonanz in einem Schwingkreis?", "Bei der Resonanzfrequenz heben sich induktiver und kapazitiver Blindwiderstand gegenseitig auf, sodass der Schwingkreis eine bestimmte Frequenz besonders stark hervorhebt."),
    ("Wie funktioniert ein Transformator?", "Ein Transformator uebertraegt Wechselstrom ueber ein gemeinsames Magnetfeld zwischen zwei Spulen und wandelt dabei hohe Spannungen in niedrigere oder umgekehrt um."),
    ("Warum hat die PSP-1000 genau 2 Megabyte eDRAM auf dem Grafikchip?", "Der schnelle eingebettete Grafikspeicher sitzt direkt auf dem Grafikprozessor und liefert extrem hohe Bandbreite fuer Bildpuffer, Tiefenpuffer und Texturen ohne den Hauptspeicher zu belasten."),
    ("Was macht die VFPU Vektoreinheit in der PlayStation Portable?", "Die Vektoreinheit berechnet vierdimensionale Matrizen, Drehungen, Beleuchtung und KI-Vektorprodukte direkt in Hardware und entlastet den Hauptprozessor."),
    ("Wie reinigt man den UMD Schacht und die Laserlinse der PSP vorsichtig?", "Man verwendet am besten trockene Druckluft gegen Staub und reinigt die optische Linse bei Bedarf nur ganz behutsam mit einem fusselfreien Wattestaebchen und etwas Isopropanol."),
    ("Was ist der Unterschied zwischen FAT32 und exFAT auf Speicherkarten?", "FAT32 ist auf maximale Dateigroessen von vier Gigabyte begrenzt, waehrend exFAT deutlich groessere Dateien und Speicherkarten bis zwei Terabyte unterstuetzt."),
    ("Wie schaltet man im KI Assistenten zwischen Katja und Conrad um?", "In den Einstellungen des KI-Assistenten oder ueber die Stimmen-Taste laesst sich jederzeit zwischen der weiblichen Stimme Katja und der maennlichen Stimme Conrad wechseln."),
    ("Kannst du mir bei einer unbekannten Frage ehrlich sagen wenn du etwas nicht weisst?", "Ja, selbstverstaendlich. Wenn mir zu einem Thema keine gesicherten Informationen vorliegen, teile ich dir das klar mit und erfinde niemals Fakten."),
    ("Wie geht es dir heute?", "Mir geht es bestens, danke der Nachfrage! Meine Wissensdatenbank und die deutsche Sprachausgabe laufen stabil auf deiner PSP-1001. Wobei kann ich dir helfen?")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V3_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V3:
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
for fn in ["psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Schritt 1A fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
