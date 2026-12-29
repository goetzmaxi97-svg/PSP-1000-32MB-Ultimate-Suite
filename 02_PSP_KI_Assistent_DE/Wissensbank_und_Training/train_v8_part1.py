import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V8_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v8_de.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

SPEZIAL_V8 = [
    ("Wie teilt die PSP-1000 ihre 32 Megabyte Arbeitsspeicher zwischen Kernel und Spielen auf?", "Von den zweiunddreissig Megabyte Hauptspeicher reserviert das Betriebssystem acht Megabyte fuer den Kernel, waehrend vierundzwanzig Megabyte fuer Spiele und Anwendungen bereitstehen."),
    ("Was bewirkt die Option Extra Memory in ARK-5 auf der PSP-1001?", "Die Speichererweiterung gibt ungenutzte Kernel-Bereiche frei und stellt Anwendungen wie dem Tilefinch-Browser bis zu achtundzwanzig Megabyte zusammenhaengenden Arbeitsspeicher bereit."),
    ("Warum hat die PSP-1000 an der Unterseite einen seriellen Anschluss neben der Ladebuchse?", "Die goldenen Kontaktflaechen neben der fuenf Volt Ladebuchse dienen der offiziellen Ladestation als Strom- und Audio-Docking-Anschluss."),
    ("Wie funktioniert die Helligkeitssteuerung des PSP Displays in vier Stufen?", "Durch kurzes Druecken der Display-Taste wechselt der Syscon die Hintergrundbeleuchtung zwischen stromsparenden Stufen und der maximalen Helligkeit im Netzbetrieb."),
    ("Was bedeutet Swizzling bei Texturen auf dem Grafikchip der PSP?", "Beim Swizzling werden Texturpixel in kleine Speicherbloecke umsortiert, damit der Textur-Cache des Grafikchips bei Drehungen deutlich schneller darauf zugreifen kann."),
    ("Wie funktioniert ein Spektrumanalysator im Vergleich zum Oszilloskop?", "Waehrend ein Oszilloskop Spannungen ueber der Zeit darstellt, zeigt ein Spektrumanalysator die Signalstaerke aufgetragen ueber der Frequenz an."),
    ("Was bedeutet Dynamikumfang in Dezibel bei einem Empfaenger?", "Der Dynamikumfang beschreibt den Abstand zwischen dem kleinsten noch erkennbaren Nutzsignal und dem staerksten Signal, ab dem der Empfaenger uebersteuert."),
    ("Wozu dient ein Richtkoppler in der Hochfrequenztechnik?", "Ein Richtkoppler trennt vorlaufende und reflektierte Wellen auf einer Antennenleitung, um Sendeleistung und Anpassung im Betrieb zu messen."),
    ("Was ist der Skin Effekt bei hochfrequenten Wechselstroemen?", "Bei hohen Frequenzen fliesst der elektrische Strom fast nur noch an der aeusseren Oberflaeche eines Leiters, wodurch der effektive Widerstand ansteigt."),
    ("Warum verwendet man versilberte Leitungen oder Hohlleiter bei Gigahertz Frequenzen?", "Weil hochfrequente Stroeme durch den Skin-Effekt dicht unter der Oberflaeche fliessen, verringert eine duenne Silberschicht die Leitungsverluste erheblich."),
    ("Wie entsteht Totalreflexion in einem Glasfaserkabel?", "Trifft ein Lichtstrahl unter einem flachen Winkel auf die Grenzschicht zum optisch duenneren Mantel der Glasfaser, wird er nahezu verlustfrei ins Innere zurueckgeworfen."),
    ("Warum bricht ein weisser Lichtstrahl in einem Glasprisma in Regenbogenfarben auf?", "Jede Lichtfarbe hat im Glas eine leicht unterschiedliche Ausbreitungsgeschwindigkeit und wird deshalb beim Ein- und Austritt unterschiedlich stark abgelenkt."),
    ("Was ist der Unterschied zwischen Konvexlinse und Konkavlinse?", "Eine Konvexlinse ist in der Mitte dicker und buendelt parallel einfallende Lichtstrahlen in einem Brennpunkt, waehrend eine Konkavlinse das Licht zerstreut."),
    ("Warum sieht man den Mond manchmal auch am hellen Tag am Himmel?", "Der Mond reflektiert genug Sonnenlicht, um sich durch die Erdatmosphaere hindurch als helle Scheibe gegen den blauen Taghimmel abzuheben."),
    ("Welche Rolle spielt der Golfstrom fuer das Klima in Europa?", "Der warme Meeresstrom transportiert riesige Waermemengen aus den Tropen in den Nordatlantik und sorgt in West- und Mitteleuropa fuer vergleichsweise milde Winter."),
    ("Wo liegt das Europareservat Unterer Inn zwischen Haiming und Passau?", "Das Europareservat Unterer Inn erstreckt sich ueber fuenfundfuenfzig Kilometer von der Salzachmuendung bei Haiming bis nach Neuhaus am Inn und bietet Lebensraum fuer ueber dreihundert Vogelarten."),
    ("Welche beruehmte Wallfahrtskirche steht in Marienberg bei Burghausen?", "Hoch ueber der Salzach bei Burghausen steht die prachtvolle Rokokokirche Marienberg, die wegen ihrer reichen Ausstattung oft als Perle des Salzachtals bezeichnet wird."),
    ("Wie heisst der bekannte Radweg entlang von Inn und Salzach durch Haiming?", "Durch Haiming verlaufen sowohl der internationale Inn-Radweg von der Schweiz bis Passau als auch der Tauernradweg entlang der Salzach."),
    ("Warum bildet sich in Flussschleifen wie am Inn auf einer Seite eine Kiesbank?", "An der langsamer stroemenden Innenseite einer Flusskurve lagert der Fluss Kies und Sand ab, waehrend er am schneller stroemenden Aussenufer Material abtraegt."),
    ("Was ist der Unterschied zwischen Compiler und Interpreter bei Programmiersprachen?", "Ein Compiler uebersetzt den gesamten Quellcode vorab in schnellen Maschinencode wie bei C auf der PSP, waehrend ein Interpreter Befehle schrittweise zur Laufzeit ausfuehrt."),
    ("Wofuer steht die Abkuerzung DMA Direct Memory Access?", "Direct Memory Access erlaubt es Hardwarekomponenten wie Grafikchip oder Audioeinheit, Daten direkt im Arbeitsspeicher zu verschieben, ohne den Hauptprozessor zu belasten."),
    ("Was bewirkt ein Cache Speicher in einem Prozessor?", "Ein kleiner extrem schneller Zwischenspeicher haelt haeufig benoetigte Befehle und Daten direkt am Rechenkern bereit und vermeidet langsame Zugriffe auf den Hauptspeicher."),
    ("Warum verwendet man bei Lithium Akkus eine Konstantstrom Konstantspannung Ladung?", "Zuerst laedt das Ladegeraet mit begrenztem Strom bis vier Komma zwei Volt Zellspannung und haelt danach diese Spannung konstant, bis der Ladestrom sicher absinkt."),
    ("Wie kann ich unsere Wissensdatenbank jederzeit auf dem PC erweitern?", "Starte einfach eines der Trainingsskripte im Ordner Wissensbank und Training im WSL-Terminal, um neue deutsche Spezialfragen und passende HD-Wortschnipsel direkt auf deine Speicherkarte zu uebertragen.")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V8_JSONL, "w", encoding="utf-8") as f:
    for q, a in SPEZIAL_V8:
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
for fn in ["psp_spezial_v8_de.jsonl", "psp_spezial_v7_de.jsonl", "psp_spezial_v6_de.jsonl", "psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Schritt 1B (v8) fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
