import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V14_JSONL = os.path.join(TRAIN_DIR, "psp_troubleshoot_v14.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

TROUBLE_QA = [
    ("Fehlersuche PSP startet nicht oder geht sofort wieder aus", "Schritt eins: Akku herausnehmen und PSP direkt am fuenf Volt Netzteil testen. Schritt zwei: Rechte Schultertaste R beim Einschalten halten fuer das Recovery-Menue. Schritt drei: Goldkontakte am Akku vorsichtig reinigen."),
    ("Fehlersuche Akku laedt nicht oder orange LED blinkt", "Schritt eins: Pruefe im PSP Hardware Lab ob die Zellspannung ueber dreitausend Millivolt liegt. Schritt zwei: Trenne die PSP zehn Minuten vom Strom. Schritt drei: Teste ein stabiles fuenf Volt Netzteil mit mindestens zwei Ampere."),
    ("Fehlersuche Akku entlaedt sich im Standby zu schnell", "Schritt eins: WLAN-Schiebeschalter an der linken Seite auf Aus stellen. Schritt zwei: Im VSH-Menue den Takt auf zweihundertzweiundzwanzig Megahertz senken. Schritt drei: Schwere Hintergrund-Plugins wie Live-Debugger in der vsh Punkt txt auf null setzen."),
    ("Fehlersuche WLAN findet keinen Router oder bricht ab", "Schritt eins: Linken WLAN-Schalter nach oben schieben. Schritt zwei: Am Router oder Smartphone-Hotspot WPA-TKIP oder ein offenes Gastnetz aktivieren, da WPA2 von der PSP-1000 nicht unterstuetzt wird. Schritt drei: Abstand unter zehn Meter halten."),
    ("Fehlersuche SD Karte oder Memory Stick wird nicht erkannt", "Schritt eins: Orangene LED links beobachten; blinkt sie schnell, sitzt der Adapter nicht sauber. Schritt zwei: Adapter zweimal ein- und ausstecken. Schritt drei: Karte am PC mit FAT32 pruefen oder das Plugin DratiniFS in vsh Punkt txt aktivieren."),
    ("Fehlersuche Spiel oder Homebrew startet nicht Fehler 80020148", "Schritt eins: Select-Taste im Hauptmenue druecken und im VSH-Menue den UMD-ISO-Modus auf Inferno oder Sony NP9660 stellen. Schritt zwei: Pruefen ob die EBOOT Datei direkt im eigenen Unterordner unter PSP GAME liegt."),
    ("Fehlersuche SDR Empfaenger zeigt nur Rauschen oder kein Signal", "Schritt eins: Antenne an das Koaxialkabel anschliessen und Verstaerkung im SDR-Menue anheben. Schritt zwei: Testweise einen starken UKW-Ortssender zwischen achtundachtzig und einhundertacht Megahertz einstellen. Schritt drei: Bei Netzwerkbetrieb die IP-Adresse in rtl_tcp Punkt cfg pruefen."),
    ("Fehlersuche ADS B Flugzeuge erscheinen nicht auf der Karte", "Schritt eins: Frequenz exakt auf eintausendneunzig Megahertz und Modulation auf AM stellen. Schritt zwei: Kleine neunundsechzig Millimeter Stabantenne moeglichst nah am Fenster platzieren. Schritt drei: Verstaerkung auf maximale Empfindlichkeit stellen."),
    ("Fehlersuche Oszilloskop zeigt keine Kurve oder nur eine gerade Linie", "Schritt eins: Headset-Klinkenstecker vollstaendig bis zum Anschlag einstecken. Schritt zwei: Eingangssignal unter zwei Volt halten und Trigger-Schwelle in die Mitte stellen. Schritt drei: Zum Testen den eingebauten Funktionsgenerator einschalten."),
    ("Fehlersuche Analog Stick zieht von selbst in eine Richtung Drift", "Schritt eins: PSP komplett ausschalten und den Analog-Stick fuenfmal langsam im vollen Kreis drehen. Schritt zwei: Das Modul 14 PSP Hardware Lab starten und die Totzone neu kalibrieren. Schritt drei: Staub unter der Kappe mit trockener Druckluft entfernen."),
    ("Fehlersuche Display bleibt schwarz aber Ton und gruene LED sind an", "Schritt eins: Bildschirm-Helligkeitstaste unten rechts mehrfach druecken, da die Beleuchtung eventuell ausgeschaltet ist. Schritt zwei: Mit einer Taschenlampe schraeg aufs Display leuchten, um die Hintergrundbeleuchtung zu pruefen."),
    ("Fehlersuche kein Ton aus den Lautsprechern oder Kopfhoerern", "Schritt eins: Lautstaerke-Plus-Taste gedrueckt halten und pruefen ob die Stummschaltung per Note-Taste aktiv ist. Schritt zwei: Im Systemmenue die Lautstaerkebegrenzung AVLS ausschalten. Schritt drei: Klinkenbuchse auf Staub pruefen."),
    ("Fehlersuche UMD Laufwerk macht laute Geraeusche oder liest Disc nicht", "Schritt eins: Disc-Oberflaeche vorsichtig mit einem weichen Mikrofasertuch reinigen. Schritt zwei: Laserlinse behutsam mit trockenem Luftstoss entstauben. Schritt drei: Spiele dauerhaft als ISO auf die Speicherkarte sichern."),
    ("Fehlersuche PSP Earth 3D zeigt keine lokalen HD Karten von Haiming", "Schritt eins: Pruefen ob der Ordner EARTH auf der Speicherkarte die Dateien haiming_ultra Punkt raw, oberbayern_2k Punkt bin und haiming_inn_runde Punkt gpx enthaelt. Schritt zwei: Im Globus-Menue das lokale KML- oder GPX-Profil laden."),
    ("Fehlersuche CX File Explorer FTP Verbindung vom PC klappt nicht", "Schritt eins: Sicherstellen dass PC und PSP im selben WLAN angemeldet sind. Schritt zwei: Im CX File Explorer den FTP-Server starten und im Windows-Explorer ftp Doppelpunkt Schraegstrich Schraegstrich gefolgt von IP-Adresse und Port 2121 eingeben."),
    ("Fehlersuche KI Assistent spricht nicht oder Stimme klingt leise", "Schritt eins: Lautstaerke an der PSP erhoehen und Stummschaltung aufheben. Schritt zwei: Pruefen ob voice_edge Punkt bin und voice_edge_m Punkt bin im Ordner 02_PSP_KI_Assistent_DE liegen. Schritt drei: In den Assistenten-Einstellungen Sprachausgabe aktivieren."),
    ("Fehlersuche elektronische Schaltung funktioniert nach dem Loeten nicht", "Schritt eins: Alle Loetstellen auf kalte Stellen oder unbeabsichtigte Zinnbruecken pruefen. Schritt zwei: Polung von Dioden, Elektrolytkondensatoren und Spannungsreglern kontrollieren. Schritt drei: Versorgungsspannung direkt an den Pins mit dem Multimeter messen."),
    ("Fehlersuche Koaxialkabel oder Antenne hat schlechten Empfang", "Schritt eins: Stecker auf festen Sitz und unbeschaedigten Innenleiter pruefen. Schritt zwei: Mit dem Durchgangspruefer sicherstellen dass kein Kurzschluss zwischen Innenleiter und Abschirmung vorliegt. Schritt drei: Antenne frei und senkrecht aufstellen."),
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Gib klare Schritt-fuer-Schritt-Anleitungen in sauberem Hochdeutsch."
with open(V14_JSONL, "w", encoding="utf-8") as f:
    for q, a in TROUBLE_QA:
        f.write(json.dumps({"messages": [{"role": "system", "content": SYS}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

def make_keys(q, a):
    raw = norm_de(f"{q} {q} {a[:70]}")
    out = []
    for w in re.findall(r"[a-z0-9]+", raw):
        if len(w) >= 3 and w not in STOPWORDS:
            w = SYNONYMS.get(w, w)
            if w not in out: out.append(w)
    return " ".join(out)[:63]

merged, seen_k = [], set()
FILES = [
    "psp_troubleshoot_v14.jsonl", "psp_kurzfragen_v13.jsonl", "psp_spezial_v11_de.jsonl",
    "psp_spezial_v10_mega.jsonl", "psp_spezial_v9_de.jsonl", "psp_spezial_v8_de.jsonl",
    "psp_spezial_v7_de.jsonl", "psp_spezial_v6_de.jsonl", "psp_spezial_v5_de.jsonl",
    "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl",
    "psp_spezial_v12_ultra.jsonl", "psp_spezial_training_de.jsonl",
    "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"
]
for fn in FILES:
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
print(f"Fehlersuche-Wissensbank v14 fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
