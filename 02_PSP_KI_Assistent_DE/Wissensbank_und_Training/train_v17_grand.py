import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V17_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_v17_grand.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

GRAND_QA = [
    ("Wie arbeiten die vier Takte eines Viertaktmotors?", "Ein Viertaktmotor durchlaeuft Ansaugen, Verdichten, Arbeiten durch Zuendung und Ausstossen in zwei vollen Kurbelwellenumdrehungen."),
    ("Worin unterscheidet sich ein Dieselmotor von einem Benzinmotor?", "Ein Benzinmotor zuendet das Luft-Kraftstoff-Gemisch per Zuendkerze, waehrend ein Dieselmotor reine Luft stark verdichtet und den eingespritzten Kraftstoff durch die hohe Verdichtungshitze selbst entzuendet."),
    ("Welche Aufgabe hat eine Gluehkerze im Dieselmotor?", "Gluehkerzen erhitzen den Brennraum vor dem Kaltstart auf rund eintausend Grad Celsius, damit der Dieselkraftstoff auch bei Frost sofort sauber zuendet."),
    ("Wie funktioniert ein Abgasturbolader im Auto?", "Der stroemende Abgasstrom treibt eine Turbine an, die ueber eine gemeinsame Welle ein Verdichterrad dreht und frische Luft mit Ueberdruck in die Zylinder presst."),
    ("Was macht das Differenzialgetriebe an der Antriebsachse?", "Das Differenzial erlaubt es dem kurvenaeusseren Rad sich schneller zu drehen als dem kurveninneren Rad, ohne dass die Reifen auf dem Asphalt radieren."),
    ("Wie funktioniert das Antiblockiersystem ABS beim Bremsen?", "Raddrehzahlsensoren erkennen drohendes Blockieren und regeln den Bremsdruck mehrmals pro Sekunde herunter, sodass das Fahrzeug auch bei einer Vollbremsung lenkbar bleibt."),
    ("Welche Spannung hat eine gesunde zwölf Volt Autobatterie?", "Eine voll geladene zwölf Volt Blei-Starterbatterie hat im Ruhezustand rund zwölf Komma sechs bis zwölf Komma acht Volt, und bei laufendem Motor liefert die Lichtmaschine etwa vierzehn Komma zwei Volt."),
    ("Warum braucht ein Verbrennungsmotor ein Thermostat im Kuehlkreislauf?", "Das Thermostat haelt anfangs nur den kleinen Kuehlkreislauf geschlossen, damit der Motor schnell seine Betriebstemperatur erreicht, und oeffnet erst ab rund neunzig Grad den grossen Kuehler."),
    ("Was bedeutet die Viskositaet 5W30 bei Motoroel?", "Die Zahl vor dem W beschreibt die Fliessfaehigkeit bei Kaelte im Winter, waehrend die zweite Zahl die Schmierfilmstabilitaet bei einhundert Grad Celsius Betriebstemperatur angibt."),
    ("Warum wird Edelstahl nicht magnetisch oder rostfrei?", "Durch mindestens zwoelf Prozent Chrom bildet Edelstahl eine unsichtbare schuetzende Chromoxidschicht an der Oberflaeche, die Rost verhindert."),
    ("Worin unterscheiden sich Messing und Bronze?", "Messing ist eine Legierung aus Kupfer und Zink, waehrend klassische Bronze aus Kupfer und Zinn besteht."),
    ("Was passiert beim Haerten und Anlassen von Stahl?", "Beim schnellen Abschrecken von gluehendem Stahl entsteht ein sehr hartes, aber sproedes Gefuege, das durch anschliessendes Anlassen bei niedrigerer Temperatur wieder zaeh und bruchfest wird."),
    ("Warum oxidiert Kupfer an der Luft mit der Zeit gruenlich?", "Kupfer bildet unter Einfluss von Luftfeuchtigkeit und Kohlendioxid eine schuetzende Patina aus basischem Kupfercarbonat, die das darunterliegende Metall vor weiterem Zerfall bewahrt."),
    ("Was bedeutet relative Luftfeuchtigkeit in Prozent?", "Die relative Luftfeuchtigkeit gibt an, wie viel Prozent der maximal moeglichen Wasserdampfmenge die Luft bei der aktuellen Temperatur gerade aufgenommen hat."),
    ("Wie entstehen Gewitterwolken Cumulonimbus?", "Starke Aufwinde transportieren feuchtwarme Luft hoch in kalte Luftschichten, wo Eiskristalle und Wassertropfen aneinander reiben und gewaltige elektrische Spannungen aufbauen."),
    ("Woran erkennt man an hohen Schleierwolken Cirrus einen Wetterumschwung?", "Feine eisige Cirrus-Wolken in acht bis zwoelf Kilometern Hoehe kuendigen oft vierundzwanzig bis sechsunddreissig Stunden im Voraus eine heranziehende Warmfront mit Regen an."),
    ("Was ist der Unterschied zwischen Hochdruckgebiet und Tiefdruckgebiet?", "Im Hochdruckgebiet sinkt Luft ab, erwaermt sich und loest Wolken auf, waehrend im Tiefdruckgebiet Luft aufsteigt, abkuehlt und Wolken sowie Niederschlag bildet."),
    ("Wie entsteht Glatteis bei gefrierendem Regen?", "Regentropfen fallen aus einer waermeren Luftschicht auf einen unter null Grad kalten Boden und gefrieren beim Aufprall augenblicklich zu einer spiegelglatten Eisschicht."),
    ("Warum streut man im Winter Salz auf vereiste Strassen?", "Salz bildet mit Wasser eine Sole, deren Gefrierpunkt je nach Konzentration bis auf minus einundzwanzig Grad Celsius absinkt und das Eis schmilzt."),
    ("Was bedeutet der Begriff Sublimation in der Physik?", "Sublimation bezeichnet den direkten Uebergang eines Stoffes vom festen in den gasfoermigen Zustand ohne vorher fluessig zu werden, wie bei Trockeneis."),
]

GRAND_QA += [
    ("Welche Herzoege bauten die Burg zu Burghausen zur Festung aus?", "Die reichen Herzoege von Bayern-Landshut, insbesondere Heinrich der Reiche, Ludwig der Reiche und Georg der Reiche, bauten die Burg im fuenfzehnten Jahrhundert zur gewaltigsten Festung des Landes aus."),
    ("Wie tief ist der Koenigssee in den Berchtesgadener Alpen?", "Der Koenigssee im Nationalpark Berchtesgaden ist bis zu einhundertzweiundneunzig Meter tief und gilt als einer der saubersten Seen Deutschlands."),
    ("Welcher See in Bayern ist der tiefste?", "Der Walchensee in den Bayerischen Voralpen erreicht eine maximale Tiefe von einhundertzweiundneunzig Metern und liegt auf rund achthundert Metern Hoehe."),
    ("Welche fuenf grossen Seen bilden das Fuenfseenland suedwestlich von Muenchen?", "Zum bayerischen Fuenfseenland gehoeren der Starnberger See, der Ammersee, der Woerthsee, der Pilsensee und der Wesslinger See."),
    ("Wo entspringt die Isar und wo muendet sie?", "Die Isar entspringt im Tiroler Karwendelgebirge, fliesst durch Bad Toelz, Muenchen und Landshut und muendet bei Deggendorf in die Donau."),
    ("Welche Funktion hatte die historische Muenzstaette in Neuoetting und Altoetting?", "Im Mittelalter besassen die bayerischen Herzoege wichtige Zoll- und Handelsrechte am Inn, ueber den Salz, Getreide und Metallwaren verschifft wurden."),
    ("Wie heisst der hoechste Berg im Bayerischen Wald?", "Der Grosse Arber ist mit eintausendvierhundertsechsundfuenfzig Metern der hoechste Gipfel des Bayerischen Waldes."),
    ("Was ist schwerer ein Kilogramm Blei oder ein Kilogramm Federn?", "Beide wiegen genau gleich viel, naemlich ein Kilogramm. Allerdings nehmen die Federn wegen ihrer geringen Dichte ein viel groesseres Volumen ein."),
    ("Wie viele Monate im Jahr haben achtundzwanzig Tage?", "Alle zwoelf Monate eines Jahres haben mindestens achtundzwanzig Tage, nicht nur der Februar."),
    ("Wenn ein moderner Elektro Schnellzug nach Norden faehrt in welche Richtung zieht der Rauch?", "Gar nicht, denn ein elektrischer Zug stoesst ueberhaupt keinen Rauch aus."),
    ("Ein Bauer hat siebzehn Schafe und alle bis auf neun laufen weg wie viele bleiben uebrig?", "Es bleiben genau neun Schafe uebrig, denn in der Frage steht bereits, dass alle bis auf neun weggelaufen sind."),
    ("Was wird beim Trocknen immer nasser?", "Ein Handtuch wird beim Abtrocknen immer nasser, waehrend es die Feuchtigkeit aufnimmt."),
    ("Warum darf ein in Muenchen lebender Mann nicht in Passau begraben werden?", "Weil er noch lebt und man lebendige Menschen nicht begraebt."),
    ("Wie oft kann man die Zahl eins von einhundert abziehen?", "Genau einmal, denn beim naechsten Mal zieht man die eins bereits von neunundneunzig ab."),
    ("Was hat Staedte ohne Haeuser, Fluesse ohne Wasser und Waelder ohne Baeume?", "Eine Landkarte zeigt Staedte, Fluesse und Waelder als Symbole, ohne dass dort echte Haeuser oder Baeume stehen."),
    ("Wenn drei Katzen in drei Minuten drei Maeuse fangen wie lange brauchen hundert Katzen fuer hundert Maeuse?", "Ebenfalls drei Minuten, weil jede einzelne Katze in drei Minuten genau eine Maus faengt."),
    ("Warum ist ein Kanaldeckel meistens rund geformt?", "Ein runder Deckel kann niemals durch seine eigene Oeffnung in den Schacht fallen, egal wie man ihn dreht."),
    ("Was gehoert dir selbst wird aber von anderen Menschen viel haeufiger benutzt als von dir?", "Dein eigener Vorname wird von anderen Menschen im Gespraech deutlich oefter ausgesprochen als von dir selbst."),
    ("Welches Wort wird immer falsch geschrieben selbst im Woerterbuch?", "Das Wort falsch selbst steht in jedem Woerterbuch genau so geschrieben."),
    ("Kannst du mir noch mehr solche Denkaufgaben oder Fachfragen beantworten?", "Sehr gerne! Frag mich jederzeit nach Elektronik, Funk, Fahrzeugtechnik, unserer bayerischen Heimat oder weiteren Logikraetseln.")
]

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V17_JSONL, "w", encoding="utf-8") as f:
    for q, a in GRAND_QA:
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
    "psp_spezial_v17_grand.jsonl", "psp_praxis_v16.jsonl", "psp_dialog_v15.jsonl",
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
print(f"Grand-Wissensbank v17 fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
