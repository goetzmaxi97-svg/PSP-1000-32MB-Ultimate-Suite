import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V10_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_v10_mega.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

MEGA_QA = [
    ("Wie funktioniert die VFPU Matrixmultiplikation auf der PSP-1000?", "Die Vektoreinheit der PSP berechnet vier mal vier Matrizen in wenigen Taktzyklen direkt in Hardware und beschleunigt sowohl 3D-Transformationen als auch neuronale Skalarprodukte."),
    ("Was ist der Unterschied zwischen PSP-1000 und PSP-2000 beim Display und RAM?", "Die PSP-1000 hat zweiunddreissig Megabyte Arbeitsspeicher, ein robusteres Gehaeuse und eine Infrarotschnittstelle, waehrend die PSP-2000 vierundsechzig Megabyte RAM und einen Videoausgang besitzt."),
    ("Wie erkennt man ein TA-079 oder TA-081 Mainboard in der PSP-1000?", "Die fruehen Mainboards TA-079 und TA-081 der PSP-1000 unterstuetzen den vollen Service-Modus per Pandora-Batterie und lassen sich mit Custom IPL dauerhaft starten."),
    ("Wozu dient der IDStorage Bereich im NAND Flash der PSP?", "Im IDStorage speichert die PSP geraetespezifische Kalibrierungsdaten fuer WLAN, UMD-Laser, Display und Batterie, weshalb man vor Systemeingriffen immer eine Sicherung anlegt."),
    ("Wie funktioniert die Hintergrundbeleuchtung beim Sharp LCD der PSP-1000?", "Sechs weisse Leuchtdioden am unteren Bildschirmrand speisen ihr Licht ueber eine Lichtleiterplatte gleichmaessig hinter die fluessigkristalline Anzeige ein."),
    ("Warum verbraucht WLAN auf der PSP-1000 spuerbar mehr Akkuleistung?", "Der WLAN-Chipsatz benoetigt beim Senden und Empfangen zusaetzliche Sendeleistung, weshalb das Ausschalten ueber den linken Schiebeschalter die Akkulaufzeit deutlich verlaengert."),
    ("Was macht der Kernel Treiber volt_kdrv auf der PSP-1001?", "Der Kernel-Treiber greift direkt auf die Syscon-Register der Hauptplatine zu und liefert exakte Messwerte fuer Akkuspannung in Millivolt und Zelltemperatur in Grad Celsius."),
    ("Wie funktioniert das Z-Buffering auf dem Grafikchip der PSP?", "Der Tiefenpuffer speichert fuer jedes Bildpunkt-Pixel die Entfernung zur Kamera in sechzehn Bit Genauigkeit, sodass verdeckte Dreiecke automatisch korrekt ausgeblendet werden."),
    ("Was bewirkt Mipmapping bei 3D Texturen auf der PSP?", "Mipmapping haelt verkleinerte Texturstufen bereit und waehlt je nach Entfernung die passende Aufloesung, was Flimmern verhindert und den Textur-Cache beschleunigt."),
    ("Wie funktioniert ein Operationsverstaerker als Spannungsfolger?", "Beim Spannungsfolger wird der Ausgang direkt auf den invertierenden Eingang zurueckgefuehrt, wodurch die Eingangsspannung eins zu eins ohne Belastung der Signalquelle ausgegeben wird."),
    ("Wozu dient ein Brueckengleichrichter mit vier Dioden?", "Ein Brueckengleichrichter klappt beide Halbwellen einer Wechselspannung in dieselbe Polaritaet um und erzeugt daraus eine pulsierende Gleichspannung."),
    ("Was ist der Unterschied zwischen linearer und logarithmischer Kennlinie bei Potentiometern?", "Lineare Potentiometer aendern ihren Widerstand gleichmaessig ueber den Drehwinkel, waehrend logarithmische Potentiometer an das menschliche Gehoer fuer Lautstaerkeregler angepasst sind."),
    ("Wie berechnet man die Grenzfrequenz eines RC Tiefpasses?", "Die Grenzfrequenz ergibt sich aus eins geteilt durch zwei mal Pi mal Widerstand mal Kapazitaet und markiert den Punkt, an dem das Signal um drei Dezibel abfaellt."),
    ("Was bedeutet Hysterese bei einem Sensor oder Thermostat?", "Hysterese bezeichnet den Abstand zwischen Einschaltpunkt und Ausschaltpunkt, damit ein Regler an der Schaltschwelle nicht staendig hin und her flattert."),
    ("Warum verwendet man verdrillte Doppeladern wie bei Ethernet oder CAN Bus?", "Durch das Verdrillen wirken elektromagnetische Stoerfelder auf beide Leitungen gleichmaessig ein und heben sich beim Differenzempfaenger gegenseitig auf."),
    ("Was ist der Unterschied zwischen Halbduplex und Vollduplex bei Funk und Datenleitungen?", "Bei Halbduplex wird abwechselnd gesendet und empfangen wie beim Sprechfunk, waehrend bei Vollduplex beide Richtungen gleichzeitig uebertragen werden."),
    ("Welche Aufgabe hat ein Bias Tee beim SDR Empfaenger?", "Ein Bias-Tee speist eine Gleichspannung direkt ueber das Koaxialkabel zur Antenne, um einen dort montierten rauscharmen Vorverstaerker ohne separates Stromkabel zu versorgen."),
    ("Was bedeutet IQ Abtastung beim Software Defined Radio?", "Bei der IQ-Abtastung wird ein Funksignal in eine gleichphasige Komponente I und eine um neunzig Grad verschobene Komponente Q zerlegt, um Frequenz und Phase eindeutig zu erfassen."),
    ("Auf welcher Frequenz senden Seefunk und Binnenschifffahrt auf Donau und Rhein?", "Der UKW-Sprechfunk der Binnen- und Seeschifffahrt arbeitet im Frequenzbereich zwischen einhundertsechsundfuenfzig und einhundertzweiundsechzig Megahertz."),
    ("Was ist ein Kerbfilter oder Notch Filter im Empfaenger?", "Ein Kerbfilter daempft eine einzelne schmale Stoerfrequenz gezielt stark ab, waehrend die umliegenden Nutzfrequenzen nahezu unveraendert passieren."),
    ("Wie funktioniert die Modulation bei DAB Plus Digitalradio?", "DAB Plus nutzt das Mehrtraegerverfahren OFDM im VHF-Band drei zwischen einhundertvierundsiebzig und zweihundertdreissig Megahertz fuer glasklaren digitalen Rundfunk."),
    ("Warum ist der Empfang auf UKW meist auf die Sichtweite begrenzt?", "Ultrakurzwellen durchdringen die Ionosphaere ins Weltall und folgen der Erdkruemmung kaum, weshalb hohe Sendemasten oder Bergstandorte fuer grosse Reichweiten noetig sind."),
    ("Was bedeutet das Kürzel UTC bei Funk und Luftfahrt?", "UTC steht fuer koordinierte Weltzeit und dient weltweit als einheitliche Zeitzone fuer Flugplaene, Wettermeldungen und Satellitenbahnen."),
    ("Wie entsteht ein Ueberschallknall bei schnellen Flugzeugen?", "Fliegt ein Flugzeug schneller als der Schall, ueberlagern sich die Druckwellen zu einer kegelfoermigen Stosswelle, die am Boden als lauter Doppelknall hoerbar wird."),
    ("Warum hat ein Hubschrauber einen Heckrotor?", "Der Heckrotor gleicht das Gegendrehmoment des Hauptrotors aus, damit sich der Rumpf des Hubschraubers nicht entgegengesetzt dreht, und steuert zugleich die Hochachse."),
    ("Wie misst ein Barometer den Luftdruck?", "Ein elektronisches Barometer erfasst die winzige Verformung einer luftleeren Membran in Hektopascal und erlaubt damit auch genaue Hoehenmessungen."),
    ("Warum sinkt der Siedepunkt von Wasser im Hochgebirge?", "Durch den geringeren Luftdruck in grosser Hoehe benoetigen Wassermolekuele weniger Energie zum Entweichen, sodass Wasser auf der Zugspitze schon bei rund neunzig Grad siedet."),
    ("Was ist der Unterschied zwischen Dichte und Viskositaet einer Fluessigkeit?", "Die Dichte gibt die Masse pro Volumen in Kilogramm pro Kubikmeter an, waehrend die Viskositaet beschreibt wie zaehfluessig eine Fluessigkeit stroemt."),
    ("Warum leitet Salzwasser den elektrischen Strom deutlich besser als destilliertes Wasser?", "Im Salzwasser zerfaellt Kochsalz in frei bewegliche positiv geladene Natriumionen und negativ geladene Chloridionen, die elektrische Ladungen transportieren."),
    ("Was passiert beim Eloxieren von Aluminium?", "Durch elektrolytische Oxidation wird auf der Aluminiumoberflaeche eine harte, korrosionsbestaendige Oxidschicht erzeugt, die sich auch dauerhaft einfaerben laesst."),
]

MEGA_QA += [
    ("Welche Fluesse fliessen durch den Landkreis Altoetting?", "Durch den Landkreis Altoetting stroemen der Inn von West nach Ost, die von Sueden kommende Salzach bis zur Muendung bei Haiming sowie die aus dem Chiemsee kommende Alz."),
    ("Was ist das Besondere an der Wallfahrtskirche Heilig Kreuz in Burghausen?", "Die gotische Kirche Heilig Kreuz liegt am Fusse der Burg nahe der Salzach und gehoert zu den aeltesten Sakralbauten der Stadt Burghausen."),
    ("Wo befindet sich der Wöhrsee in Burghausen?", "Der Woehrsee liegt malerisch in einem ehemaligen Flussbett direkt unterhalb der weltlaengsten Burg zu Burghausen und dient im Sommer als beliebtes Naturfreibad."),
    ("Welche Rolle spielt das Wasserkraftwerk Stammham am Inn?", "Das Laufwasserkraftwerk am Inn bei Stammham und Marktl nutzt die starke Stroemung und Wassermenge des Alpenflusses zur kontinuierlichen Erzeugung erneuerbarer Energie."),
    ("Warum fuehrt der Inn im Fruehsommer oft besonders viel Wasser?", "Im Mai und Juni schmelzen in den Schweizer und Tiroler Alpen grosse Schneemengen und Gletscher, wodurch der Wasserstand des Inns deutlich ansteigt."),
    ("Wie viele Regierungsbezirke hat der Freistaat Bayern?", "Bayern gliedert sich in sieben Regierungsbezirke: Oberbayern, Niederbayern, Oberpfalz, Oberfranken, Mittelfranken, Unterfranken und Schwaben."),
    ("Welcher ist der flaechenmaessig groesste Regierungsbezirk in Bayern?", "Oberbayern ist sowohl nach der Flaeche als auch nach der Einwohnerzahl der groesste Regierungsbezirk im Freistaat Bayern."),
    ("Was ist der Unterschied zwischen einer Primzahl und einer zusammengesetzten Zahl?", "Eine Primzahl ist groesser als eins und nur durch eins und sich selbst ohne Rest teilbar, wie zwei, drei, fuenf, sieben, elf und dreizehn."),
    ("Wie berechnet man den Umfang und die Flaeche eines Kreises?", "Der Kreisumfang ist zwei mal Pi mal Radius, und die Kreisflaeche berechnet sich aus Pi mal Radius zum Quadrat."),
    ("Was besagt der Satz des Pythagoras im rechtwinkligen Dreieck?", "Im rechtwinkligen Dreieck ist die Summe der Quadrate ueber den beiden Katheten genauso gross wie das Quadrat ueber der Hypotenuse."),
    ("Wie rechnet man Kilometer pro Stunde in Meter pro Sekunde um?", "Man teilt die Geschwindigkeit in Kilometern pro Stunde einfach durch drei Komma sechs und erhaelt den exakten Wert in Metern pro Sekunde."),
    ("Was ist der Unterschied zwischen Bit und Byte in der Informatik?", "Ein Bit ist die kleinste digitale Informationseinheit mit null oder eins, waehrend ein Byte aus acht Bit besteht und zweihundertsechsundfuenfzig Werte darstellen kann."),
    ("Warum verwendet man das Hexadezimalsystem bei Speicheradressen und Farben?", "Im Hexadezimalsystem mit sechzehn Ziffern von null bis F entspricht jede Stelle genau vier Bit, wodurch lange Binaerzahlen uebersichtlich verkuerzt werden."),
    ("Was bedeutet Ende zu Ende Verschluesselung bei Nachrichten?", "Bei Ende-zu-Ende-Verschluesselung werden Daten bereits auf dem Geraet des Absenders verschluesselt und erst beim Empfaenger wieder entschluesselt, sodass niemand unterwegs mitlesen kann."),
    ("Wofuer steht die Abkuerzung DNS im Internet?", "Das Domain Name System uebersetzt lesbare Internetadressen wie beispiel Punkt de in die zugehoerigen numerischen IP-Adressen der Server."),
    ("Was ist der Unterschied zwischen IPv4 und IPv6 Adressen?", "IPv4 nutzt zweiunddreissig Bit lange Adressen wie 192 Punkt 168 Punkt 1 Punkt 1, waehrend IPv6 mit einhundertachtundzwanzig Bit praktisch unbegrenzt viele Geraete direkt adressieren kann."),
    ("Wie funktioniert ein Watchdog Timer in eingebetteten Systemen?", "Ein Watchdog-Zaehler muss vom Programm regelmaessig zurueckgesetzt werden und loest automatisch einen sicheren Neustart aus, falls die Software einmal haengen bleibt."),
    ("Was bedeutet Thread oder Multithreading bei einem Prozessor?", "Multithreading erlaubt es einem Programm, mehrere Aufgaben wie Grafikausgabe, Audio und Eingabeabfrage scheinbar gleichzeitig auszufuehren."),
    ("Warum ist eine saubere Erdung bei Metallgehaeusen so wichtig?", "Der Schutzleiter leitet im Fehlerfall gefaehrliche Beruehrungsspannungen sofort sicher ab und loest den Fehlerstromschutzschalter aus."),
    ("Was bewirkt ein Fehlerstromschutzschalter FI im Sicherungskasten?", "Der FI-Schutzschalter vergleicht hin- und rueckfliessenden Strom und unterbricht den Stromkreis in wenigen Millisekunden, sobald ein geringer Fehlerstrom abfliesst."),
    ("Wie unterscheidet sich ein Thermostat von einem Thermometer?", "Ein Thermometer misst lediglich die aktuelle Temperatur, waehrend ein Thermostat die Temperatur misst und aktiv eine Heizung oder Kuehlung schaltet."),
    ("Warum beschlaegt eine kalte Brille wenn man im Winter einen warmen Raum betritt?", "Die warme feuchte Raumluft kuehlt an den kalten Glaesern unter den Taupunkt ab, sodass Wasserdampf als feine Troepfchen kondensiert."),
    ("Was ist der Unterschied zwischen Meteor und Meteorit?", "Ein Meteor ist die Leuchtspur eines vergluehenden Gesteinsbrockens in der Atmosphaere, waehrend ein Meteorit ein Reststueck ist, das bis zum Erdboden gelangt."),
    ("Wie lange braucht das Sonnenlicht bis zur Erde?", "Das Licht der Sonne benoetigt fuer die rund einhundertfuenfzig Millionen Kilometer bis zur Erde etwa acht Minuten und neunzehn Sekunden."),
    ("Warum hat der Mars eine roetliche Farbe?", "Die Oberflaeche des Mars ist von feinem eisenoxidhaltigem Staub bedeckt, also im Grunde von Rost, der das Sonnenlicht roetlich reflektiert."),
    ("Was ist der Unterschied zwischen Bakterien und Viren?", "Bakterien sind eigenstaendige einzellige Lebewesen mit eigenem Stoffwechsel, waehrend Viren keine eigenen Zellen besitzen und zur Vermehrung Wirtszellen benoetigen."),
    ("Welche Aufgabe haben rote Blutkoerperchen im menschlichen Koerper?", "Rote Blutkoerperchen transportieren mithilfe des eisenhaltigen Farbstoffs Haemoglobin den Sauerstoff aus der Lunge in alle Organe und Muskeln."),
    ("Warum ist Regelmaessigkeit beim Lernen und Trainieren so wirksam?", "Kurze, gezielte Wiederholungen verankern Informationen und Bewegungsablaeufe dauerhaft stabiler als seltenes stundenlanges Pauken."),
    ("Wie kann ich dich testen ob du keine falschen Antworten erfindest?", "Stelle mir ruhig eine erfundene Fangfrage ueber Dinge die es gar nicht gibt. Wenn ich keine gesicherten Daten dazu habe, sage ich dir das ehrlich."),
    ("Bis bald und danke fuer das ausfuehrliche Training!", "Sehr gerne! Unsere Wissensdatenbank und beide deutschen Stimmen sind jetzt noch vielseitiger und praeziser. Viel Spass mit deiner PSP-1001!")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V10_JSONL, "w", encoding="utf-8") as f:
    for q, a in MEGA_QA:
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
for fn in ["psp_spezial_v10_mega.jsonl", "psp_spezial_v9_de.jsonl", "psp_spezial_v8_de.jsonl", "psp_spezial_v7_de.jsonl", "psp_spezial_v6_de.jsonl", "psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl", "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"]:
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
print(f"Mega-Wissensbank v10 fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
