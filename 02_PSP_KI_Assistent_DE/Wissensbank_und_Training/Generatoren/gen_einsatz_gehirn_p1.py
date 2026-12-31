import json
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
facts = list()

# 1. Multi-Sensor-Fusion & Fehlalarm-Filter
FUSION_RULES = [
    ("Wie verknuepft der Co-Pilot Luftdruckabfall, QRN-Rauschen und METAR?",
     "Sensor-Fusion Unwetter: Faellt das Barometer um mehr als 2 hPa/h, steigt das QRN-Statikknacken auf 40m/80m stark an und meldet METAR CB-Wolken, warnt der Co-Pilot vor Gewitter und empfiehlt Antennenstecker ziehen."),
    ("Wie unterscheidet der Co-Pilot einen echten Squawk 7700 von einem Bitfehler?",
     "ADS-B Plausibilitaetsfilter: Ein einzelner isolierter Frame mit Squawk 7700 wird nicht sofort alarmiert; erst wenn mindestens 2 bis 3 Frames binnen 10 Sekunden eintreffen oder starke Sinkrate vorliegt, loest Prioritaet 3 aus."),
    ("Wie erkennt der Co-Pilot ob ein Empfangsausfall an der Hardware oder am Sonnensturm liegt?",
     "Kreuzdiagnose SDR: Bricht nur Kurzwelle weg waehrend 1090 MHz ADS-B und UKW-Ortsrelais normal laufen, liegt ein Ionosphaerensturm (K-Index >= 5) vor; fallen alle Empfaenger gleichzeitig aus, liegt ein Antennen- oder USB-Fehler vor."),
    ("Wie filtert der Co-Pilot Schaltnetzteil-Stoerungen im Kurzwellen-Scanner?",
     "QRM-Mustererkennung: Tauchen im Wasserfall exakte Rauschspitzen im festen Raster von 25, 50 oder 100 kHz auf mehreren Baendern zugleich auf, markiert der Co-Pilot sie als lokales Netzteil-QRM statt echter Funkstationen."),
    ("Wann erkennt der Co-Pilot eine aktive Such- oder Rettungsaktion im Luftraum?",
     "Orbiting-Erkennung: Kreist ein Hubschrauber (z.B. EC35/H145) oder Kleinflugzeug unter 4.000 Fuss mehrfach um mehr als 360 Grad innerhalb von 8 km Radius, erkennt der Co-Pilot einen Such- oder Rettungseinsatz."),
    ("Wie erkennt der Co-Pilot einen Druckabfall-Notfall Emergency Descent im Reiseflug?",
     "Sinkraten-Trigger: Sinkt ein Verkehrsflugzeug aus ueber FL250 ploetzlich mit mehr als 3.000 bis 5.000 Fuss pro Minute ab, meldet der Co-Pilot sofort einen moeglichen Kabinendruck-Notfall."),
    ("Wie erkennt der Co-Pilot eine Luftbetankungs-Uebung im Radar?",
     "Racetrack-Erkennung: Zieht ein Tankflugzeug (KC-135 oder A330 MRTT) langgezogene Ovale auf konstantem Flight Level und schliessen Kampfjets auf gleicher Hoehe auf, erkennt der Co-Pilot eine Luftbetankung."),
    ("Wie erkennt der Co-Pilot starken Hoehenwind Jetstream ohne Wetterballon?",
     "Wind-Fusion ADS-B: Vergleicht der Co-Pilot die Mode-S True Airspeed (TAS) mit der Groundspeed (GS), zeigt die Differenz direkt Richtung und Staerke des aktuellen Hoehenwinds in Knoten an."),
    ("Wann koppelt der Co-Pilot Stick 2 automatisch mit einer ADS-B-Entdeckung?",
     "Dual-SDR-Kopplung: Erkennt Stick 1 auf 1090 MHz einen Notfall-Squawk (7700/7600) oder Tiefflug unter 3.500 Fuss im 15-km-Radius, stimmt Stick 2 automatisch auf 121,500 MHz AM (Notfrequenz) ab."),
    ("Wie vermeidet der Co-Pilot wiederholte Sprachansagen beim selben Flugzeug?",
     "ICAO-Sperrliste: Jedes erkannte Ziel wird mit seiner 24-Bit-ICAO-Hex-Adresse und Zeitstempel gespeichert; eine erneute Sprachmeldung erfolgt erst nach Ablauf der Sperrzeit (5 Minuten) oder bei Squawk-Wechsel."),
    ("Wie erkennt der Co-Pilot ob ein Wasserfall-Signal Sprache oder Daten ist?",
     "Modulations-Analyse: Kurze untersekundige Datenstoesse auf 144,800 MHz NFM sind APRS-Pakete, 50-Hz-Tonbuendel im 15-Sekunden-Takt auf USB sind FT8 und modulierte Huellkurven auf 118–137 MHz AM sind Sprechfunk."),
    ("Wie erkennt der Co-Pilot eine Eisregen- oder Glaettegefahr aus Umweltsensoren?",
     "Glaette-Formel: Liegt die Aussentemperatur zwischen -5 und +2 Grad Celsius und liegt der Taupunkt weniger als 1,5 Grad unter der Lufttemperatur, warnt der Co-Pilot vor Ueberfrierender Naesse."),
    ("Wie bereinigt der Co-Pilot unplausible Sensor-Ausreisser automatisch?",
     "Median-Filter: Einzelne Messwerte ausserhalb physikalischer Grenzen (z.B. ploetzlicher Hoehensprung ueber 1.500 km/h oder -999 Grad) werden verworfen und erst nach zweiter Bestaetigung uebernommen."),
    ("Wie fasst der Co-Pilot mehrere Einzelereignisse zu einem Lagebild zusammen?",
     "Lagebild-Verdichtung: Statt zehn Einzelmeldungen vorzulesen, buendelt der Co-Pilot zeitgleiche Ziele nach Sektor und Prioritaet zu einem kurzen Einsatz-Ueberblick.")
]
for q, a in FUSION_RULES:
    facts.append((q, a))

# 2. Cockpit-QRH Notfall-Checklisten (Stressresistente Sofortmassnahmen)
QRH_LISTS = [
    ("QRH-Checkliste Stromausfall Blackout: Was sind die ersten vier Schritte?",
     "QRH Blackout: 1. Notlicht/Taschenlampe sichern, 2. Empfindliche Elektronik und Heizung vom Netz trennen (Schutz vor Spannungsspitzen bei Wiederkehr), 3. UKW/KW-Notradio und Funkwache einschalten, 4. Kuehl- und Gefrierschrank geschlossen halten."),
    ("QRH-Checkliste Hochwasser Keller: Was muss sofort getan werden?",
     "QRH Hochwasser: 1. Betroffene Keller-Stromkreise sofort am Sicherungskasten abschalten (Lebensgefahr bei Wasser an Steckdosen!), 2. Akkus, Funktechnik und Wertsachen in obere Stockwerke bringen, 3. Oeltanks und Rueckstauklappen sichern."),
    ("QRH-Checkliste Gasgeruch im Haus: Welche Reihenfolge rettet Leben?",
     "QRH Gasgeruch: 1. Keine Lichtschalter, Handys oder Feuerzeuge betaetigen (Explosionsgefahr durch Schaltfunken!), 2. Fenster und Tueren weit oeffnen, 3. Hauptgashahn schliessen und Haus sofort verlassen, 4. Von draussen Feuerwehr 112 und Gas-Stoerdienst rufen."),
    ("QRH-Checkliste Lithium-Akku-Brand: Wie reagiert man richtig?",
     "QRH Lithium-Brand: 1. Geraet sofort abstecken und wenn gefahrlos moeglich ins Freie auf nicht brennbaren Boden bringen, 2. Raum verlassen und Tuer schliessen (giftige Flusssaure-Daempfe!), 3. Notruf 112 waehlen, 4. Mit viel Wasser oder Sand kuehlen."),
    ("QRH-Checkliste Elektrounfall: Wie leistet man sicher Hilfe?",
     "QRH Elektrounfall: 1. Eigenschutz zuerst — Person niemals beruehren solange Strom fliesst, 2. Sicherung/FI ausschalten oder Stecker ziehen, 3. Notruf 112 absetzen, 4. Atmung pruefen und bei Atemstillstand sofort Herzdruckmassage starten."),
    ("QRH-Checkliste Notstromaggregat: Welche Sicherheitsregeln sind Pflicht?",
     "QRH Notstromaggregat: 1. Niemals in geschlossenen Raeumen, Kellern oder Garagen betreiben (toedliches Kohlenmonoxid!), 2. Generator ordnungsgemaess erden, 3. Niemals ueber ein Stecker-Stecker-Kabel in eine Haussteckdose einspeisen."),
    ("QRH-Checkliste Kaelte-Blackout im Winter: Wie schuetzt man sich vor Auskuehlung?",
     "QRH Kaelte-Blackout: 1. Alle Personen in einem kleinen, gut isolierten Raum ohne grosse Nordfenster sammeln, 2. Tueren zu kalten Raeumen abdichten, 3. Niemals Holzkohlegrills oder Gasheizer ohne Abzug innen betreiben (CO-Gefahr!)."),
    ("QRH-Checkliste Gefahrgut- oder Chemie-Unfall in der Naehe?",
     "QRH Gefahrgut: 1. Quer zur Windrichtung aus der Wolke entfernen, 2. Im festen Gebaeude Fenster und Tueren schliessen sowie Lueftung/Klimaanlage ausschalten, 3. Warn-App NINA, Cell Broadcast und UKW-Rundfunk einschalten."),
    ("QRH-Checkliste Rohrbruch und Wassereinbruch im Gebaeude?",
     "QRH Rohrbruch: 1. Hauptwasserhahn im Keller sofort zudrehen, 2. Bei Wasser in der Naehe elektrischer Leitungen Sicherung ausschalten, 3. Wasser auffangen und Schaden fuer Versicherung fotografieren."),
    ("QRH-Checkliste Schlaganfall FAST-Test: Wie erkennt man ihn sofort?",
     "QRH Schlaganfall FAST: Face (haengt ein Mundwinkel?), Arms (sinkt ein Arm beim Vorhalten ab?), Speech (ist die Sprache verwaschen?), Time (sofort Notruf 112 rufen und exakten Zeitpunkt des Beginns melden)."),
    ("QRH-Checkliste Starke Blutung: Wie stoppt man sie effektiv?",
     "QRH Starke Blutung: 1. Einmalhandschuhe anziehen, 2. Sterile Kompresse fest direkt auf die Wunde druecken, 3. Betroffenes Gliedmass hochlagern und Druckverband anlegen, 4. Notruf 112 rufen und vor Auskuehlung schuetzen."),
    ("QRH-Checkliste Unterkuehlung Hypothermie: Was ist richtig und was verboten?",
     "QRH Unterkuehlung: Betroffenen trocken und windgeschuetzt lagern, Rettungsdecke mit Silberseite nach innen anlegen und warme gezuckerte Getraenke geben — niemals heiss baden, Alkohol geben oder stark reiben (Bergungstod!)."),
    ("QRH-Checkliste Herzinfarkt-Verdacht: Wie lagert man den Betroffenen?",
     "QRH Herzinfarkt: Sofort Notruf 112 absetzen, Betroffenen mit erhoehtem Oberkoerper ruhig lagern, enge Kleidung oeffnen, Anstrengung vermeiden und auf eventuellen Atemstillstand achten."),
    ("QRH-Checkliste Kohlenmonoxid-Alarm: Was muss sofort geschehen?",
     "QRH CO-Alarm: 1. Sofort alle Fenster und Tueren aufreissen, 2. Alle Personen umgehend ins Freie bringen (CO ist geruch- und unsichtbar!), 3. Notruf 112 rufen und Gebaeude erst nach Freigabe der Feuerwehr wieder betreten."),
    ("QRH-Checkliste Blitzschutz Funkstation: Wann und wie trennt man die Antenne?",
     "QRH Blitzschutz: Bei Gewitter unter 15 km Entfernung Sendebetrieb einstellen, Koaxstecker von Funkgeraet und RTL-SDR abziehen, Stecker geerdet ablegen und Netzstecker der Station ziehen.")
]
for q, a in QRH_LISTS:
    facts.append((q, a))

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in facts:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Modul 1 & 2 fertig: +{add} Sensor-Fusions- & Cockpit-QRH-Regeln gespeichert!")
