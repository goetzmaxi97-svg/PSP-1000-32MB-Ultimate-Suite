# PSP-KI-Assistent DE – Vollständiger Wissens-, Themen- & Trainingskatalog (v2.0)
Dieses Dokument listet **alle Themen und sämtliche einzelnen Unterthemen (Frage-Antwort-Einträge)** auf, die in `wissen.bin` eingebaut sind, erklärt das Training des 4-Bit-Sprachmodells (`Falcon-H1 FHQ4` + `VFPU`) und zeigt transparent auf, was aktuell noch nicht optimal funktioniert.
---
## 1. Live-System- & Echtzeit-Funktionen (Direkt im Chat berechenbar)
* **PSP-Akku & Syscon Live-Diagnose:** Ladestand (`%`), Batteriespannung (`mV`), Zelltemperatur (`°C`) und Ladestatus (`scePowerGetBattery*`).
* **Systemtakt & Wissensbank-Status:** Aktueller `CPU`- und `BUS`-Takt in `MHz` sowie Anzahl aktiver Einträge in `wissen.bin`.
* **Echtzeituhr & Kalender (`RTC`):** Aktuelle Uhrzeit (`HH:MM:SS`) und Datum (`TT.MM.JJJJ`) der PSP-Hardware.
* **HF-Wellenlängen- & Antennenrechner:** Automatische Berechnung von Wellenlänge `λ` und Halbwellendipol-Länge aus jeder Frequenzangabe in `MHz` (z. B. *„Wellenlänge 145.5 MHz“*).

---
## 2. Alle eingebauten Offline-Themen & Unterthemen (1511 Einträge in `wissen.bin`)

### 1. Elektronik, Messtechnik & Funk (SDR / HF) (81 Unterthemen)
* **Wie funktioniert ein Oszilloskop und was zeigt es an?** — *Spannungsverlauf über der Zeit, Frequenz, Amplitude & Störungen messen*
* **Was ist das Ohmsche Gesetz in der Elektronik?** — *Zusammenhang U = R * I, I = U / R und R = U / I*
* **Was bedeutet SDR (Software Defined Radio)?** — *HF-Digitalisierung mit RTL2832U, FFT-Spektrum & FM/AM/SSB/ADS-B Demodulation*
* **Auf welcher Frequenz senden Flugzeuge ADS-B Transponderdaten?** — *1090 MHz Puls-Positions-Modulation (Position, Höhe, Geschwindigkeit)*
* **Wo liegt Haiming am Inn in Oberbayern?** — *Landkreis Altötting, Zusammenfluss von Inn & Salzach (430 m Höhe, nahe Burghausen)*
* **Welche Hardware steckt in der Sony PSP-1000 / 1001?** — *MIPS R4000 (333 MHz), 128-Register VFPU, 2 MB eDRAM, 32 MB RAM, 480x272 LCD, IrDA*
* **Wie berechnet man die Wellenlänge aus der Frequenz?** — *Lambda = 299,792 / f_in_MHz (inkl. Halbwellendipol-Berechnung)*
* **Was ist der Unterschied zwischen AM und FM Modulation?** — *Amplitudenmodulation vs. störungsfeste Frequenzmodulation*
* **Was macht der Akku-Syscon in der PSP-1000?** — *Überwachung von Akkuspannung (mV), Ladestrom, Zelltemperatur (°C) & Tastenmatrix*
* **Warum beschlagen Brillen im Winter beim Betreten warmer Raeume?** — *Warme Raumluft kuehlt am kalten Brillenglas schlagartig ab, kann weniger Feuchtigkeit halten und bildet winzige ...*
* **Warum rosten Eisen und Stahl?** — *Eisen reagiert zusammen mit Sauerstoff und Feuchtigkeit zu Eisenoxid (Rost), das das Metall langsam zerfrisst.*
* **Warum sieht man den Blitz frueher als man den Donner hoert?** — *Licht breitet sich mit rund 300.000 km/s fast sofort aus, waehrend Schall in der Luft nur etwa 343 Meter pro Sek...*
* **Wie entsteht Tau am fruehen Morgen?** — *Nachts kuehlen Boden und Graeser stark ab, sodass Wasserdampf aus der Luft daran zu kleinen Tropfen kondensiert.*
* **Warum hat ein Fahrradreifen Profil und Luftdruck?** — *Der richtige Luftdruck verringert den Rollwiderstand, federt Stoesse ab und schuetzt die Felge vor Durchschlaegen.*
* **Wie loest man ein komplexes Problem am besten?** — *Zerlege das Problem in kleine Teilfragen, suche die Grundursache statt nur Symptome und teste die einfachste Loe...*
* **Wie trifft man eine gute Entscheidung?** — *Vergleiche Nutzen, Aufwand und Risiko jeder Option und waehle den Weg mit dem besten Nutzen-Risiko-Verhaeltnis.*
* **Wie lernt man neue Dinge langfristig am besten?** — *Aktives Abrufen in verteilten Zeitabstaenden, eigene Zusammenfassungen und ausreichender Schlaf verankern Wissen...*
* **Wie arbeitet ein Computer im Grundprinzip?** — *Nach dem EVA-Prinzip (Eingabe, Verarbeitung, Ausgabe): Die CPU rechnet, der RAM haelt aktive Daten und der Speic...*
* **Was ist der Unterschied zwischen Arbeitsspeicher (RAM) und Festplatte?** — *RAM ist extrem schnell, verliert aber ohne Strom seinen Inhalt; Festplatten und Speicherkarten speichern Daten d...*
* **Wie funktioniert ein Akku und wie haelt er lange?** — *Ein Akku speichert Energie chemisch. Li-Ion-Akkus halten am laengsten zwischen 20 und 80 Prozent Ladung ohne ext...*
* **Warum wird ein Prozessor unter Last warm?** — *Millionen winzige Transistoren schalten pro Sekunde um; durch elektrischen Widerstand entsteht dabei Waermeenergie.*
* **Was ist der Unterschied zwischen Gleichstrom und Wechselstrom?** — *Gleichstrom (DC, z.B. Akku) fliesst immer in eine Richtung; Wechselstrom (AC, Steckdose) aendert regelmaessig se...*
* **Wozu dient eine Sicherung oder ein FI-Schalter im Haus?** — *Sicherungen unterbrechen den Strom bei Ueberlastung; der FI-Schalter schuetzt Menschen bei Fehlerstroemen in Mil...*
* **Wie funktioniert GPS zur Standortbestimmung?** — *Ein GPS-Empfaenger misst die Laufzeit der Funksignale von mindestens vier Satelliten und berechnet daraus seine ...*
* **Wie funktioniert ein Elektromotor?** — *Stromdurchflossene Spulen erzeugen Magnetfelder, die sich abstossen und anziehen und so eine Drehbewegung antrei...*
* **Was ist eine LED und warum spart sie Strom?** — *Eine Leuchtdiode (LED) wandelt Strom direkt in Licht um, ohne einen Gluehdraht heiss zu machen, und verbraucht d...*
* **Wie funktioniert eine Solarzelle?** — *Trifft Sonnenlicht auf Halbleitermaterial in der Solarzelle, werden Elektronen geloest und es fliesst direkter e...*
* **Wie entsteht ein Erdbeben?** — *Die Erdkruste besteht aus tektonischen Platten, die sich langsam bewegen. Loesen sich aufgestaute Spannungen ruc...*
* **Warum funkeln Sterne am Nachthimmel, Planeten aber kaum?** — *Sterne sind punktfoermige Lichtquellen weit entfernt, deren Licht durch Luftturbulenzen flackert; Planeten stehe...*
* **Erklaere mir: strom spannung widerstand ohmsches gesetz volt ampere** — *Das Ohmsche Gesetz lautet U = R * I: Elektrische Spannung (Volt) ist gleich Widerstand (Ohm) mal Stromstaerke (A...*
* **Erklaere mir: mondlandung 1969 neil armstrong apollo 11** — *Am 20. Juli 1969 betrat Neil Armstrong waehrend der US-Mission Apollo 11 als erster Mensch den Mond.*
* **Erklaere mir: berliner mauer fall 1989 wiedervereinigung 1990** — *Die Berliner Mauer fiel am 9. November 1989. Die deutsche Wiedervereinigung folgte am 3. Oktober 1990.*
* **Erklaere mir: reklamation vorlage text umtausch mangel** — *Reklamation: 'Hiermit zeige ich einen Mangel an dem am [Datum] gekauften Artikel an und bitte um Nachbesserung o...*
* **Erklaere mir: unterkuehlung erfrierung erste hilfe waerme** — *Unterkuehlung: Betroffenen vor Wind/Naesse schuetzen, nasse Kleidung wechseln, langsam in Decken huellen und war...*
* **Erklaere mir: reifendruck profiltiefe mindestprofil auto** — *Autoreifen: Gesetzliche Mindestprofiltiefe betraegt 1,6 mm (empfohlen: 3 mm Sommer, 4 mm Winter). Reifendruck im...*
* **Erklaere mir: wlan router fehler kein internet reset** — *WLAN-Hilfe: 1. Router 30 Sekunden vom Strom trennen. 2. Pruefen ob 2,4 GHz (hoehere Reichweite) oder 5 GHz (hoeh...*
* **Erklaere mir: lithium ionen akku pflege spannung lagern psp** — *Li-Ion-Akkupflege: Optimaler Ladebereich ist 20 bis 80 Prozent. Zum langen Lagern auf ca. 50-60 Prozent (ca. 3,8...*
* **Erklaere mir: psp 1000 1001 hardware cpu ram vfpu edram sircs** — *Die Sony PSP-1000/1001 nutzt eine 333 MHz MIPS R4000 CPU mit VFPU, 32 MB Haupt-RAM, 4 MB eDRAM, 16 KB Scratchpad...*
* **Erklaere mir kurz und verstaendlich: strom spannung widerstand ohmsches gesetz volt ampere** — *Das Ohmsche Gesetz lautet U = R * I: Elektrische Spannung (Volt) ist gleich Widerstand (Ohm) mal Stromstaerke (A...*
* **Erklaere mir kurz und verstaendlich: mondlandung 1969 neil armstrong apollo 11** — *Am 20. Juli 1969 betrat Neil Armstrong waehrend der US-Mission Apollo 11 als erster Mensch den Mond.*
* **Erklaere mir kurz und verstaendlich: berliner mauer fall 1989 wiedervereinigung 1990** — *Die Berliner Mauer fiel am 9. November 1989. Die deutsche Wiedervereinigung folgte am 3. Oktober 1990.*
* **Erklaere mir kurz und verstaendlich: psp 1000 1001 hardware cpu ram vfpu edram** — *Die Sony PSP-1000 (2004/2005) nutzt eine 333 MHz MIPS R4000 CPU mit VFPU-Vektoreinheit, 32 MB Haupt-RAM, 4 MB eD...*
* **Erklaere mir kurz etwas ueber Hannah kam nach.** — *Hannah kam nach Hause zurück mit Brot, Milch, Joghurt und Schokolade.*
* **Erklaere mir kurz etwas ueber Mama kannst du.** — *Mama kannst du am Anfang pay mal sehen hat sie noch das kostüm da ist die Mama.*
* **Erklaere mir kurz etwas ueber Frosch wohnt hier.** — *Frosch wohnt hier, das trifft sich fein, drum nun lass mich auch gleich ein.*
* **Erklaere mir kurz etwas ueber Kastanie ham wir.** — *Kastanie ham wir, eine ganz schöne, und einen Ahorn, der schon im Hof steht.*
* **Erklaere mir kurz etwas ueber Caroline beim Bilderbuch.** — *Caroline beim Bilderbuch anschauen 2. am 1. neunzehnten Oktober 1..*
* **Erklaere mir kurz etwas ueber Prügel dann ham.** — *Prügel, dann ham wir, aber vielleicht Rüge, das ist wenn man geschimpft wird.*
* **Erklaere mir kurz etwas ueber Leo der rote.** — *Leo, der rote Bus, den bringt dir Mechthild das nächste Mal am Dienstag wieder mit, hm.*
* **Erklaere mir kurz etwas ueber Robin war so.** — *Robin war so erschöpft von diesem Abenteür, dass ihm, als sie am Lager lagen, die Augen zufielen.*
* **Erklaere mir kurz etwas ueber Herr Abraham packte.** — *Herr Abraham packte ihr Brot, Milch Joghurt und Schokolade in die Tasche.*
* **Erklaere mir kurz etwas ueber Nee da oben.** — *Nee, da oben steht jetzt dieser ganze Gerätekram rum, Arno, und deswegen haben wir kein Licht mehr hier.*
* **Erklaere mir kurz etwas ueber Ja das passt.** — *Ja, das passt ja sehr gut, sonst müsste ich mit dir allein fahren, aber mit der Ina ist das doch viel schöner, g...*
* **Erklaere mir kurz etwas ueber Haus wir sind.** — *Haus, wir sind doch bei wir ham das stehen und jetzt fehlt uns noch der Schluss.*
* **Erklaere mir kurz etwas ueber Leo am besten.** — *Leo, am besten behält man das auch für sich, dass man Feuer entdeckt hat, vielleicht ist jemand so blöd und nimm...*
* **Erklaere mir kurz etwas ueber Februar neunzehn neunundneunzig.** — *Februar neunzehn neunundneunzig und Arno ist ein bisschen krank und sitzt hier am Esszimmertisch und wir schauen...*
* **Erklaere mir kurz etwas ueber Mama hatte nur.** — *Mama hatte nur eine trockene Stelle am Bein, nur gerade die Creme mitgebracht.*
* **Erklaere mir kurz etwas ueber Orts so am.** — *Orts, so am Rande des Sauerlandes, schon im Hessischen, liegt die Edertalsperre.*
* **Erklaere mir kurz etwas ueber Rohr das sind.** — *Rohr, das sind so Rohrkolben, das sind so hohe Pflanzen, die stehe häufig am Ufer.*
* **Erklaere mir kurz etwas ueber Herr Abraham und.** — *Herr Abraham und die anderen Leute im Geschäft fingen an zu lachen.*
* **Erklaere mir kurz etwas ueber Caroline 1 am.** — *Caroline 1. am zweiten 1. November Neunzehnhundertachtundachzig 4. was machst du da mit der Kasette 10..*
* **Erklaere mir kurz etwas ueber Sturm kam auf.** — *Sturm kam auf und das Schiff musste im Hafen der Stadt Charleston Schutz suchen.*
* **Erklaere mir kurz etwas ueber Geschichten hier die.** — *Geschichten. hier. die sind jetzt schön. am Kochen. tue ich dis noch rein 9. so 5. kommst du klar mit den Streifen.*
* **Erklaere mir kurz etwas ueber Simon mach mal.** — *Simon, mach mal bitte die Klappe vom Drucker wieder zu, wir wollen jetzt nichts ausdrucken.*
* **Erklaere mir kurz etwas ueber Schlafen und ich.** — *Schlafen und ich nach die schnarcht er weißt du das ich hatte mir gesagt und sich am Besten und Mario war.*
* **Erklaere mir kurz etwas ueber Kinder die nach.** — *Kinder, die nach zwanzigfacher Aufforderung es immer noch nicht geschafft haben, sich Hausschuhe anzuziehen, den...*
* **Erklaere mir kurz etwas ueber Katzen mögen das.** — *Katzen mögen das nämlich überhaupt gar nicht, am Schwanz gezogen zu werden.*
* **Erklaere mir kurz etwas ueber Lastwagen fahren auf.** — *Lastwagen fahren auf der Straße und auf dem Fluss, ne, auf dem Wasser, da kann man mit dem Schiff fahren und am ...*
* **Erklaere mir kurz etwas ueber Hauptsache es fühlt.** — *Hauptsache es fühlt sich wohl, und es kann schwimmen und wir ham schön großgefüttert.*
* **Erklaere mir kurz etwas ueber Corinna was ham.** — *Corinna, was ham wir denn jetzt noch für ein Baby, ich habe es noch gar nicht gesehen.*
* **Erklaere mir kurz etwas ueber Robin hoffte er.** — *Robin hoffte, er würde eines Tages einsehen, dass Glück und wahrer Reichtum keine Sache des Nehmens, sondern des...*
* **Erklaere mir kurz etwas ueber Nicht Nicht vorne.** — *Nicht Nicht vorne vorne rausgucken, dann geht sie so langsam kaputt, die Lokomotive.*
* **Erklaere mir kurz etwas ueber Christiane du bist.** — *Christiane, du bist dreiundsechzig geboren, ne, am vierten Oktober.*
* **Erklaere mir kurz etwas ueber Ernie wacht am.** — *Ernie wacht am nächsten Morgen auf, guckt aus dem Fenster und sagt.*
* **Erklaere mir kurz etwas ueber Leo entweder baust.** — *Leo, entweder baust du mit am Turm, oder du lässt es bitte jetzt ganz.*
* **Erklaere mir kurz etwas ueber Leo keine Stühle.** — *Leo, keine Stühle draufstellen, das ist zu wackelig, die kippen um und dann ham wir hier einen fürchterlichen Un...*
* **Erklaere mir kurz etwas ueber Mechthild vielleicht aber.** — *Mechthild vielleicht, aber ich weiß nicht, wie oft die jetzt noch am Max_Planck_Institut ist.*
* **Erklaere mir kurz etwas ueber Leo hier ist.** — *Leo, hier ist die Oma am Apparat, und die will dir gratulieren zum Geburtstag.*
* **Erklaere mir kurz etwas ueber Farben die weißen.** — *Farben die weißen und schwarzen Farben ham sich irgendwie miteinander vermischt.*
* **Erklaere mir kurz etwas ueber Und dann ist.** — *Und dann ist auf einmal die Corinna um zwanzig nach sechs im Wohnzimmer am Fußboden eingeschlafen.*
* **Erklaere mir kurz etwas ueber Kai weißt es.** — *Kai, weißt, es, es gewinnt nich immer der, der am meisten Geld hat, sondern der die, derjenige, der die meisten ...*

### 2. PSP-1000 / 1001 Hardware, CFW & Ultimate Suite (25 Unterthemen)
* **Was ist die VFPU in der PlayStation Portable?** — *Hardware-Vektorprozessor für 4D-Matrizen, Skalarprodukte & Q4-KI-Dequantisierung*
* **Warum ist Angebot und Nachfrage wichtig fuer Preise?** — *Ist ein Gut knapp und stark gefragt, steigt der Preis; gibt es ein Ueberangebot bei geringer Nachfrage, sinkt de...*
* **Was ist der Unterschied zwischen Hardware und Software?** — *Hardware sind alle physischen Bauteile wie CPU, Display und Akku; Software sind Programme und Betriebssysteme da...*
* **Was ist der Unterschied zwischen Nordpol und Suedpol?** — *Der Nordpol liegt auf gefrorenem Meereis im Arktischen Ozean; der Suedpol liegt auf dem eisbedeckten Festland-Ko...*
* **Erklaere mir: kontinente erde asien afrika europa amerika australien antarktis** — *Die sieben Kontinente der Erde sind Asien, Afrika, Nordamerika, Suedamerika, Antarktika, Europa und Australien/O...*
* **Erklaere mir: ark 5 cfw custom firmware recovery menue taste** — *ARK-5 Custom Firmware (6.60/6.61): Halte beim Einschalten der PSP die R-Taste gedrueckt, um das Recovery-Menue z...*
* **Erklaere mir: psp fehlercode 80020148 80020321 80410a0b** — *PSP-Fehlercodes: 80020148/80020321 = ISO-Treiber im VSH-Menue auf 'Inferno' stellen. 80410A0B = WLAN-Schalter an...*
* **Erklaere mir kurz und verstaendlich: kontinente erde asien afrika europa amerika australien antarktis** — *Die sieben Kontinente der Erde sind Asien, Afrika, Nordamerika, Suedamerika, Antarktika, Europa und Australien/O...*
* **Erklaere mir kurz und verstaendlich: ark 5 cfw custom firmware homebrew iso plugins** — *ARK-5 ist eine moderne Custom Firmware (CFW) fuer alle PSP-Modelle auf Basis von 6.60/6.61 mit vollem Homebrew-,...*
* **Erklaere mir kurz und verstaendlich: vfpu vektor einheit matrix psp beschleunigung** — *Die VFPU (Vector Floating Point Unit) der PSP berechnet 4x4-Matrizen und Vektoren parallel in Hardware und besch...*
* **Erklaere mir kurz und verstaendlich: memory stick pro duo pfad game homebrew** — *PSP-Homebrew-Programme liegen auf dem Memory Stick unter ms0:/PSP/GAME/<Ordnername>/EBOOT.PBP.*
* **Wie wird das Wetter morgen in meiner Stadt?** — *Da ich komplett offline auf deiner PSP arbeite, habe ich keinen Zugriff auf aktuelle Wetterdaten.*
* **Wie heisst mein Nachbar?** — *Das weiss ich nicht, da ich nur lokal auf deiner PSP laufe und keine persoenlichen Daten ueber andere kenne.*
* **Erklaere mir kurz etwas ueber Wilhelmine pass auf.** — *Wilhelmine, pass auf, nicht mit dem Kopf auf dem Parkett landen, du.*
* **Erklaere mir kurz etwas ueber Papa kann es.** — *Papa kann es nicht mehr ganz machen, das hat der Markus kaputtgemacht.*
* **Erklaere mir kurz etwas ueber Leo und wenn.** — *Leo, und wenn wir es umdrehen und hier den Tunnel raus durchmachen.*
* **Erklaere mir kurz etwas ueber Theaterstraße ich se.** — *Theaterstraße, ich se ja, ach so ja nich, viertausend Mark, vierhundert oh viertausendvierhundert, ich se bezahl...*
* **Erklaere mir kurz etwas ueber Seelachs ist ein.** — *Seelachs ist ein Fisch und ich glaube der will zu dem Marktstand hier gehen.*
* **Erklaere mir kurz etwas ueber Markus hat schon.** — *Markus hat schon den Reis probiert. da brauchen wir gar nicht in die Küche zu gehn 4..*
* **Erklaere mir kurz etwas ueber Petra braucht doch.** — *Petra braucht doch keine Miete zu bezahlen, die hat doch Frei Parken.*
* **Erklaere mir kurz etwas ueber Marieke ich sage.** — *Marieke, ich sage das immer, wenn das falsch herum ist, dann muss man das erst umdrehen, aber wenn die sofort ri...*
* **Erklaere mir kurz etwas ueber Cosima das ist.** — *Cosima, das ist noch keine. siebzehn Mark. neun, und fünfzig, mal schauen, achtzehn.*
* **Erklaere mir kurz etwas ueber Obstsalat könnte ich.** — *Obstsalat könnte ich auch mal wieder machen, wir essen unheimlich viel Quark.*
* **Erklaere mir kurz etwas ueber Vorkommen bevorzugt mäßig.** — *Vorkommen: bevorzugt, mäßig feuchtes Gelände mit gewachsenen der Sonne ausgesetzten Boden, wie Wälder, Schneisen...*
* **Erklaere mir kurz etwas ueber Frau Name das.** — *Frau Name, das kostet siebenundzwanzig Mark und dreiundsechzig Pfennig.*

### 3. Region Oberbayern, Bayern, Alpen & Geografie (148 Unterthemen)
* **Wie lang ist die Burg zu Burghausen?** — *1.051 Meter (längste Burganlage der Welt, sechs Burghöfe über der Salzach)*
* **Wie hoch sind Watzmann und Zugspitze in den Alpen?** — *Zugspitze 2.962 m (höchster Berg Deutschlands), Watzmann 2.713 m*
* **Warum ist der Himmel tagsueber blau?** — *Die Erdatmosphaere streut kurzwelliges blaues Sonnenlicht staerker in alle Richtungen als rotes Licht.*
* **Warum ist der Sonnenuntergang oft rot?** — *Abends legt das Sonnenlicht einen laengeren Weg durch die Atmosphaere zurueck, sodass blaues Licht weggestreut w...*
* **Warum kocht Wasser auf hohen Bergen schneller?** — *Auf Bergen ist der Luftdruck niedriger, sodass Wassermolekuele schon bei rund 85 bis 90 Grad Celsius gasfoermig ...*
* **Wie funktioniert ein Kuehlschrank?** — *Ein Kuehlmittel verdampft im Inneren, entzieht dabei den Lebensmitteln Waerme und gibt diese ueber die Rueckseit...*
* **Warum werden Metalle im Sommer etwas laenger?** — *Bei Waerme schwingen die Atome im Metall staerker und brauchen mehr Platz, weshalb sich Schienen oder Bruecken l...*
* **Warum gefriert salziges Meerwasser schwerer als Suesswasser?** — *Die geloesten Salzionen stoeren die Bildung von Eiskristallen, weshalb Meerwasser erst bei etwa minus 1,9 Grad g...*
* **Warum brennt Holz, aber ein Stein nicht?** — *Holz enthaelt brennbare Kohlenstoffverbindungen, die bei Hitze gasfoermig werden und mit Sauerstoff reagieren; S...*
* **Warum sind Wolken weiss, aber Gewitterwolken dunkel?** — *Duennere Wolken streuen das gesamte Sonnenlicht weiss; sehr hohe, dichte Gewitterwolken lassen kaum noch Licht b...*
* **Wie erklaert man einen schwierigen Sachverhalt verstaendlich?** — *Nutze kurze Saetze, vermeide unnoetige Fachwoerter, beginne mit dem Grundprinzip und nenne ein Alltagsbeispiel.*
* **Was bedeutet Nachhaltigkeit?** — *Nachhaltigkeit heisst, heute nur so viele Ressourcen zu verbrauchen, wie dauerhaft nachwachsen oder ersetzt werd...*
* **Warum war der Buchdruck so wichtig fuer die Menschheit?** — *Gutenbergs Buchdruck um 1450 machte Wissen schnell und guenstig verfuegbar und beschleunigte Bildung und Wissens...*
* **Warum braucht der Mensch Schlaf?** — *Im Schlaf regeneriert der Koerper Zellen, das Immunsystem arbeitet aktiv und das Gehirn festigt Erinnerungen.*
* **Warum ist Fieber oft eine sinnvolle Reaktion des Koerpers?** — *Erhoehte Koerpertemperatur hemmt die Vermehrung vieler Viren und Bakterien und beschleunigt die Arbeit der Abweh...*
* **Warum braucht der Koerper Vitamine und Mineralstoffe?** — *Vitamine und Mineralstoffe steuern Stoffwechsel, Nerven, Knochenbau und Abwehrkraefte, koennen aber meist nicht ...*
* **Warum ist Bewegung im Alltag so gesund?** — *Regelmaessige Bewegung staerkt Herz und Muskeln, verbessert die Durchblutung, baut Stresshormone ab und foerdert...*
* **Wie entstehen Tag und Nacht sowie die Jahreszeiten?** — *Tag und Nacht entstehen durch die Eigendrehung der Erde in 24 Stunden; Jahreszeiten entstehen durch die um 23,5 ...*
* **Warum hat der Mond verschiedene Phasen?** — *Der Mond reflektiert Sonnenlicht. Je nach Stellung zwischen Erde und Sonne sehen wir unterschiedlich viel seiner...*
* **Wie orientiert man sich ohne Kompass in der Natur?** — *Mittags steht die Sonne auf der Nordhalbkugel im Sueden; nachts zeigt die verlaengerte Hinterkante des Grossen W...*
* **Warum gibt es Ebbe und Flut (Gezeiten)?** — *Die Anziehungskraft des Mondes und der Sonne sowie die Erdrotation heben und senken die Wassermassen der Ozeane ...*
* **Was ist die Ozonschicht und wozu schuetzt sie?** — *Die Ozonschicht in der Stratosphaere filtert den Grossteil der gefaehrlichen UV-Strahlung der Sonne heraus und s...*
* **Warum gibt es Schaltjahre?** — *Die Erde braucht fuer einen Umlauf um die Sonne 365 Tage und knapp 6 Stunden. Alle 4 Jahre gleicht ein Schalttag...*
* **Wie entsteht ein Vulkan?** — *Wenn heisses Magma aus dem Erdinneren durch Schwachstellen oder Plattengrenzen in der Erdkruste an die Oberflaec...*
* **Warum schmeckt Essen bei Schnupfen oft fade?** — *Bis zu 80 Prozent unseres Geschmackseindrucks entstehen eigentlich ueber den Geruchssinn, der bei verstopfter Na...*
* **Was ist Photosynthese einfach erklaert?** — *Pflanzen nutzen Sonnenlicht, Wasser und CO2 aus der Luft, um daraus Zucker als Energiequelle zu bauen und Sauers...*
* **Wie merkt man sich die Planeten unseres Sonnensystems?** — *Von der Sonne aus: Merkur, Venus, Erde, Mars, Jupiter, Saturn, Uranus, Neptun (Merksatz: Mein Vater erklaert mir...*
* **Erklaere mir: warum himmel blau streuung licht atmosphaere** — *Der Himmel erscheint blau, weil Molekuele der Erdatmosphaere das kurzwellige blaue Sonnenlicht staerker streuen ...*
* **Erklaere mir: regenbogen entstehung licht brechung tropfen** — *Ein Regenbogen entsteht, wenn Sonnenlicht in schwebenden Wassertropfen gebrochen, reflektiert und in seine Spekt...*
* **Erklaere mir: jahreszeiten entstehung erdachse neigung sonne** — *Die Jahreszeiten entstehen durch die um 23,5 Grad geneigte Erdachse auf ihrem Umlauf um die Sonne, nicht durch d...*
* **Erklaere mir: pareto prinzip 80 20 regel effizienz** — *Das Pareto-Prinzip (80/20-Regel) besagt, dass oft 80 Prozent der Ergebnisse mit 20 Prozent des Gesamtaufwands er...*
* **Erklaere mir: philosophie definition bedeutung weisheit** — *Philosophie (griechisch: Liebe zur Weisheit) untersucht grundlegende Fragen nach Erkenntnis, Wahrheit, Ethik, Lo...*
* **Erklaere mir: kategorischer imperativ kant ethik moral** — *Immanuel Kants Kategorischer Imperativ: Handle nur nach derjenigen Maxime, von der du wollen kannst, dass sie ei...*
* **Erklaere mir: deutschland hauptstadt berlin einwohner bundeslaender** — *Deutschland liegt in Mitteleuropa, hat 16 Bundeslaender, rund 84 Millionen Einwohner und die Hauptstadt Berlin.*
* **Erklaere mir: oesterreich schweiz hauptstadt wien bern** — *Oesterreich hat die Hauptstadt Wien; die Schweiz hat als Bundeshauptstadt Bern.*
* **Erklaere mir: frankreich italien spanien england hauptstadt paris rom madrid london** — *Wichtige europaeische Hauptstaedte: Frankreich (Paris), Italien (Rom), Spanien (Madrid), Grossbritannien (London...*
* **Erklaere mir: usa japan china russland hauptstadt washington tokio peking moskau** — *Wichtige Welt-Hauptstaedte: USA (Washington, D.C.), Japan (Tokio), China (Peking), Russland (Moskau), Brasilien ...*
* **Erklaere mir: mount everest hoechster berg erde himalaya** — *Der Mount Everest im Himalaya ist mit 8.848,86 Metern der hoechste Berg der Erde ueber dem Meeresspiegel.*
* **Erklaere mir: marianengraben tiefster punkt ozean pazifik** — *Der Marianengraben im westlichen Pazifik ist mit rund 11.034 Metern Tiefe die tiefste bekannte Stelle der Weltme...*
* **Erklaere mir: zeitzonen utc new york tokio london sydney zeitverschiebung** — *Zeitzonen (UTC): Deutschland MEZ = UTC+1, London = UTC+0, New York = UTC-5, Los Angeles = UTC-8, Tokio = UTC+9, ...*
* **Erklaere mir: erde planet sonnensystem mond durchmesser** — *Die Erde ist der dritte Planet unseres Sonnensystems, hat einen Durchmesser von rund 12.742 km und einen natuerl...*
* **Erklaere mir: sonnensystem planeten merkur venus mars jupiter saturn** — *Unser Sonnensystem hat acht Planeten: Merkur, Venus, Erde, Mars (Gesteinsplaneten) sowie Jupiter, Saturn, Uranus...*
* **Erklaere mir: sonne stern lichtjahr entfernung milchstrasse** — *Die Sonne ist ein Stern in der Galaxie Milchstrasse. Ihr Licht braucht bis zur Erde rund 8 Minuten und 20 Sekund...*
* **Erklaere mir: mondphasen neumond vollmond zunehmender abnehmender** — *Ein Mondzyklus dauert 29,5 Tage: Neumond -> zunehmender Halbmond -> Vollmond -> abnehmender Halbmond.*
* **Erklaere mir: buchdruck gutenberg erfindung 1450** — *Johannes Gutenberg erfand um 1450 in Mainz den modernen Buchdruck mit beweglichen Metalllettern.*
* **Erklaere mir: notruf nummer feuerwehr rettungsdienst polizei 112 110** — *In Deutschland und ganz Europa gilt der Notruf 112 fuer Feuerwehr und Rettungsdienst sowie 110 fuer die Polizei....*
* **Erklaere mir: himmelsrichtung kompass sonne uhr polarstern orientierung** — *Orientierung ohne Kompass: Auf der Nordhalbkugel steht die Sonne mittags im Sueden. Nachts zeigt das Sternbild G...*
* **Erklaere mir: warndreieck abstand autobahn landstrasse innerorts panne** — *Pannen-Absicherung: Warnblinker an, Warnweste anziehen. Warndreieck aufstellen: Innerorts 50 m, Landstrasse 100 ...*
* **Erklaere mir kurz und verstaendlich: warum himmel blau streuung licht atmosphaere** — *Der Himmel erscheint blau, weil Molekuele der Erdatmosphaere das kurzwellige blaue Sonnenlicht staerker streuen ...*
* **Erklaere mir kurz und verstaendlich: regenbogen entstehung licht brechung tropfen** — *Ein Regenbogen entsteht, wenn Sonnenlicht in schwebenden Wassertropfen gebrochen, reflektiert und in seine Spekt...*
* **Erklaere mir kurz und verstaendlich: jahreszeiten entstehung erdachse neigung sonne** — *Die Jahreszeiten entstehen durch die um 23,5 Grad geneigte Erdachse auf ihrem Umlauf um die Sonne, nicht durch d...*
* **Erklaere mir kurz und verstaendlich: erde planet sonnensystem mond durchmesser** — *Die Erde ist der dritte Planet unseres Sonnensystems, hat einen Durchmesser von rund 12.742 km und einen natuerl...*
* **Erklaere mir kurz und verstaendlich: sonnensystem planeten merkur venus mars jupiter saturn** — *Unser Sonnensystem hat acht Planeten: Merkur, Venus, Erde, Mars (Gesteinsplaneten) sowie Jupiter, Saturn, Uranus...*
* **Erklaere mir kurz und verstaendlich: deutschland hauptstadt berlin einwohner bundeslaender** — *Deutschland liegt in Mitteleuropa, hat 16 Bundeslaender, rund 84 Millionen Einwohner und die Hauptstadt Berlin.*
* **Erklaere mir kurz und verstaendlich: oesterreich schweiz hauptstadt wien bern** — *Oesterreich hat die Hauptstadt Wien; die Schweiz hat als Bundeshauptstadt (Bundesstadt) Bern.*
* **Erklaere mir kurz und verstaendlich: frankreich italien spanien england hauptstadt paris rom madrid london** — *Wichtige europaeische Hauptstaedte: Frankreich (Paris), Italien (Rom), Spanien (Madrid), Grossbritannien (London...*
* **Erklaere mir kurz und verstaendlich: usa japan china russland hauptstadt washington tokio peking moskau** — *Wichtige Welt-Hauptstaedte: USA (Washington, D.C.), Japan (Tokio), China (Peking), Russland (Moskau), Brasilien ...*
* **Erklaere mir kurz und verstaendlich: mount everest hoechster berg erde himalaya** — *Der Mount Everest im Himalaya ist mit 8.848,86 Metern der hoechste Berg der Erde ueber dem Meeresspiegel.*
* **Erklaere mir kurz und verstaendlich: marianengraben tiefster punkt ozean pazifik** — *Der Marianengraben im westlichen Pazifik ist mit rund 11.034 Metern Tiefe die tiefste bekannte Stelle der Weltme...*
* **Erklaere mir kurz und verstaendlich: buchdruck gutenberg erfindung 1450** — *Johannes Gutenberg erfand um 1450 in Mainz den modernen Buchdruck mit beweglichen Metalllettern und revolutionie...*
* **Erklaere mir kurz und verstaendlich: philosophie definition bedeutung weisheit** — *Philosophie (griechisch: Liebe zur Weisheit) untersucht grundlegende Fragen nach Erkenntnis, Wahrheit, Ethik, Lo...*
* **Erklaere mir kurz und verstaendlich: notruf nummer feuerwehr rettungsdienst polizei 112 110** — *In Deutschland und Europa gilt der Notruf 112 fuer Feuerwehr und Rettungsdienst sowie 110 fuer die Polizei.*
* **Erklaere mir kurz und verstaendlich: herzdruckmassage wiederbelebung reanimation 30 2** — *Bei Atemstillstand sofort 112 waehlen und mit der Herzdruckmassage beginnen: 30-mal kraeftig in die Brustmitte d...*
* **Erklaere mir kurz und verstaendlich: kochen temperatur kochendes wasser nudeln reis** — *Wasser kocht auf Meereshoehe bei 100 Grad Celsius. Nudeln kochen je nach Sorte 8 bis 11 Minuten in sprudelndem S...*
* **Erklaere mir kurz etwas ueber Leo ich hole.** — *Leo, ich hole uns mal den Mond her, dann können wir bequem sitzen, hm.*
* **Erklaere mir kurz etwas ueber Elbe hieß doch.** — *Elbe hieß doch gestern auch schon der Fluss, oder nicht, vorgestern oder irgendwann.*
* **Erklaere mir kurz etwas ueber Deutschland ist ganz.** — *Deutschland ist ganz schön groß, aber wir sind jetzt auch in Deutschland.*
* **Erklaere mir kurz etwas ueber Leo weißt du.** — *Leo, weißt du, das ist ein berühmter Fluss, der durch Paris fließt, das ist die Seine.*
* **Erklaere mir kurz etwas ueber Leo da kann.** — *Leo, da kann man nicht richtig was daraus vorlesen, das ist ein Lexikon, da passiert nicht so wahnsinnig viel drin.*
* **Erklaere mir kurz etwas ueber Flächentreue bedeutet dass.** — *Flächentreue bedeutet, dass man die Fläche der dieses Kontinents oder dieses Landes, so darstellen möchte, wie e...*
* **Erklaere mir kurz etwas ueber Winkeltreue bedeutet dass.** — *Winkeltreue bedeutet, dass man die Erde und Kontinent so darstellt, dass man die Krümmung der Erdkugel mit berüc...*
* **Erklaere mir kurz etwas ueber Nürnberg ist doch.** — *Nürnberg ist doch kein fernes Dorf, Nürnberg ist doch auch Großstadt.*
* **Erklaere mir kurz etwas ueber Leo bitte schmeiße.** — *Leo, bitte schmeiße nicht mit den Sachen durch die Gegend, sonst werde ich echt sauer.*
* **Erklaere mir kurz etwas ueber Corinna ich kann.** — *Corinna, ich kann dich gar nicht verstehen, du sprichst so leise jetzt.*
* **Erklaere mir kurz etwas ueber Katzen können bis.** — *Katzen können bis achtundzwanzig Jahre alt werden, aber das ist relativ selten.*
* **Erklaere mir kurz etwas ueber Leo hat jetzt.** — *Leo hat jetzt auch keine Lust, wir werden die Aufnahmen auf heute Nachmittag verlegen.*
* **Erklaere mir kurz etwas ueber Fluss oder eben.** — *Fluss oder eben von dem Trog den wir da haben auf dem Bauernhaus 5..*
* **Erklaere mir kurz etwas ueber Die Kufen hier.** — *Die Kufen hier, die Dinger auf denen der Hubschrauber landen soll.*
* **Erklaere mir kurz etwas ueber Leo wir unterbrechen.** — *Leo, wir unterbrechen mal, es hat keinen Sinn mit der Wilhelmine.*
* **Erklaere mir kurz etwas ueber Leo ich werde.** — *Leo, ich werde dir keine Hausschuhe mehr kaufen, wenn du sie nicht mehr anziehst.*
* **Erklaere mir kurz etwas ueber Dann Dann müssen.** — *Dann Dann müssen werden wir wir sie jetzt mal ihn wieder wieder rausholen.*
* **Erklaere mir kurz etwas ueber Weißt du wenn.** — *Weißt du, wenn es so geschneit wird wie jetzt, dann müssen ja die Straßen geräumt werden.*
* **Erklaere mir kurz etwas ueber Corinna sag mal.** — *Corinna, sag mal gestern Abend hast du Pinguin, das hat mir so gut gefallen.*
* **Erklaere mir kurz etwas ueber Leo aber das.** — *Leo, aber das ist doch unser Schloss, das ist ja überhaupt kein Bahnübergang.*
* **Erklaere mir kurz etwas ueber Sand mit mit.** — *Sand mit mit Matsch Matsch, ich hab Matsch gemacht mit Erde und dann war das so eine braune Pampe.*
* **Erklaere mir kurz etwas ueber Leo bitte keinen.** — *Leo bitte keinen Blödsinn machen, wenn es sich irgendwie vermeiden lässt.*
* **Erklaere mir kurz etwas ueber Nilpferde sind ganz.** — *Nilpferde sind ganz friedliche Tiere, die essen ein_bisschen Heu glaube ich.*
* **Erklaere mir kurz etwas ueber Zebra darfst aber.** — *Zebra, darfst aber keine Pferdeköttelchen Zebraköttelchen dahin machen in den Zug.*
* **Erklaere mir kurz etwas ueber Frau Klassenlehrerin das.** — *Frau Klassenlehrerin, das Loch muß man nicht so tief in die Erde machen.*
* **Erklaere mir kurz etwas ueber Corinna wenn du.** — *Corinna, wenn du das so weiter machst in deinem Leben, dann wirst du ganz schön rund, weißt du.*
* **Erklaere mir kurz etwas ueber Papa hat ja.** — *Papa hat ja auch mal früher ein Hut gehabt, kannst dich an den erinnern, der hieß Red_Devil.*
* **Erklaere mir kurz etwas ueber Corinna willst du.** — *Corinna, willst du mir nicht verraten, was du dir gewünscht hast.*
* **Erklaere mir kurz etwas ueber Leo im tiefsten.** — *Leo. im tiefsten Inneren bist du halt doch auch ein kleiner Schwabe, da kommen dir solche Worte einfach über die...*
* **Erklaere mir kurz etwas ueber Haifische gibt es.** — *Haifische gibt es im Meer aber nicht so in kleinen Seen, da sind die eher selten.*
* **Erklaere mir kurz etwas ueber Planetarium das ist.** — *Planetarium, das ist etwas, wo einem was über Sterne gezeigt wird.*
* **Erklaere mir kurz etwas ueber Mensch wenn die.** — *Mensch, wenn die wenn die großen Leute so blöd werden, dann wird 's immer schlimm.*
* **Erklaere mir kurz etwas ueber Tunnel der Tunnel.** — *Tunnel, der Tunnel muss größer gemacht werden, da müssen wir noch was Anderes suchen.*
* **Erklaere mir kurz etwas ueber Schlammstreifen laufen durch.** — *Schlammstreifen laufen durch sein Gesicht über die Nase über die Backe übers Kinn.*
* **Erklaere mir kurz etwas ueber Souvenir ist eine.** — *Souvenir ist eine Erinnerung, du hast zum Beispiel Echse als Erinnerung aus Italien.*
* **Erklaere mir kurz etwas ueber Tiger kann nichts.** — *Tiger kann nichts mehr anstellen, er muss unbedingt dieses Halsband loswerden.*
* **Erklaere mir kurz etwas ueber Wilhelmine wo sind.** — *Wilhelmine, wo sind all deine Schnullers, ich werde wahnsinnig, wirklich.*
* **Erklaere mir kurz etwas ueber Leo das erinnert.** — *Leo, das erinnert mich daran, dass wir noch mit dir noch Fußgymnastik immer machen müssen.*
* **Erklaere mir kurz etwas ueber ICE aus Finnland.** — *ICE aus Finnland, ja genau, völlig richtig, ein ICE aus Finnland, Leo.*
* **Erklaere mir kurz etwas ueber Andreas die Toiletten.** — *Andreas, die Toiletten von innen benutzen, nicht außen über den Schulhof gehen.*
* **Erklaere mir kurz etwas ueber Mädchen die haben.** — *Mädchen, die haben doch immer schon Zöpfe, wenn se geboren werden.*
* **Erklaere mir kurz etwas ueber Corinna wenn de.** — *Corinna, wenn de jetzt da drauf platschst, ist wieder alles kaputt.*
* **Erklaere mir kurz etwas ueber Leo so sieht.** — *Leo, so sieht der Mond aus, wenn Neumond ist, dann ist es einfach ganz dunkel.*
* **Erklaere mir kurz etwas ueber Stefan mer versteht.** — *Stefan, mer versteht doch kein Wort von der Corinna, wir wollen wirklich mal ein was von der hören.*
* **Erklaere mir kurz etwas ueber Prost 5 mir.** — *Prost 5. mir schmeckt das ehrlich gestanden nicht so wahnsinnig gut 2..*
* **Erklaere mir kurz etwas ueber Wie fein haben.** — *Wie fein haben wir die Straße, fliegt der auf den Mond, und wir sind bald.*
* **Erklaere mir kurz etwas ueber Minnelaos der König.** — *Minnelaos, der König von Sparta, und seine Verwandten und Verbündeten wollten sie zurück holen.*
* **Erklaere mir kurz etwas ueber Mensch Corinna wenn.** — *Mensch Corinna, wenn du Ostern so Wetter hättest, meinst da kommt der Osterhase überhaupt, wenn es so regnet.*
* **Erklaere mir kurz etwas ueber Leo warte ja.** — *Leo warte, ja ja ja ich weiß, jetzt krieg keine Krise, Leo, wir werden das kriegen kriegen.*
* **Erklaere mir kurz etwas ueber Leo hör auf.** — *Leo, hör auf, rumzuzetern, ich weiß nicht genau, wie eine Flussbrücke gebaut wird.*
* **Erklaere mir kurz etwas ueber Leo was mich.** — *Leo, was mich daran erinnert, dass ich mich tatsächlich mal um das Abendbrot kümmern sollte, hm.*
* **Erklaere mir kurz etwas ueber Mama baut mal.** — *Mama baut mal eine Rutsche, da kann ruhig noch ein bisschen mehr dran, die kann ruhig noch ein bisschen steiler ...*
* **Erklaere mir kurz etwas ueber Marieke ich glaube.** — *Marieke, ich glaube die Pferde möchten nach draußen auf die Koppel.*
* **Erklaere mir kurz etwas ueber Marieke bevor du.** — *Marieke, bevor du das Spiel einräumst, musst du erst das Puzzle ausräumen, das hat sonst gar keinen Sinn.*
* **Erklaere mir kurz etwas ueber Finnland Leo da.** — *Finnland, Leo, da fahren gar keine Züge, das ist nur ein Förderband für dieses Gepäck, hm.*
* **Erklaere mir kurz etwas ueber Leo aber pass.** — *Leo, aber pass auf hier mit dem Oberschenkel, der tut nämlich immer noch Hölle weh, ich glaube, da werde ich mor...*
* **Erklaere mir kurz etwas ueber Leo mach mal.** — *Leo, mach mal zu, sonst gewinnt die Mechthild, das wollen wir doch nicht.*
* **Erklaere mir kurz etwas ueber Katzen können zwanzig.** — *Katzen können zwanzig Jahre alt werden, wenn sie nicht krank werden.*
* **Erklaere mir kurz etwas ueber Leo Leo wenn.** — *Leo Leo, wenn du es jetzt haben willst, dann werden wir es nie mehr zusammenbringen.*
* **Erklaere mir kurz etwas ueber Corinna heult die.** — *Corinna heult, die hat gerade die Buntstifte auf den Boden geschmissen.*
* **Erklaere mir kurz etwas ueber Finnland ist auch.** — *Finnland ist auch ziemlich weit weg, nicht so weit weg wie China, aber auch schon ziemlich weit.*
* **Erklaere mir kurz etwas ueber Landschildkröten muss ich.** — *Landschildkröten, muss ich auch nochmal nach der genauen Anleitung gucken.*
* **Erklaere mir kurz etwas ueber Corinna kannst du.** — *Corinna, kannst du noch ein bisschen bisschen weiter reinrücken, dahinten zu deinem Blatt da gehen, das ist für ...*
* **Erklaere mir kurz etwas ueber Applaus Applaus Corinna.** — *Applaus Applaus, Corinna klatscht, die Künstler stehen da, verneigen sich noch sehr grazioes, es war ganz wunder...*
* **Erklaere mir kurz etwas ueber Mensch immer immer.** — *Mensch, immer immer sagt ihr, wann ich gepuzzelt werden soll, jetzt will ich mal nicht gepuzzelt werden.*
* **Erklaere mir kurz etwas ueber Vögel sie werden.** — *Vögel, sie werden jetzt wach aus dem Winterschlaf, unsere Bienen die fliegen auch schon bei schönem Wetter.*
* **Erklaere mir kurz etwas ueber Corinna das kannst.** — *Corinna, das kannst du denn mal auch kaufen, so einen Film und dann auch entwickeln lassen.*
* **Erklaere mir kurz etwas ueber Entschuldigung unter der.** — *Entschuldigung, unter der Zimmerdecke meinte ich, nicht unter der Wolldecke.*
* **Erklaere mir kurz etwas ueber Arni je schneller.** — *Arni, je schneller du einräumst, desto schneller können wir mit dem anderen Spiel beginnen.*
* **Erklaere mir kurz etwas ueber AlexanderderGroße Mosaik zwei.** — *Alexander_der_Große, Mosaik, zwei hundert elf, zwei hundert zwei und zwanzig, mal schauen.*
* **Erklaere mir kurz etwas ueber Berge werden wir.** — *Berge werden wir da nicht sehen, befürchte ich, Leo, Berge werden wir da nicht sehen.*
* **Erklaere mir kurz etwas ueber Leo ist mit.** — *Leo ist mit im Wohnzimmer, wir sind gerade ein_bisschen beim Kisten packen und,, ich werde aber trotzdem weiter ...*
* **Erklaere mir kurz etwas ueber Leo die haben.** — *Leo, die haben ja innen drin ein kleinen Handstaubsauger drin in dem Hof.*
* **Erklaere mir kurz etwas ueber Dann werden wir.** — *Dann werden wir so gerade zwischendrin, wenn wir das noch schaffen.*
* **Erklaere mir kurz etwas ueber Leo du machst.** — *Leo, du machst morgen beim Turnen mit, sonst werde ich echt sauer.*
* **Erklaere mir kurz etwas ueber Beine werden braun.** — *Beine werden braun, weil wir jetzt nicht mehr genügend orange haben.*
* **Erklaere mir kurz etwas ueber Heike muss auch.** — *Heike muss auch arbeiten, mit der werde ich nachher noch telefonieren.*
* **Erklaere mir kurz etwas ueber Pferde im Stall.** — *Pferde im Stall, aber alle acht Pferde mit den Reitern drauf, das ist eine Kavalkade.*
* **Erklaere mir kurz etwas ueber Caroline hat gesagt.** — *Caroline hat gesagt hinnelegt als Aufforderung und ausserdem Bett liegen Mammi.*
* **Erklaere mir kurz etwas ueber Karte nicht passt.** — *Karte nicht passt, wird sie wieder verdeckt auf den Platz zurück gelegt.*
* **Erklaere mir kurz etwas ueber Mais wird aus.** — *Mais wird aus Grieß gemacht, nein, Nudeln werden aus Grieß gemacht, Leo.*
* **Erklaere mir kurz etwas ueber Corinna wenn ich.** — *Corinna, wenn ich mein das Bild von dir in www angucke, und die dich jetzt angucke, da muss ich sagen, du hast d...*
* **Erklaere mir kurz etwas ueber Leo ziehst du.** — *Leo, ziehst du jetzt mal bitte Hausschuhe an oder soll das wieder Thema der gesamten Tonbandaufnahme werden, zie...*
* **Erklaere mir kurz etwas ueber Meerschweinchen haben übrigens.** — *Meerschweinchen haben übrigens keinen langen Schwanz, die haben nur so einen kleinen Schwanz.*

### 4. Physik, Chemie, Biologie & Astronomie (75 Unterthemen)
* **Warum schwimmt Eis auf Wasser?** — *Wasser dehnt sich beim Gefrieren zu Eis aus, wodurch Eis leichter als fluessiges Wasser ist und oben schwimmt.*
* **Was ist der Unterschied zwischen Waerme und Temperatur?** — *Temperatur misst die Teilchenbewegung in Grad; Waerme ist die gesamte Energie, die zwischen Koerpern uebertragen...*
* **Warum streut man im Winter Salz auf vereiste Strassen?** — *Salz senkt den Gefrierpunkt von Wasser auf bis zu minus 21 Grad Celsius, wodurch das Eis schmilzt.*
* **Warum schwitzt der Mensch bei Hitze oder Sport?** — *Beim Verdunsten von Schweiss auf der Haut wird dem Koerper Waerme entzogen (Verdunstungskaelte), was vor Ueberhi...*
* **Wie funktioniert ein Regenschirm oder eine Gore-Tex-Jacke?** — *Feine Poren sind kleiner als Wassertropfen, aber groesser als Wasserdampf, sodass Regen draussen bleibt und Schw...*
* **Warum dreht sich ein Kreisel ohne umzufallen?** — *Durch die schnelle Drehung entsteht ein Drehimpuls, der die Drehachse stabilisiert und der Schwerkraft entgegenw...*
* **Wie funktioniert ein Thermometer?** — *Eine Fluessigkeit oder ein Sensor dehnt sich bei Waerme gleichmaessig aus und zeigt so die genaue Temperatur an.*
* **Warum ist Quellenkritik wichtig?** — *Quellenkritik prueft, wer eine Information wann und mit welcher Absicht veroeffentlicht hat, um Irrtuemer zu ver...*
* **Wie funktioniert eine Mikrowelle?** — *Mikrowellen versetzen Wassermolekuele in Lebensmitteln in schnelle Schwingung; durch diese Reibung entsteht Waerme.*
* **Warum muss man regelmaessig Wasser trinken?** — *Der Koerper besteht zu rund 60 Prozent aus Wasser und benoetigt es fuer Kreislauf, Temperaturregelung und Stoffw...*
* **Was ist der Unterschied zwischen Viren und Bakterien?** — *Bakterien sind eigene lebende Zellen (Antibiotika wirken nur gegen sie). Viren sind viel kleiner und brauchen Wi...*
* **Warum ist der Regenwald so wichtig fuer das Weltklima?** — *Tropische Regenwaelder speichern riesige Mengen Kohlendioxid (CO2), produzieren Sauerstoff und stabilisieren den...*
* **Was ist ein Lichtjahr?** — *Ein Lichtjahr ist kein Zeitmass, sondern die Strecke, die Licht in einem Jahr zuruecklegt: rund 9,46 Billionen K...*
* **Erklaere mir: warum wasser gefriert eis 0 grad dichte schwimmt** — *Wasser gefriert bei 0 Grad Celsius zu Eis. Dabei dehnt es sich aus und hat eine geringere Dichte als fluessiges ...*
* **Erklaere mir: reibung energie waerme bremse physik** — *Reibung wandelt Bewegungsenergie in Waermeenergie um. Ohne Reibung koennte weder ein Auto bremsen noch ein Mensc...*
* **Erklaere mir: lichtgeschwindigkeit vakuum physik meter sekunde** — *Die Lichtgeschwindigkeit im Vakuum betraegt exakt 299.792.458 Meter pro Sekunde (rund 300.000 km/s).*
* **Erklaere mir: atom aufbau protonen neutronen elektronen kern** — *Ein Atom besteht aus einem positiv geladenen Atomkern (Protonen und Neutronen) und einer Huelle aus negativ gela...*
* **Erklaere mir: periodensystem elemente wasserstoff sauerstoff kohlenstoff gold eisen** — *Wichtige chemische Elemente: H = Wasserstoff (1), C = Kohlenstoff (6), N = Stickstoff (7), O = Sauerstoff (8), F...*
* **Erklaere mir: ph wert saeure base neutral wasser** — *Die pH-Skala reicht von 0 bis 14: pH 7 ist neutral (reines Wasser), unter 7 ist sauer (z.B. Zitronensaft pH 2), ...*
* **Erklaere mir: photosynthese pflanzen sauerstoff co2 licht** — *Bei der Photosynthese wandeln Pflanzen mithilfe von Lichtenergie und Chlorophyll Kohlendioxid (CO2) und Wasser i...*
* **Erklaere mir: dna genetik erbgut chromosomen zelle** — *Die DNA (Desoxyribonukleinsaeure) ist der Traeger der Erbinformation in allen Lebewesen und hat die Form einer D...*
* **Erklaere mir: vitamine naehrstoffe wasser trinken gesundheit** — *Ein Erwachsener benoetigt taeglich rund 1,5 bis 2 Liter Wasser sowie ausgewogene Kohlenhydrate, Eiweisse, gesund...*
* **Erklaere mir: relativitaetstheorie albert einstein physik** — *Albert Einstein formulierte 1905 die Spezielle und 1915 die Allgemeine Relativitaetstheorie sowie E = m * c^2.*
* **Erklaere mir: verbrennung erste hilfe kuehlen wasser brandwunde** — *Verbrennungen sofort maximal 10 Minuten mit handwarmem Leitungswasser kuehlen (kein Eis!), danach keimfrei abdec...*
* **Erklaere mir: wasser aufbereiten abkochen filtern outdoor** — *Outdoor-Wasseraufbereitung: Klares Wasser durch Stoff vorfiltern und mindestens 3 Minuten sprudelnd abkochen, um...*
* **Erklaere mir: kochen garzeiten eier nudeln reis kartoffeln** — *Garzeiten: Eier weich 5-6 Min, hart 9-10 Min; Nudeln 8-11 Min; Reis 15-20 Min; Kartoffeln 20-25 Min in kochendem...*
* **Erklaere mir: flecken entfernen rotwein kaffee blut fett** — *Flecken-Tipps: Blut immer nur mit kaltem Wasser auswaschen; Fett mit Spuelmittel vorbehandeln; Rotwein sofort mi...*
* **Erklaere mir: warnleuchten auto rot gelb oeldruck batterie motor** — *Auto-Warnleuchten: ROT (Oeldruck, Kuehlwasser, Bremse, Batterie) = sofort sicher anhalten! GELB (Motorkontrolle,...*
* **Erklaere mir kurz und verstaendlich: warum wasser gefriert eis 0 grad dichte** — *Wasser gefriert bei 0 Grad Celsius unter Normaldruck zu Eis. Dabei dehnt es sich aus und hat eine geringere Dich...*
* **Erklaere mir kurz und verstaendlich: lichtgeschwindigkeit vakuum physik meter sekunde** — *Die Lichtgeschwindigkeit im Vakuum betraegt exakt 299.792.458 Meter pro Sekunde (rund 300.000 km/s). Schneller k...*
* **Erklaere mir kurz und verstaendlich: photosynthese pflanzen sauerstoff co2 licht** — *Bei der Photosynthese wandeln Pflanzen mithilfe von Lichtenergie und Chlorophyll Kohlendioxid (CO2) und Wasser i...*
* **Erklaere mir kurz und verstaendlich: atom aufbau protonen neutronen elektronen kern** — *Ein Atom besteht aus einem positiv geladenen Atomkern (Protonen und Neutronen) und einer Huelle aus negativ gela...*
* **Erklaere mir kurz und verstaendlich: dna genetik erbgut chromosomen zelle** — *Die DNA (Desoxyribonukleinsaeure) ist der Traeger der Erbinformation in allen Lebewesen und hat die Form einer D...*
* **Erklaere mir kurz und verstaendlich: relativitaetstheorie albert einstein physik** — *Albert Einstein formulierte 1905 die Spezielle und 1915 die Allgemeine Relativitaetstheorie sowie die beruehmte ...*
* **Erklaere mir kurz und verstaendlich: vitamine naehrstoffe wasser trinken gesundheit** — *Ein Erwachsener benoetigt taeglich etwa 1,5 bis 2 Liter Wasser sowie ausgewogene Kohlenhydrate, Eiweisse, gesund...*
* **Wer hat gestern das Fussballspiel gewonnen?** — *Ich bin ein Offline-Assistent ohne Internetverbindung und kenne keine aktuellen Sportergebnisse.*
* **Erklaere mir kurz etwas ueber Simon hatte ja.** — *Simon hatte ja gestern noch welche in die Heizung runterpurzeln lassen.*
* **Erklaere mir kurz etwas ueber Krebse Krustentiere etwa.** — *Krebse, Krustentiere. etwa. fünfundzwanzigtausend Arten umfassende Klasse der. Gliederfüßler.*
* **Erklaere mir kurz etwas ueber Schweinchen sind sehr.** — *Schweinchen sind sehr sensible Tierchen, auch wenn sie gar nicht so aussehen.*
* **Erklaere mir kurz etwas ueber Mama macht s.** — *Mama macht 's Licht aus und ihr beide macht mit Schwung in 's Bett.*
* **Erklaere mir kurz etwas ueber Marieke du hattest.** — *Marieke, du hattest doch gestern die Rassel, die kannst du doch benutzen.*
* **Erklaere mir kurz etwas ueber Giraffen sind ja.** — *Giraffen sind ja auch lustige Tiere, finde ich, mit ihren langen Beinen.*
* **Erklaere mir kurz etwas ueber Leo die kannst.** — *Leo, die kannst du mal angucken, die Wasserkarte, die ist noch ziemlich unzerreißbar.*
* **Erklaere mir kurz etwas ueber Oma und Opa.** — *Oma und Opa haben noch einen ganz alten Weihnachtsstern zuhause, Leo.*
* **Erklaere mir kurz etwas ueber Fische leben im.** — *Fische leben im Wasser, die Robbe lebt im Wasser, das Krokodil lebt im Wasser.*
* **Erklaere mir kurz etwas ueber Tiger das hat.** — *Tiger, das hat gestern der www gemacht, das hat ihm viel Spaß gemacht.*
* **Erklaere mir kurz etwas ueber Pauline wenn du.** — *Pauline, wenn du beschließt, dass du fertig bist mit Wasserfarbe, dann gehst de mal in eine kleine andere Ecke.*
* **Erklaere mir kurz etwas ueber Monchen ich glaube.** — *Monchen, ich glaube wir müßen nach dem Blumentopfeinpflanzen die Hände noch waschen.*
* **Erklaere mir kurz etwas ueber Leo die Giraffe.** — *Leo, die Giraffe ist ja eigentlich ein komisches Tier, das hat ja sowohl Hörner als auch Ohren.*
* **Erklaere mir kurz etwas ueber Apfelsalz oder Milch.** — *Apfelsalz oder Milch oder man kann auch Bier damit transportieren.*
* **Erklaere mir kurz etwas ueber Monchen erst mal.** — *Monchen, erst mal en bißchen Wasser auf die Zahnbürste draufmachen.*
* **Erklaere mir kurz etwas ueber Leo hat ziemlich.** — *Leo hat ziemlich laut rumlamentiert und wollte nach fünf Minuten wieder raus.*
* **Erklaere mir kurz etwas ueber Maria das würd.** — *Maria, das würd ich gerne machen weil se da gestern, wie ich das gemacht hab alle möglichen Personalpronomina ge...*
* **Erklaere mir kurz etwas ueber Quatsch sagte die.** — *Quatsch, sagte die Plötze, wie kannst du ein Frosch sein, wenn du doch noch gestern ein Fisch gewesen bist, gena...*
* **Erklaere mir kurz etwas ueber Leo beim letzten.** — *Leo, beim letzten Mal hat das doch ziemlich gut geklappt mit der Sternform.*
* **Erklaere mir kurz etwas ueber Tiere müssen sich.** — *Tiere müssen sich nicht anziehen, die haben ein Fell, eigentlich.*
* **Erklaere mir kurz etwas ueber Leo das packst.** — *Leo, das packst du nicht ein, das ist Papas Rücklicht, das ist kein Geschenk für ihn, das gehört ihm.*
* **Erklaere mir kurz etwas ueber Cosima Tante und.** — *Cosima, Tante und Onkel fanden, dass dies ein ganz besonderer Besuch im Zoo war, denn nun wussten sie, wie sehr ...*
* **Erklaere mir kurz etwas ueber Wasser hole mal.** — *Wasser, hole mal ein bisschen Wasser in der Schüssel, dann machen wir das gleich.*
* **Erklaere mir kurz etwas ueber Mäuselein gestern hast.** — *Mäuselein, gestern hast du mal zweimal wieder nicht dran gedacht.*
* **Erklaere mir kurz etwas ueber Leo aber ich.** — *Leo, aber ich muss glaube ich gerade nochmal ein_bisschen Wasser für dich holen.*
* **Erklaere mir kurz etwas ueber Wasser friert bei.** — *Wasser friert bei null Grad das wäre ein zweiter Satz den wir noch schreiben könnten.*
* **Erklaere mir kurz etwas ueber Herzschlag Atmung und.** — *Herzschlag, Atmung und Stoffwechsel sind gedrosselt, die Körpertemperatur fällt von sieben und dreißig Grad auf ...*
* **Erklaere mir kurz etwas ueber Sven wenn man.** — *Sven, wenn man zusammen spielt, dann muss man auch die Vorstellungen von den anderen akzeptieren, sonst macht da...*
* **Erklaere mir kurz etwas ueber Leo bitte nein.** — *Leo bitte, nein, wenn du was trinken willst, gib Bescheid, aber nimm dir bitte nicht das Wasser, das Pipi_Wasser.*
* **Erklaere mir kurz etwas ueber Nashorn ist nicht.** — *Nashorn ist nicht so gern im Wasser. des Nashorn ist lieber im Sand 7..*
* **Erklaere mir kurz etwas ueber Saturn besteht aus.** — *Saturn besteht aus chemischen Stoffen, die leichter sind als Wasser.*
* **Erklaere mir kurz etwas ueber Kerstin trink n.** — *Kerstin, trink 'n Schluck Wasser nur, damit der Hunger net vergeht.*
* **Erklaere mir kurz etwas ueber Elefanten sind glaube.** — *Elefanten sind, glaube ich, ganz vergnügt und geschickt im Wasser denen macht das gar nichts aus.*
* **Erklaere mir kurz etwas ueber Licht hier ist.** — *Licht, hier ist es wieder schön, aber jetzt möchte ich zum Leo zurück.*
* **Erklaere mir kurz etwas ueber Leo such mal.** — *Leo, such mal hier. das kleine Tier zu der Ziege und steck die zusammen.*
* **Erklaere mir kurz etwas ueber Leo bis Ostern.** — *Leo, bis Ostern musst du noch ein wichtiges Wort lernen, Maultaschen.*
* **Erklaere mir kurz etwas ueber Mama wischt hier.** — *Mama wischt hier noch ab und dann ist fertig mit Blumen einpflanzen.*
* **Erklaere mir kurz etwas ueber Raupen sind Tiere.** — *Raupen sind. Tiere. und auch solche. die nennt man auch Raupe 1..*
* **Erklaere mir kurz etwas ueber Rentier nicht Leo.** — *Rentier nicht, Leo, Rentiere gibt es hier nicht so viel, Leo, aber Hirsche und Rotwild ist hier.*

### 5. Informatik, KI, Mathematik & Technik (41 Unterthemen)
* **Warum hat ein Flugzeug Tragfluegel?** — *Durch Form und Anstellwinkel der Fluegel wird Luft nach unten abgelenkt und es entsteht ein Druckunterschied, de...*
* **Was bedeutet das Pareto-Prinzip (80/20-Regel)?** — *Oft lassen sich 80 Prozent eines Ergebnisses mit den wichtigsten 20 Prozent des Aufwands erzielen.*
* **Was ist eine IP-Adresse im Netzwerk?** — *Eine IP-Adresse ist eine eindeutige digitale Adresse fuer jedes Geraet im Netzwerk, damit Datenpakete den richti...*
* **Was ist der Unterschied zwischen WLAN und Bluetooth?** — *WLAN verbindet Geraete mit hoher Datenrate ueber Router mit dem Netzwerk; Bluetooth verbindet Zubehoer direkt au...*
* **Was ist ein Algorithmus?** — *Ein Algorithmus ist eine eindeutige, schrittweise Handlungsanweisung zur Loesung eines Problems oder einer Berec...*
* **Was bedeutet der Begriff Kuenstliche Intelligenz?** — *Kuenstliche Intelligenz bezeichnet Systeme, die aus Daten Muster lernen und dadurch Sprache verstehen, Fragen be...*
* **Wie funktioniert ein QR-Code?** — *Ein QR-Code speichert Text oder Webadressen als zweidimensionales Punktmuster, das Kameras mit Fehlerkorrektur b...*
* **Was ist der Unterschied zwischen 2,4 GHz und 5 GHz WLAN?** — *2,4 GHz hat eine groessere Reichweite durch Waende; 5 GHz bietet deutlich hoehere Geschwindigkeiten auf kuerzere...*
* **Warum haben Speicherkarten oft weniger nutzbaren Platz als aufgedruckt?** — *Hersteller rechnen dezimal (1 GB = 1.000 MB), Betriebssysteme aber binaer (1 GiB = 1.024 MiB), zusaetzlich beleg...*
* **Erklaere mir: kreis umfang flaeche pi formel radius** — *Kreisformeln mit Pi (3,14159): Umfang U = 2 * Pi * r, Flaecheninhalt A = Pi * r^2.*
* **Erklaere mir: pythagoras dreieck rechtwinklig hypothenuse formel** — *Satz des Pythagoras im rechtwinkligen Dreieck: a^2 + b^2 = c^2 (die Quadrate der beiden Katheten ergeben das Qua...*
* **Erklaere mir: prozentrechnung formel grundwert prozentwert** — *Prozentrechnung: Prozentwert W = (Grundwert G * Prozentsatz p) / 100. Beispiel: 15% von 200 = 30.*
* **Erklaere mir: dreisatz formel verhaeltnis rechnen** — *Dreisatz: Erst auf 1 Einheit herunterrechnen (Wert / Ausgangsmenge), dann mit der Zielmenge multiplizieren.*
* **Erklaere mir: zinsrechnung formel kapital zinssatz** — *Jahreszinsen Z = (Kapital K * Zinssatz p) / 100. Fuer t Tage gilt: Z = (K * p * t) / (100 * 360).*
* **Erklaere mir: primzahlen definition beispiele 2 3 5 7 11** — *Eine Primzahl ist eine natuerliche Zahl groesser als 1, die nur durch 1 und sich selbst teilbar ist: 2, 3, 5, 7,...*
* **Erklaere mir: algorithmus definition informatik schritte** — *Ein Algorithmus ist eine eindeutige, schrittweise Handlungsvorschrift zur Loesung eines Problems oder einer Rech...*
* **Erklaere mir: englisch reise saetze danke bitte hilfe arzt bezahlen** — *Englisch: Hallo = Hello | Danke = Thank you | Bitte = Please | Hilfe = Help | Wo ist...? = Where is...? | Zahlen...*
* **Erklaere mir: spanisch reise saetze hola gracias por favor ayuda** — *Spanisch: Hallo = Hola | Danke = Gracias | Bitte = Por favor | Hilfe = Ayuda | Wo ist...? = Donde esta...? | Zah...*
* **Erklaere mir: franzoesisch reise saetze bonjour merci sil vous plait** — *Franzoesisch: Hallo = Bonjour | Danke = Merci | Bitte = S'il vous plait | Hilfe = Au secours | Zahlen = L'additi...*
* **Erklaere mir: italienisch reise saetze ciao grazie per favore aiuto** — *Italienisch: Hallo = Ciao / Buongiorno | Danke = Grazie | Bitte = Per favore | Hilfe = Aiuto | Zahlen = Il conto...*
* **Erklaere mir: kuechen masse essloeffel teeloeffel gramm milliliter** — *Kuechen-Masse: 1 Teeloeffel (TL) = ca. 5 ml / 5 g; 1 Essloeffel (EL) = ca. 15 ml / 15 g; 1 Tasse = ca. 200-250 ml.*
* **Erklaere mir kurz und verstaendlich: ki kuenstliche intelligenz neuronales netz llm** — *Kuenstliche Intelligenz (KI) bezeichnet Systeme, die aus Daten Muster lernen. Sprachmodelle (LLMs) berechnen Wah...*
* **Erklaere mir kurz und verstaendlich: kreis umfang flaeche pi formel radius** — *Kreisformeln mit Pi (3,14159): Umfang U = 2 * Pi * r, Flaecheninhalt A = Pi * r^2.*
* **Erklaere mir kurz und verstaendlich: pythagoras dreieck rechtwinklig hypothenuse formel** — *Der Satz des Pythagoras im rechtwinkligen Dreieck lautet: a^2 + b^2 = c^2 (Katheten quadriert ergeben das Quadra...*
* **Erklaere mir kurz und verstaendlich: prozentrechnung formel grundwert prozentwert** — *Prozentrechnung: Prozentwert W = (Grundwert G * Prozentsatz p) / 100.*
* **Erklaere mir kurz und verstaendlich: primzahlen definition beispiele 2 3 5 7 11** — *Eine Primzahl ist eine natuerliche Zahl groesser als 1, die nur durch 1 und sich selbst teilbar ist: 2, 3, 5, 7,...*
* **Erklaere mir kurz und verstaendlich: algorithmus definition informatik schritte** — *Ein Algorithmus ist eine eindeutige, schrittweise Handlungsvorschrift zur Loesung eines Problems oder einer Rech...*
* **Erklaere mir kurz etwas ueber Flughörnchen Fledermäuse Vögel.** — *Flughörnchen, Fledermäuse, Vögel in einer zahllosen Vielfalt der Farben.*
* **Erklaere mir kurz etwas ueber Programm so nein.** — *Programm, so, nein, wir nehmen mal das, ich glaube, das ist leichter.*
* **Erklaere mir kurz etwas ueber Fotoaufnahmen wurden in.** — *Fotoaufnahmen wurden in sechs Farben gemacht unter Verwendung von Weitwinkel und Telekameras.*
* **Erklaere mir kurz etwas ueber Nicki hat auch.** — *Nicki hat auch ich glaube Nicki braucht kein Töpfchen mehr, oder, Nicki geht auf die Toilette, so wie Mama und P...*
* **Erklaere mir kurz etwas ueber Ja weil wir.** — *Ja, weil wir in so einem hohen Gras, da haben uns alles plattgetrampelt.*
* **Erklaere mir kurz etwas ueber Leo nein und.** — *Leo, nein, und Leo, du musst aufpassen, das macht lauter Schrammen hier.*
* **Erklaere mir kurz etwas ueber Nicki setz dich.** — *Nicki, setz dich mal dahin, dann kann der Papa sich hier hinsetzen.*
* **Erklaere mir kurz etwas ueber Georg warte doch.** — *Georg warte doch, bis er gekauft und bezahlt hat, du mußt das doch auch ein bißchen verfolgen.*
* **Erklaere mir kurz etwas ueber Und dann wollten.** — *Und dann wollten wir da durch und dann sind wir immer da drauf getrampft.*
* **Erklaere mir kurz etwas ueber Leo macht gerade.** — *Leo macht gerade ein Malen_nach_Zahlen muss man vielleicht dazu sagen.*
* **Erklaere mir kurz etwas ueber Leo nicht da.** — *Leo, nicht da langfahren, weil sonst gibt es Schrammen da auf der Wand.*
* **Erklaere mir kurz etwas ueber Maxe zündet sich.** — *Maxe zündet sich eine Zigarette an und du darfst die Zigarette, des Streichholz ausblasen.*
* **Erklaere mir kurz etwas ueber Ihr könnt an.** — *Ihr könnt an den Computer, ich wollte mich eigentlich von euch verabschieden.*
* **Erklaere mir kurz etwas ueber Ich glaube das.** — *Ich glaube, das kannst du auch nicht auf der Rampe runterfahren lassen.*

### 6. Geschichte, Kultur, Alltag & Sprache (1141 Unterthemen)
* **Warum steigt warme Luft nach oben?** — *Warme Luft dehnt sich aus, hat eine geringere Dichte als kalte Luft und steigt durch Auftrieb nach oben.*
* **Wie entsteht Wind?** — *Wind entsteht durch Luftdruckunterschiede: Luft stroemt vom Hochdruckgebiet zum Tiefdruckgebiet.*
* **Wie funktioniert ein Hebel?** — *Je laenger der Kraftarm im Vergleich zum Lastarm ist, desto weniger Kraft benoetigt man zum Anheben einer Last.*
* **Wie entsteht ein Echo?** — *Schallwellen prallen an einer glatten Wand oder Felswand ab und kehren verzoegert als Echo zum Ohr zurueck.*
* **Wie funktioniert ein Kompass?** — *Die leicht drehbare Magnetnadel richtet sich entlang des Erdmagnetfeldes aus und zeigt immer nach magnetisch Nor...*
* **Was ist der Unterschied zwischen Ursache und Korrelation?** — *Eine Ursache loest ein Ereignis direkt aus. Korrelation heisst nur, dass zwei Dinge gleichzeitig auftreten, ohne...*
* **Was bedeutet das Ockhamsche Rasiermesser?** — *Wenn mehrere Erklaerungen moeglich sind, ist diejenige mit den wenigsten unbewiesenen Annahmen meist die richtige.*
* **Was ist der Unterschied zwischen Fakt und Meinung?** — *Ein Fakt ist eine ueberpruefbare Tatsache; eine Meinung ist eine persoenliche Bewertung oder Sichtweise.*
* **Wie erkennt man falsche Behauptungen oder Fake News?** — *Pruefe die Quelle, vergleiche mindestens zwei unabhaengige Berichte und achte auf uebertriebene Emotionen ohne B...*
* **Was bedeutet Empathie in der Kommunikation?** — *Empathie ist die Faehigkeit, sich in die Gefuehle und Perspektive eines anderen Menschen hineinzuversetzen.*
* **Was ist konstruktive Kritik?** — *Konstruktive Kritik beschreibt sachlich ein konkretes Verhalten ohne persoenliche Angriffe und macht einen Verbe...*
* **Was ist ein Zirkelschluss in der Logik?** — *Ein Zirkelschluss liegt vor, wenn eine Behauptung mit sich selbst bewiesen wird, ohne einen echten Beleg zu lief...*
* **Was ist der Unterschied zwischen Induktion und Deduktion?** — *Deduktion schliesst vom Allgemeinen auf den Einzelfall; Induktion leitet aus vielen Einzelfaellen eine allgemein...*
* **Warum hilft Aufschreiben beim Nachdenken?** — *Schreiben entlastet das Arbeitsgedaechtnis, ordnet Gedanken strukturiert und macht Widersprueche sofort sichtbar.*
* **Was ist das Grundprinzip einer Demokratie?** — *In einer Demokratie geht die Staatsgewalt vom Volk aus; freie Wahlen und Gewaltenteilung schuetzen die Grundrechte.*
* **Warum gibt es Gesetze und Regeln in einer Gesellschaft?** — *Gesetze schuetzen die Freiheit und Sicherheit aller Buerger und loesen Konflikte nach verbindlichen Regeln.*
* **Was bedeutet Inflation einfach erklaert?** — *Inflation bedeutet, dass das allgemeine Preisniveau steigt und man fuer denselben Geldbetrag weniger Waren kaufe...*
* **Was ist der Unterschied zwischen Brutto und Netto?** — *Brutto ist der Gesamtbetrag vor Abzuegen (wie Steuern oder Sozialabgaben); Netto ist der Betrag, der tatsaechlic...*
* **Was veraenderte die Industrielle Revolution?** — *Maschinen ersetzten zunehmend Handarbeit und fuehrten zu Fabriken, Eisenbahnen und moderner Massenproduktion.*
* **Was ist ein Kompromiss?** — *Ein Kompromiss ist eine Loesung, bei der beide Seiten etwas nachgeben, um eine gemeinsame Einigung zu erreichen.*
* **Was ist der Unterschied zwischen Effektivitaet und Effizienz?** — *Effektivitaet bedeutet, die richtigen Dinge zu tun; Effizienz bedeutet, die Dinge mit moeglichst wenig Aufwand r...*
* **Was bedeutet Gewaltenteilung im Staat?** — *Die Staatsmacht ist auf Gesetzgebung (Legislative), Regierung/Polizei (Exekutive) und Gerichte (Judikative) aufg...*
* **Was macht ein DNS-Server im Internet?** — *DNS ist das Telefonbuch des Internets und uebersetzt lesbare Namen wie beispiel.de in numerische IP-Adressen.*
* **Was bedeutet Verschluesselung bei Daten?** — *Verschluesselung wandelt lesbare Daten mit einem geheimen Schluessel so um, dass Unbefugte sie nicht lesen koennen.*
* **Wie funktioniert ein Touchscreen?** — *Ein kapazitiver Touchscreen misst an einer duennen leitfaehigen Schicht die minimale Aenderung des elektrischen ...*
* **Warum sollte man regelmaessig Backups erstellen?** — *Backups schuetzen wichtige Dateien vor Hardware-Defekten, versehentlichem Loeschen oder Schadsoftware.*
* **Wie funktioniert ein Airbag im Auto?** — *Beschleunigungssensoren erkennen einen Aufprall in Millisekunden und zuenden einen Gasgenerator, der das Luftkis...*
* **Warum braucht ein Auto Motoroel?** — *Motoroel schmiert bewegliche Metallteile, verringert Reibung und Verschleiss, kuehlt den Motor und bindet Schmut...*
* **Was macht ein Katalysator im Auto?** — *Der Katalysator wandelt schaedliche Abgase wie Kohlenmonoxid und Stickoxide chemisch in harmlosere Stoffe um.*
* **Warum soll man Batterien nicht im Hausmuell entsorgen?** — *Batterien enthalten wertvolle Metalle sowie Schadstoffe und koennen bei Kurzschluss Braende ausloesen.*
* **Was ist der Unterschied zwischen Megabit (Mbit/s) und Megabyte (MB/s)?** — *1 Byte besteht aus 8 Bit. Eine 80-Mbit/s-Leitung laedt daher maximal 10 Megabyte pro Sekunde herunter.*
* **Wie funktioniert das menschliche Immunsystem?** — *Das Immunsystem erkennt Krankheitserreger, bildet passende Antikoerper und merkt sich Erreger fuer schnellere Ab...*
* **Was macht man bei einem medizinischen Notfall?** — *Ruhe bewahren, Stelle absichern, Betroffenen ansprechen, Atmung pruefen, sofort 112 rufen und bei Atemstillstand...*
* **Warum bekommen wir Muskelkater nach ungewohntem Sport?** — *Durch ungewohnte Belastung entstehen winzige Mikrorisse in den Muskelfasern, die der Koerper repariert und dabei...*
* **Was ist der Unterschied zwischen Wetter und Klima?** — *Wetter ist der kurzfristige Zustand der Atmosphaere; Klima ist die durchschnittliche Wetterstatistik ueber minde...*
* **Erklaere mir: warum steigt warme luft nach oben dichte auftrieb** — *Warme Luft dehnt sich aus, wird leichter (geringere Dichte) als kalte Umgebungsluft und steigt durch Auftrieb na...*
* **Erklaere mir: schall blitz donner gewitter entfernung berechnen** — *Gewitter-Entfernung: Zaehle die Sekunden zwischen Blitz und Donner und teile durch 3. Beispiel: 6 Sekunden = ca....*
* **Erklaere mir: trinkgeld mehrwertsteuer kraftstoffverbrauch kopfrechnen** — *Schnellrechnen: 10% Trinkgeld = Komma um 1 Stelle nach links. Spritverbrauch = (Liter * 100) / gefahrene Kilometer.*
* **Erklaere mir: pomodoro technik lernen fokus pause konzentration** — *Pomodoro-Technik: 25 Minuten hochkonzentriert an einer Aufgabe arbeiten, danach 5 Minuten Pause. Nach 4 Runden 2...*
* **Erklaere mir: eisenhower matrix zeitmanagement wichtig dringend** — *Eisenhower-Matrix: 1. Wichtig & dringend = sofort tun. 2. Wichtig, nicht dringend = terminieren. 3. Dringend, ni...*
* **Erklaere mir: 5 warum methode fehleranalyse ursache finden** — *5-Warum-Methode: Frage bei einem Problem fuenfmal hintereinander 'Warum?', um von oberflaechlichen Symptomen zur...*
* **Erklaere mir: demokratie definition bedeutung volksherrschaft** — *Demokratie (griechisch: Volksherrschaft) ist eine Staatsform, in der die politische Macht vom Volk durch freie W...*
* **Erklaere mir: schallgeschwindigkeit luft meter sekunde schall** — *Die Schallgeschwindigkeit in trockener Luft bei 20 Grad Celsius betraegt rund 343 Meter pro Sekunde (ca. 1.235 k...*
* **Erklaere mir: blutgruppen universalspender universalempfaenger** — *Blutgruppen: 0 negativ ist der Universalspender fuer rote Blutkoerperchen; AB positiv ist der Universalempfaenger.*
* **Erklaere mir: herz kreislauf puls blutdruck mensch** — *Ein gesunder Ruhepuls beim Erwachsenen liegt bei 60 bis 80 Schlaegen pro Minute; der normale Blutdruck betraegt ...*
* **Erklaere mir: zweiter weltkrieg 1939 1945 geschichte** — *Der Zweite Weltkrieg dauerte von 1939 bis 1945 und war der verheerendste Konflikt der Menschheitsgeschichte.*
* **Erklaere mir: industrielle revolution dampfmaschine 18 jahrhundert** — *Die Industrielle Revolution begann Ende des 18. Jahrhunderts in Grossbritannien mit der Dampfmaschine und mechan...*
* **Erklaere mir: hoefliche absage vorlage text kommunikation** — *Hoefliche Absage: 'Vielen Dank fuer die Einladung und das Vertrauen. Leider kann ich den Termin aus zeitlichen G...*
* **Erklaere mir: kuendigung vorlage text vertrag fristgerecht** — *Kuendigung: 'Hiermit kuendige ich meinen Vertrag mit der Kundennummer [Nr.] fristgerecht zum naechstmoeglichen T...*
* **Erklaere mir: deeskalation streit gespraech tipps** — *Deeskalation: Ruhig atmen, Ich-Botschaften nutzen ('Ich empfinde...'), aktiv zuhoeren, Vorwuerfe vermeiden und g...*
* **Erklaere mir: japanisch reise saetze konnichiwa arigato sumimasen** — *Japanisch: Hallo = Konnichiwa | Danke = Arigato gozaimasu | Entschuldigung = Sumimasen | Hilfe = Tasukete | Leck...*
* **Erklaere mir: erste hilfe stabile seitenlage bewusstlos atmung** — *Erste Hilfe bei Bewusstlosigkeit mit normaler Atmung: Person in die stabile Seitenlage bringen, Kopf ueberstreck...*
* **Erklaere mir: herzdruckmassage wiederbelebung reanimation 30 2** — *Bei Atemstillstand sofort 112 waehlen und Herzdruckmassage starten: 30-mal kraeftig in die Brustmitte druecken (...*
* **Erklaere mir: wolken wetterregeln cumulus cirrus gewitter** — *Wetter-Wolken: Haufenwolken (Cumulus) = gutes Wetter; hohe Federwolken (Cirrus) = Wetterumschwung in 12-24h; dun...*
* **Erklaere mir: einheiten umrechnung ps kw meilen zoll bar psi din a4** — *Umrechnungen: 1 PS = 0,7355 kW | 1 Meile = 1,609 km | 1 Zoll = 2,54 cm | 1 Bar = 14,5 PSI | DIN A4 = 210 x 297 mm.*
* **Erklaere mir: widerrufsrecht gewaehrleistung verbraucherrecht frist** — *Verbraucherrecht (DE): Bei Online-Kaeufen gilt 14 Tage Widerrufsrecht; die gesetzliche Gewaehrleistung auf Maeng...*
* **Erklaere mir: starthilfe auto reihenfolge kabel plus minus** — *Auto-Starthilfe: 1. Rotes Kabel an Plus leer, 2. Rot an Plus Spender, 3. Schwarz an Minus Spender, 4. Schwarz an...*
* **Erklaere mir: windows reparatur befehle sfc chkdsk flushdns** — *Windows-Reparatur (CMD als Admin): 'sfc /scannow' repariert Systemdateien, 'chkdsk C: /f' prueft die Festplatte,...*
* **Erklaere mir: bios boot taste pc laptop f2 f12 entf** — *PC-Boot-Tasten direkt beim Einschalten: Meist F2 oder Entf (Del) fuer das BIOS/UEFI, F12 oder F11 fuer das Boot-...*
* **Erklaere mir: schach regeln aufstellung rochade patt** — *Schach-Kurzregeln: Weisse Dame steht auf weissem Feld (d1). Rochade erlaubt Koenig + Turm-Tausch, wenn beide unb...*
* **Erklaere mir: poker blatt reihenfolge royal flush full house** — *Poker-Handrankings (hoch zu tief): Royal Flush > Straight Flush > Vierling > Full House > Flush > Strasse > Dril...*
* **Erklaere mir kurz und verstaendlich: warum steigt warme luft nach oben dichte auftrieb** — *Warme Luft dehnt sich aus, wird dadurch leichter (geringere Dichte) als kalte Luft und steigt durch Auftrieb nac...*
* **Erklaere mir kurz und verstaendlich: schallgeschwindigkeit luft meter sekunde schall** — *Die Schallgeschwindigkeit in trockener Luft bei 20 Grad Celsius betraegt rund 343 Meter pro Sekunde (etwa 1.235 ...*
* **Erklaere mir kurz und verstaendlich: zweiter weltkrieg 1939 1945 geschichte** — *Der Zweite Weltkrieg dauerte von 1939 bis 1945 und war der verheerendste Konflikt der Menschheitsgeschichte.*
* **Erklaere mir kurz und verstaendlich: industrielle revolution dampfmaschine 18 jahrhundert** — *Die Industrielle Revolution begann Ende des 18. Jahrhunderts in Grossbritannien mit der Dampfmaschine und mechan...*
* **Erklaere mir kurz und verstaendlich: demokratie definition bedeutung volksherrschaft** — *Demokratie (griechisch: Volksherrschaft) ist eine Staatsform, in der die politische Macht vom Volk durch freie W...*
* **Erklaere mir kurz und verstaendlich: englisch uebersetzung grundlagen danke bitte hallo** — *Wichtige Englisch-Grundlagen: Hallo = Hello, Danke = Thank you, Bitte = Please / You are welcome, Hilfe = Help, ...*
* **Erklaere mir kurz und verstaendlich: erste hilfe stabile seitenlage bewusstlos atmung** — *Erste Hilfe bei Bewusstlosigkeit mit normaler Atmung: Person in die stabile Seitenlage bringen, Atemwege freihal...*
* **Wie steht der aktuelle Aktienkurs heute?** — *Ohne Internetverbindung kann ich keine aktuellen Boersenkurse abrufen.*
* **Was passiert naechste Woche in den Nachrichten?** — *Ich habe keinen Zugriff auf aktuelle Nachrichten oder zukuenftige Ereignisse.*
* **Erklaere mir kurz etwas ueber Hunde machen zur.** — *Hunde machen zur Revierabgrenzung pinkeln die überall hin auf den Boden.*
* **Erklaere mir kurz etwas ueber Pia ich möchte.** — *Pia, ich möchte gerade nicht, dass du dich einmischt einfach, ne.*
* **Erklaere mir kurz etwas ueber Anneke hat ja.** — *Anneke hat ja auch so wie Mama meistens irgendwelche Tücher um, ne.*
* **Erklaere mir kurz etwas ueber Leo es ist.** — *Leo, es ist mir schleierhaft, wo dieses Teil abgeblieben ist, hm.*
* **Erklaere mir kurz etwas ueber Ente muss ja.** — *Ente muss ja gott_sei_dank sich nicht ausziehen, die ist immer bettfertig.*
* **Erklaere mir kurz etwas ueber Leo berichte mal.** — *Leo, berichte mal, was wir inzwischen gemacht haben, seitdem wir weggegangen sind.*
* **Erklaere mir kurz etwas ueber Simone wenn der.** — *Simone, wenn der Maxe Aufnahme macht, dann brauchst du doch keinen Lala.*
* **Erklaere mir kurz etwas ueber Viola ist arbeiten.** — *Viola ist arbeiten gegangen. und. Meret hat bei uns.. vormittags gespielt.*
* **Erklaere mir kurz etwas ueber Leo das ist.** — *Leo, das ist eine ziemlich stumpfe Schere, wenn wir ganz ehrlich sind.*
* **Erklaere mir kurz etwas ueber Onkel hat nämlich.** — *Onkel hat nämlich vor, viel ganz viel Geld zu verdienen mit seinem Schwein Piggy.*
* **Erklaere mir kurz etwas ueber Merit Merit Merit.** — *Merit Merit Merit komm mal bitte her, hier liegen ja noch welche.*
* **Erklaere mir kurz etwas ueber Leo ich mache.** — *Leo, ich mache gerade dein Essen hier fertig, da kann ich schlecht sitzen.*
* **Erklaere mir kurz etwas ueber Leo ich möchte.** — *Leo, ich möchte, glaube ich, kein Fieber im Po mit dem Thermometer gemessen haben.*
* **Erklaere mir kurz etwas ueber Henriette Bimmelbahn will.** — *Henriette Bimmelbahn will ganz schnell nach Hause fahren, doch die alte Henriette ruckelt müde, zuckelt matt, bi...*
* **Erklaere mir kurz etwas ueber Monchen aber deine.** — *Monchen, aber deine Hände sind jetzt haste ganz viel Eier und Wurst dran.*
* **Erklaere mir kurz etwas ueber Tereschen du bist.** — *Tereschen du bist nicht ganz von Glas ich wollt mal eben gerne gucken.*
* **Erklaere mir kurz etwas ueber Lukas entzündet ein.** — *Lukas entzündet ein Streichholz und sieh da, in Nepomuks Rachen brennt eine kleine Flamme.*
* **Erklaere mir kurz etwas ueber Leo ja ich.** — *Leo, ja, ich weiß wirklich auch gerade nicht mehr, wo ist hingewandert ist, das kleine.*
* **Erklaere mir kurz etwas ueber Leo zeig mal.** — *Leo, zeig mal dein Sweatshirt her, wie des aussieht. ob du es anlassen kannst.*
* **Erklaere mir kurz etwas ueber Leo die Murmel.** — *Leo, die Murmel rollt auch ganz prima, lass die Murmel mal rollen.*
* **Erklaere mir kurz etwas ueber Leo dann lassen.** — *Leo, dann lassen lassen wir es einfach so und bauen jetzt mal den den Bahnhof.*
* **Erklaere mir kurz etwas ueber Türen Türen fehlen.** — *Türen Türen fehlen auch noch, du ich weiß nicht, wo die Türen sind.*
* **Erklaere mir kurz etwas ueber Räuber komm doch.** — *Räuber, komm doch bitte mit deinen schmutzigen Hosen aus dem Bett.*
* **Erklaere mir kurz etwas ueber Hosen angezogen und.** — *Hosen angezogen, und weil ich eine Ausländerin war, haben die Leute die Augen zugedrückt.*
* **Erklaere mir kurz etwas ueber Leo dieser Tunnel.** — *Leo, dieser Tunnel ist natürlich viel zu lang, wenn ich das richtig sehe.*
* **Erklaere mir kurz etwas ueber Robert weißt du.** — *Robert, weißt du, du bist heute wirklich ausgesprochen übellaunig.*
* **Erklaere mir kurz etwas ueber Setz dich mal.** — *Setz dich mal da hinten auf die Eckbank und setz dich mal auf die Fliegen da.*
* **Erklaere mir kurz etwas ueber FrauRigol geht nach.** — *Frau_Rigol geht nach Hause und du kannst heute nachmittag bisschen rausgehen.*
* **Erklaere mir kurz etwas ueber Mone hat nicht.** — *Mone hat nicht zwei. Betten, Mone hat nicht zwei Betten vier Betten, Mone hat eins Bett.*
* **Erklaere mir kurz etwas ueber Leo ich weiß.** — *Leo, ich weiß aber gerade nicht, wie wir das Problem lösen können.*
* **Erklaere mir kurz etwas ueber Niklas das Buch.** — *Niklas, das Buch wird dir immer mehr Spaß machen, je länger du da reinguckst.*
* **Erklaere mir kurz etwas ueber Leo du ich.** — *Leo, du ich mag das nicht, wenn du unsere Tischbeine mit Auflklebern verzierst.*
* **Erklaere mir kurz etwas ueber SoleroErdbeer hast du.** — *Solero_Erdbeer, hast du mir gerade gesagt, magst du nicht so gerne.*
* **Erklaere mir kurz etwas ueber Mini versucht es.** — *Mini versucht es mit einer Waffel, ww der Hofhund bringt ihm einen schönen Knochen.*
* **Erklaere mir kurz etwas ueber Nijntje passt jetzt.** — *Nijntje passt jetzt ja nicht mehr hin, Leo, da ist ja jetzt deine Karte.*
* **Erklaere mir kurz etwas ueber Mama stellt den.** — *Mama stellt den jetzt mal hier oben hin, weil sie weiß, dass du da nicht drankommst, ne, damit du nicht in Versu...*
* **Erklaere mir kurz etwas ueber Leo du musst.** — *Leo, du musst ein_bisschen lieb auch zu ihr sein, dass wir diese Aufnahme halbwegs anständig gegeben.*
* **Erklaere mir kurz etwas ueber Oh guck mal.** — *Oh guck mal, ich sehe noch jemanden da und der hat einen Rucksack auf dem Rücken.*
* **Erklaere mir kurz etwas ueber Mama holt jetzt.** — *Mama holt jetzt eben eine neü Windel, die is ja schon naß gewesen.*
* **Erklaere mir kurz etwas ueber Leo Leo Leo.** — *Leo Leo Leo, warte warte warte warte warte warte warte warte warte.*
* **Erklaere mir kurz etwas ueber Lehrlinge das sind.** — *Lehrlinge das sind, diejenigen Männer und Frauen, die in irgendeinem Beruf, das gerade lernen.*
* **Erklaere mir kurz etwas ueber Leo wir wissen.** — *Leo, wir wissen doch, wie das mit den auseinander genommenen Autos ist.*
* **Erklaere mir kurz etwas ueber Ketchup machen wir.** — *Ketchup machen wir hier an die S_Seite hin, da können sie sich jederzeit nochmal was nehmen.*
* **Erklaere mir kurz etwas ueber Pauline der Fritzel.** — *Pauline, der Fritzel, das ist doch die Puppe, mit der ich früher gespielt hab.*
* **Erklaere mir kurz etwas ueber Dann drückt er.** — *Dann drückt er nämlich auch die Nummer mit der hundert einunddreißig.*
* **Erklaere mir kurz etwas ueber Leo nicht mit.** — *Leo, nicht mit den Marmeladefingern auf die Zeitung, das mag die Zeitung nicht.*
* **Erklaere mir kurz etwas ueber Mama muss Katharina.** — *Mama muss Katharina erst wieder Bescheid sagen, dass die zum Spielen kommen soll ne.*
* **Erklaere mir kurz etwas ueber Leo und die.** — *Leo, und die Schale wirf nicht auf den Boden, sondern tu sie bitte in den Mülleimer.*
* **Erklaere mir kurz etwas ueber Leo den müssen.** — *Leo, den müssen wir mal in Ruhe machen, das ist ganz schrecklich kompliziert.*
* **Erklaere mir kurz etwas ueber Ich dachte schon.** — *Ich dachte schon gerade, dass der der Bruder Peter, der verarschen wollte.*
* **Erklaere mir kurz etwas ueber Stefan Christoph Friedrich.** — *Stefan, Christoph, Friedrich Schiller ist siebzehn hundert neun und fünfzig in Marbach geboren.*
* **Erklaere mir kurz etwas ueber Marieke man kann.** — *Marieke, man kann auch viel besser mit dem Pferd spielen, wenn man das nicht in die Tasche steckt.*
* **Erklaere mir kurz etwas ueber Leo ich habe.** — *Leo, ich habe schon überlegt, ob wir vielleicht einen neuen Angelkarton nehmen und hier Spiele und anderes Zeugs...*
* **Erklaere mir kurz etwas ueber Leo möchte ja.** — *Leo möchte ja gerne heute noch eine Maske machen. mit einem Zick_Zack_Mund.*
* **Erklaere mir kurz etwas ueber Weintrauben sehen einfach.** — *Weintrauben sehen einfach auch wunderschön aus im Herbst, wenn die sich so in allen Farben verändern.*
* **Erklaere mir kurz etwas ueber Schlangen können nur.** — *Schlangen können nur kriechen, Leo, mit ihrem Körper, und damit sind sie ziemlich schnell, glaube ich.*
* **Erklaere mir kurz etwas ueber Mach du mal.** — *Mach du mal hier noch einen drauf und ich mach dir noch einen drauf.*
* **Erklaere mir kurz etwas ueber Wilhelmine das mag.** — *Wilhelmine, das mag eine sehr hübsche Idee sein, aber das ist fürchterlich laut.*
* **Erklaere mir kurz etwas ueber Pauline pass auch.** — *Pauline, pass auch du trittst gleich mit deinen nackten Füssen auf ein Auto.*
* **Erklaere mir kurz etwas ueber Leo wir machen.** — *Leo, wir machen jetzt schnell noch die Aufnahme fertig und dann klingeln wir unten bei der Vivien, hm.*
* **Erklaere mir kurz etwas ueber Leo je länger.** — *Leo, je länger du rummachst, desto weniger kann ich auf Wilhelmine achten.*
* **Erklaere mir kurz etwas ueber Leo du heute.** — *Leo, du heute nur in deinen nicht vorhandenen Bart und sonst machst du nicht großartig was.*
* **Erklaere mir kurz etwas ueber Leo Leo guck.** — *Leo Leo, guck mal bei der grünen Tonne, ob da nicht irgendwo was ist.*
* **Erklaere mir kurz etwas ueber Da hat sie.** — *Da hat sie gerade, dass der Bruder, Peter, der was verarschen will.*
* **Erklaere mir kurz etwas ueber Simone das würde.** — *Simone, das würde kein Rundfunktechniker machen, was du da machst, sein Studio verlaßen.*
* **Erklaere mir kurz etwas ueber Zange da dann.** — *Zange da, dann brauchst das nich in der Luft zu halten, geht auch so.*
* **Erklaere mir kurz etwas ueber Leo du weißt.** — *Leo, du weißt doch auch, die Gertrud, der kannst du dann irgendwas zum Tauschen anbieten, hm.*
* **Erklaere mir kurz etwas ueber Leo fehlt noch.** — *Leo, fehlt noch was beim ICE, das musst du der Cordula sagen, die kennt sich damit nicht so aus.*
* **Erklaere mir kurz etwas ueber Leo ehrlich du.** — *Leo, ehrlich, du musst dich mal entscheiden, was du haben willst.*
* **Erklaere mir kurz etwas ueber Leo bring mal.** — *Leo, bring mal die Brille in Sicherheit, leg die mal da oben hin.*
* **Erklaere mir kurz etwas ueber Leo ich glaube.** — *Leo, ich glaube, ich muss das noch mal mit dem Papa zusammen probieren.*
* **Erklaere mir kurz etwas ueber Leo das tut.** — *Leo, das tut wirklich weh, wenn du so auf meinen Beinen immer rumturnst, auf meinen Schienbeinen.*
* **Erklaere mir kurz etwas ueber Papa ärgert sich.** — *Papa ärgert sich immer noch, dass er mich damals im April nicht in ein April geschickt hat.*
* **Erklaere mir kurz etwas ueber Leo wir müssen.** — *Leo, wir müssen uns auch mal überlegen, was du für ein Kalender kriegst.*
* **Erklaere mir kurz etwas ueber Leo guck mal.** — *Leo, guck mal, das ein Randstück, hier haben wir wieder ein Stück rot.*
* **Erklaere mir kurz etwas ueber Bilder kann mer.** — *Bilder kann mer eija, sagen mal ein bisschen bisschen vernünftig muss macht mer es schon.*
* **Erklaere mir kurz etwas ueber Leute die nicht.** — *Leute, die nicht nicht blind sind, wissen das wahrscheinlich nicht so gut.*
* **Erklaere mir kurz etwas ueber Leo jetzt sehe.** — *Leo jetzt sehe ich das hier erst, das Rettungsboot hat ja sogar einen Motor. ein kleinen.*
* **Erklaere mir kurz etwas ueber Leo hier steht.** — *Leo, hier steht, “tieftauchende Robben besitzen eine besonders große Milz”.*
* **Erklaere mir kurz etwas ueber Mone du schaukelst.** — *Mone, du schaukelst en bißchen und dann läßt 'n Tommy auch schaukeln.*
* **Erklaere mir kurz etwas ueber Leo morgen müssen.** — *Leo, morgen müssen wir mal bisschen zeitiger in die Pötte kommen,, du willst morgen eh wahrscheinlich auch zeiti...*
* **Erklaere mir kurz etwas ueber Räucherlachs genau das.** — *Räucherlachs, genau, das war geräucherter Lachs, hm, wirklich fein.*
* **Erklaere mir kurz etwas ueber Leo die fliegen.** — *Leo, die fliegen so kreuz_und_quer, das ist kaum möglich die zu fangen.*
* **Erklaere mir kurz etwas ueber Papistorch sagt doch.** — *Papistorch sagt doch doch. denn meine Kinder haben ganz dollen Hunger 5..*
* **Erklaere mir kurz etwas ueber Mone hat eigentlich.** — *Mone hat eigentlich schon lange nicht mehr Sesamstraße angeguckt.*
* **Erklaere mir kurz etwas ueber Leo hier sind.** — *Leo, hier sind keine Züge, dann guck mal, den Zug habe ich da oben raufgestellt auf die Fensterbank, da oben ist...*
* **Erklaere mir kurz etwas ueber Stefan hat heute.** — *Stefan hat heute einen Zettel mitgebracht wegen den Läusen in der Schule.*
* **Erklaere mir kurz etwas ueber Helm wieder drauf.** — *Helm wieder drauf, weil ohne Helm darf man ja nicht im Hänger sitzen.*
* **Erklaere mir kurz etwas ueber Cosima nein den.** — *Cosima, nein, den kannst du nicht essen, den hat der Niklas ausgespuckt.*
* **Erklaere mir kurz etwas ueber Kerstin sag sag.** — *Kerstin, sag sag der Brigitte, sie soll ihr dir deine Flasche geben.*
* **Erklaere mir kurz etwas ueber Leo Mama muss.** — *Leo, Mama muss noch einen ganz kleinen Moment einen kleinen Brief schreiben.*
* **Erklaere mir kurz etwas ueber Kubikmeter is also.** — *Kubikmeter is also ein Würfel, der ein Meter lang, ein Meter breit und ein Meter hoch is.*
* **Erklaere mir kurz etwas ueber Und man soll.** — *Und man soll auch möglichst nicht dran stoßen, weil man sonst eine Beule kriegt.*
* **Erklaere mir kurz etwas ueber Niklas lass lass.** — *Niklas, lass lass die Cosima, sonst hat die Cosima keine Lust mehr.*
* **Erklaere mir kurz etwas ueber IntercityGold finde ich.** — *Intercity_Gold finde ich auch viel schöner als Intercity_Night muss ich sagen, Leo.*
* **Erklaere mir kurz etwas ueber Mäusilein vielleicht kann.** — *Mäusilein, vielleicht kann man nicht trinken, weil man Bonbons hat.*
* **Erklaere mir kurz etwas ueber Mensch wie sie.** — *Mensch, wie sie 's erste mal gelaufen ist, hat sie sich unheimlich gefreut.*
* **Erklaere mir kurz etwas ueber Leo es wird.** — *Leo, es wird ordentlich gemischt und wir gucken, was jeder kriegt.*
* **Erklaere mir kurz etwas ueber Prinzip stimmt schon.** — *Prinzip stimmt schon, aber war nicht so richtig nützlich für ihn.*
* **Erklaere mir kurz etwas ueber Autos dürfen nicht.** — *Autos dürfen nicht auf den Schienen fahren, das ist ganz schlecht.*
* **Erklaere mir kurz etwas ueber Leo wir können.** — *Leo, wir können nachher vorlesen, erstmal müssen wir gleich baden.*
* **Erklaere mir kurz etwas ueber Mäuslein wenn du.** — *Mäuslein, wenn du das machen willst, dann lege ich dir Karten mal hin.*
* **Erklaere mir kurz etwas ueber Leo du wenn.** — *Leo, du, wenn man so laut rumbrüllt, dann schwimmen die Fische alle weg.*
* **Erklaere mir kurz etwas ueber Rad nein das.** — *Rad, nein, das darfst du nicht Rad, so sagen wir nicht, das ist falsch.*
* **Erklaere mir kurz etwas ueber Leo wir haben.** — *Leo, wir haben schon so oft so Sauereien gehabt mit klebrigem Sprudel Schorlenzeugs und so.*
* **Erklaere mir kurz etwas ueber Eichi kann ja.** — *Eichi kann ja auch ziemlich begabt tanzen, ist ja ein wendiges Kerlchen.*
* **Erklaere mir kurz etwas ueber Gabi wir können.** — *Gabi, wir können auch noch, wenn wir Karten übrig haben, eine Hundehütte anbauen.*
* **Erklaere mir kurz etwas ueber Leo wenn du.** — *Leo, wenn du jetzt das nächste nicht hast, musst du wieder hierhin zurück.*
* **Erklaere mir kurz etwas ueber Caroline jetzt wenn.** — *Caroline jetzt wenn du jetzt nicht kommst dann geh ich in die Küche.*
* **Erklaere mir kurz etwas ueber Leo ich tue.** — *Leo, ich tue mal hier kurz die Batterien noch mal zum Aufladen rein.*
* **Erklaere mir kurz etwas ueber Monchen jetzt leg.** — *Monchen, jetzt leg doch mal deinen Schlafanzug drauf und dann komm ich wieder dran.*
* **Erklaere mir kurz etwas ueber Mone mit dem.** — *Mone, mit dem Mikrofon mit dem Tonbandgerät darf man nicht spielen.*
* **Erklaere mir kurz etwas ueber Ich glaube die.** — *Ich glaube, die hat der kleine Junge oder das kleine Mädchen abgebrochen, die das vorher besessen haben.*
* **Erklaere mir kurz etwas ueber Pauline wenn ich.** — *Pauline, wenn ich das nächste Mal komme, will ich aber auch deine Schreibwerke mal sehen, und das schreibe ich m...*
* **Erklaere mir kurz etwas ueber Häschen in der.** — *Häschen in der Grube, sitzt und schläft, sitzt und schläft, armes Häschen bist du krank, dass du nicht mehr hüpf...*
* **Erklaere mir kurz etwas ueber Leo vielleicht solltest.** — *Leo, vielleicht solltest du auch diese störenden Faktoren von den Gleisen legen, das mögen die bei der Bahn nich...*
* **Erklaere mir kurz etwas ueber Dann sag doch.** — *Dann sag doch mal, nach oben oder unten, vielleicht geht dann besser.*
* **Erklaere mir kurz etwas ueber Tobias du Tobias.** — *Tobias du, Tobias kann doch nur seine warum kann denn der Tobias der kann doch noch nicht Fleisch eßen.*
* **Erklaere mir kurz etwas ueber PuBären auf Mamas.** — *Pu_Bären auf Mamas T_Shirt, ja, das habe ich nicht gesehen, das stimmt.*
* **Erklaere mir kurz etwas ueber Wilhelmine häng hier.** — *Wilhelmine, häng hier nicht so über dem Geländer bitte, ja ja ja ja.*
* **Erklaere mir kurz etwas ueber Leo bist doch.** — *Leo, bist doch schon ein Großer, ich muss hier gerade einfädeln, das ist ganz schön schwierig, du.*
* **Erklaere mir kurz etwas ueber Pia will jetzt.** — *Pia will jetzt ihre Puppe fertig machen und Pia darf das, weil das Pias Sachen sind.*
* **Erklaere mir kurz etwas ueber Zug Zug Zug.** — *Zug Zug Zug Zug Eisenbahn, wer will mit nach fahren, ist eine schöne Stadt, die so viele Häuser hat.*
* **Erklaere mir kurz etwas ueber Mensch Simone das.** — *Mensch, Simone, das hab ich aber nicht so gerne, du, daß de hier den Schlauch so rausziehst, du.*
* **Erklaere mir kurz etwas ueber Leo wir lassen.** — *Leo, wir lassen wir spielen jetzt mal mit dieser Karte hier und lassen die Kärtchen hierfür mal da.*
* **Erklaere mir kurz etwas ueber Sauerdorn das ist.** — *Sauerdorn, das ist er vielleicht im Sommer und das ist er vielleicht im Frühling.*
* **Erklaere mir kurz etwas ueber Papa baut eine.** — *Papa baut eine Brause und dann kannst du ihn kalt abbrausen, den Hai.*
* **Erklaere mir kurz etwas ueber Zoo 1 oder.** — *Zoo 1. oder vom Onkel Tobi 4. oder liest du dem Räuber des vor 2..*
* **Erklaere mir kurz etwas ueber Leo wie wäre.** — *Leo, wie wäre es, wenn wir beiden noch ein_bisschen an der Eisenbahn arbeiten.*
* **Erklaere mir kurz etwas ueber Specht den darfst.** — *Specht, den darfst de dir mal holen, der Niklas kann es ja sowieso nicht puzzlen.*
* **Erklaere mir kurz etwas ueber Susanne schreib mal.** — *Susanne schreib mal auf, daß alle über deinen Scherz gelacht haben.*
* **Erklaere mir kurz etwas ueber Leo das kleine.** — *Leo, das kleine Schiff, das haben wir doch aus Sicherheitsgründen entfernt.*
* **Erklaere mir kurz etwas ueber Mone wenn du.** — *Mone, wenn du arbeitest, können deine Eltern sich auf die faule Haut legen.*
* **Erklaere mir kurz etwas ueber So meine Lieben.** — *So, meine Lieben, wir machen heute einen Test und die Ina hat das noch nicht gemacht.*
* **Erklaere mir kurz etwas ueber Nalle schreit auch.** — *Nalle schreit auch und Doktor tröstet ihn und klebt ein Pflaster auf Nalles Arm.*
* **Erklaere mir kurz etwas ueber Pia wollte die.** — *Pia wollte die Tasche nicht haben, sie hat jetzt das, was sie wollte.*
* **Erklaere mir kurz etwas ueber Wilhelmine du hast.** — *Wilhelmine, du hast mir gerade ein Ohrring aus dem Ohr rausgerissen.*
* **Erklaere mir kurz etwas ueber Leo würdest du.** — *Leo, würdest du freundlicherweise auch das Klo aufsuchen, das große.*
* **Erklaere mir kurz etwas ueber Sebastian und Martin.** — *Sebastian und Martin, das ist gut, weil ihr so eine Art Fond hat.*
* **Erklaere mir kurz etwas ueber Tante kannst das.** — *Tante kannst das ruhig nehmen und so entlangschieben, wenn du willst.*
* **Erklaere mir kurz etwas ueber Morgen wenn ihr.** — *Morgen, wenn ihr wieder hingeht ach, die kann mer nur nicht sehen, weil 's dunkel ist.*
* **Erklaere mir kurz etwas ueber Ladies und Gentleman.** — *Ladies und Gentleman, wir freuen uns, sie an Bord unserer Maschine kleiner Condor begrüßen zu dürfen.*
* **Erklaere mir kurz etwas ueber Marieke und ich.** — *Marieke und ich, wir haben jetzt eigentlich das hier gerade gespielt.*
* **Erklaere mir kurz etwas ueber Leo das Leuchtturmbuch.** — *Leo, das Leuchtturmbuch ist, glaube ich, noch gar nicht ausgepackt.*
* **Erklaere mir kurz etwas ueber Kai das tut.** — *Kai, das tut mir echt leid, daß jetzt nich Fußball spielen, aber is unheimlich wichtig für mich, deswegen.*
* **Erklaere mir kurz etwas ueber Wilhelmine eigentlich wollte.** — *Wilhelmine, eigentlich wollte ich da noch gerade was daraus lesen.*
* **Erklaere mir kurz etwas ueber Leo da vorne.** — *Leo, da vorne ist die Lego Lokomotive und dann ist da noch die Lokomotive von Frau www.*
* **Erklaere mir kurz etwas ueber Leo an den.** — *Leo an den darfst du nicht ran, das weißt du, an den Glasschrank, hm.*
* **Erklaere mir kurz etwas ueber Leo ich muss.** — *Leo, ich muss gleich noch ein_bisschen italienisch Hausaufgabe machen.*
* **Erklaere mir kurz etwas ueber Leo den lassen.** — *Leo, den lassen wir besser mal schnell wieder verschwinden, den Tiger.*
* **Erklaere mir kurz etwas ueber Eichi war noch.** — *Eichi war noch mit in der Badewanne und der junge Mann in dem Rettungsring.*
* **Erklaere mir kurz etwas ueber Baby nicht Küßchen.** — *Baby nicht Küßchen mit Nuckel geben, weil der Nuckel so hart ist.*
* **Erklaere mir kurz etwas ueber Graben fressen ihn.** — *Graben, fressen ihn die Raben, fällt er in den Sumpf, dann macht der Reiter.*
* **Erklaere mir kurz etwas ueber Hilfe fahr mich.** — *Hilfe, fahr mich nicht an ein Zeh mit deiner neuen Lokomotive, bitte.*
* **Erklaere mir kurz etwas ueber Mausebär du musst.** — *Mausebär, du musst die Cosima schon fragen, ob du da mitspielen darfst.*
* **Erklaere mir kurz etwas ueber Zucker besteht das.** — *Zucker besteht das wird entweder aus Zuckerrohr oder aus Zuckerrüben gemacht.*
* **Erklaere mir kurz etwas ueber Baby muß die.** — *Baby muß die Milch wieder außpuckn, wenn es zu viel getrunken hat.*
* **Erklaere mir kurz etwas ueber Ja ganz richtig.** — *Ja, ganz richtig, dann mach mal so ein Kreuz durch oder ein Strich, wie du das willst.*
* **Erklaere mir kurz etwas ueber Turnen und Morgenkreis.** — *Turnen und Morgenkreis, das sind die Sachen, die du mitmachen musst.*
* **Erklaere mir kurz etwas ueber Krimi ab sechsundneunzig.** — *Krimi ab sechsundneunzig wer in diesem.. vorausgesetzt, daß man in diesem Alter noch lebt.*
* **Erklaere mir kurz etwas ueber Leo merk dir.** — *Leo, merk dir auch für die Schule: nie neben einer Linkshänderin sitzen, bei denen kann man nie abschreiben.*
* **Erklaere mir kurz etwas ueber Robert du spielst.** — *Robert, du spielst aber nicht sehr ordentlich mit, muss ich sagen.*
* **Erklaere mir kurz etwas ueber Witti verausgabe dich.** — *Witti, verausgabe dich mal nicht, sonst fällt der Schnabel gleich runter, Leo.*
* **Erklaere mir kurz etwas ueber Nicole hat doch.** — *Nicole hat doch schon was gegessen, und da liegt immer noch was, was sie aufessen soll.*
* **Erklaere mir kurz etwas ueber Leo du bist.** — *Leo, du bist gerade ein_bisschen sprechfaul, ich verstehe dich nicht.*
* **Erklaere mir kurz etwas ueber Das sind jetzt.** — *Das sind jetzt alle Abfälle für die Hühner oder für Schweine, je nachdem wie man es geht.*
* **Erklaere mir kurz etwas ueber Mensch hier sind.** — *Mensch hier sind die Flecken nicht rausgegangen aus dem schönen roten Pullover schade.*
* **Erklaere mir kurz etwas ueber Leute ich glaube.** — *Leute, ich glaube, wir brauchen gar nicht erst loslegen, weil das alles schon weg ist.*
* **Erklaere mir kurz etwas ueber Kabel nicht vermiss.** — *Kabel nicht vermiss, aber grünes Fischnetz, Magdalene ist ihren Blinddarm los.*
* **Erklaere mir kurz etwas ueber Brigitte lass halt.** — *Brigitte, lass halt dich mal ein_bisschen zurück, ich glaube, das ist nicht gut, du, das gibt so 'ne blöde blöde...*
* **Erklaere mir kurz etwas ueber Papa hat gemeint.** — *Papa hat gemeint, dass du das nicht so toll gefunden hast und dass du gesagt hättest, einpacken.*
* **Erklaere mir kurz etwas ueber Marieke dann können.** — *Marieke, dann können wir hier bald nicht mehr die Stifte liegen lassen, wenn du alles anmalst.*
* **Erklaere mir kurz etwas ueber Leo nimmst du.** — *Leo, nimmst du mal die Decke da vorne weg, wir brauchen ein_bisschen mehr Frischluft hier drin.*
* **Erklaere mir kurz etwas ueber Heute ist Mittwochabend.** — *Heute ist Mittwochabend und Arno wird jetzt vielleicht irgendwas mit Kleinigkeiten zum Spielen holen.*
* **Erklaere mir kurz etwas ueber Hannah sah das.** — *Hannah sah das Mädchen an und wünschte sich sofort nichts sehnlicher als auch solche Grübchen zu haben.*
* **Erklaere mir kurz etwas ueber Salz patsch Salz.** — *Salz patsch, Salz, Paprika, Pfeffer, Zwiebeln und Speck und Gurken und Paprika.*
* **Erklaere mir kurz etwas ueber Robbi ist ein.** — *Robbi ist ein Name, Tobbi ist ein Name und Fliewatüt ist ein Name.*
* **Erklaere mir kurz etwas ueber Herr Leo hat.** — *Herr Leo hat den Pinsel verschlampt, der Leo hat den Pinsel verschlampt.*
* **Erklaere mir kurz etwas ueber Leo warte du.** — *Leo, warte, du musst da durch, weil guck mal, das ist da viel zu eng für Eule.*
* **Erklaere mir kurz etwas ueber Butter und er.** — *Butter und er Dose, Schmalz in dem Kasten, morgen wollen wir fasten, übermorgen Lämmlein streicheln, das soll sa...*
* **Erklaere mir kurz etwas ueber Papa hat das.** — *Papa hat das heute morgen aufgelassen, weil er gesagt hat, Simon kommt da sowieso hoch.*
* **Erklaere mir kurz etwas ueber Leo du kriegst.** — *Leo, du kriegst darfst den Eimer mit Spielzeug mitnehmen, nicht mehr und nicht weniger.*
* **Erklaere mir kurz etwas ueber Leo man blättert.** — *Leo, man blättert nicht rückwärts, man blättert gemeinhin vorwärts.*
* **Erklaere mir kurz etwas ueber Christina ist das.** — *Christina ist das Schulkind und Christina Monika Isabell ist dann später die Studentin.*
* **Erklaere mir kurz etwas ueber Leistungsanforderung sollten sie.** — *Leistungsanforderung sollten sie dann halt eben ihre eigenen Betreuung haben, nämlich die kommen ja nicht voran ...*
* **Erklaere mir kurz etwas ueber Bilderbücher kann man.** — *Bilderbücher kann man nicht so gut vorlesen, da kann man nur gucken, was da so alles los ist, oder.*
* **Erklaere mir kurz etwas ueber Wilhelmine geh mal.** — *Wilhelmine, geh mal schnell wieder von meiner Blase runter, sonst piesel ich hier aus Versehen noch in das Zimme...*
* **Erklaere mir kurz etwas ueber Leo du denkst.** — *Leo, du denkst daran, dass du mir sagst, wenn du auf das Klo musst.*
* **Erklaere mir kurz etwas ueber Leo dahinten liegt.** — *Leo, dahinten liegt auch noch irgendwas in der Ecke, an das ich nicht rankomme.*
* **Erklaere mir kurz etwas ueber Gelb ist die.** — *Gelb ist die schönste, weil sie so warm ist, Rot ist die schönste, weil sie so lustig ist.*
* **Erklaere mir kurz etwas ueber Leo ist nicht.** — *Leo ist nicht schlimm, das können wir bestimmt wieder reparieren.*
* **Erklaere mir kurz etwas ueber Leo wir spielen.** — *Leo, wir spielen nichts Neues, bevor das Alte nicht weggeräumt ist.*
* **Erklaere mir kurz etwas ueber Bobo hat auch.** — *Bobo hat auch neue Waggons und Schienen für seinen Holzzug bekommen.*
* **Erklaere mir kurz etwas ueber Leo aber jetzt.** — *Leo, aber jetzt überleg mal, wir waren ja schon mal im Zoo, da haben mer uns ja auch Giraffen angeguckt.*
* **Erklaere mir kurz etwas ueber Leo die Kamera.** — *Leo, die Kamera kann dich gar nicht sehen, wenn du da hinter dem Schrank versteckt bist.*
* **Erklaere mir kurz etwas ueber KnirpsSchwein läuft ihm.** — *Knirps_Schwein läuft ihm wie ein kleines Hündchen überall hinterher.*
* **Erklaere mir kurz etwas ueber Räder haben ja.** — *Räder haben ja immer so Speichen, damit sie nicht auseinander brechen.*
* **Erklaere mir kurz etwas ueber Das Das da.** — *Das Das da, guck mal, dann gibt es nämlich zwei weiße und zwei schwarze.*
* **Erklaere mir kurz etwas ueber Papa stellt das.** — *Papa stellt das Gepäck hoch, Bobo bekommt seine Flasche mit Kakao.*
* **Erklaere mir kurz etwas ueber Lokführer muss erstmal.** — *Lokführer muss erstmal in die Lok rein, da hast du natürlich recht.*
* **Erklaere mir kurz etwas ueber Mama hat mal.** — *Mama hat mal nachgeguckt, wie die Maus denn wirklich aussieht, Merit.*
* **Erklaere mir kurz etwas ueber Wilhelmine was hast.** — *Wilhelmine, was hast du mir denn da in die Hausschuhe reingestopft.*
* **Erklaere mir kurz etwas ueber Er ist ja.** — *Er ist ja schon wieder zu Hause seit einiger Zeit und es geht ihm überraschend gut.*
* **Erklaere mir kurz etwas ueber Leo wart mal.** — *Leo, wart mal, ich ziehe mir nur mal die Schuhe kurz andersrum an.*
* **Erklaere mir kurz etwas ueber Leo du hier.** — *Leo, du, hier sind ganz spitze Sachen drin, du, Scheren und sowas.*
* **Erklaere mir kurz etwas ueber Transkription heißt daß.** — *Transkription heißt, daß wir das, was du sprichst, hinterher aufschreiben.*
* **Erklaere mir kurz etwas ueber Leo aber nicht.** — *Leo, aber nicht so auf dem Tisch rumhacken,, das ist nicht so schön.*
* **Erklaere mir kurz etwas ueber Leo pass auf.** — *Leo, pass auf mit den Sachen, die gehören uns nicht, das ist von Billi ausgeliehen.*
* **Erklaere mir kurz etwas ueber Stuttgart ist hier.** — *Stuttgart ist hier gar nicht drauf, aber Hamburg ist hier drauf, du.*
* **Erklaere mir kurz etwas ueber Junge Junge Junge.** — *Junge Junge Junge, da ist er doch bestimmt gleich mit in die Luft geflogen.*
* **Erklaere mir kurz etwas ueber Leo schnalze nochmal.** — *Leo, schnalze nochmal, du hast doch heute irgendwann mal geschnalzt.*
* **Erklaere mir kurz etwas ueber Leo Ernie hat.** — *Leo, Ernie hat in der Mühle einen Tee gekriegt bei der schönen Müllerin.*
* **Erklaere mir kurz etwas ueber Bobo will der.** — *Bobo will der Puppe das Hemd ausziehen, aber das kann er nicht allein.*
* **Erklaere mir kurz etwas ueber Sahne brauchen wir.** — *Sahne, brauchen wir aber eigentlich gar nicht, weil wir das machen den Kaiserschmarrn.*
* **Erklaere mir kurz etwas ueber Mama kocht doch.** — *Mama kocht doch das Essen zu Ende, dann kommt sie wieder und dann setzt sie sich hierhin.*
* **Erklaere mir kurz etwas ueber Leo jetzt mache.** — *Leo, jetzt mache ich dir noch was, jetzt weiß ich, was du kriegst.*
* **Erklaere mir kurz etwas ueber Mone und Tommy.** — *Mone und Tommy bauen die Lokomotive zusammen, und ich baü en Tunnel.*
* **Erklaere mir kurz etwas ueber Onkel Tobi steigt.** — *Onkel Tobi steigt vom Wagen um bei ihnen anzufragen ob an Haus und Gartendingen irgendetwas mitzubringen..*
* **Erklaere mir kurz etwas ueber Das sieht man.** — *Das sieht man nicht so genau, aber so dick wie er ist, ist das sicher ein Mann.*
* **Erklaere mir kurz etwas ueber Nein erst mal.** — *Nein, erst mal diese Reihe nur alles, was ihr das Blatt mal wegnehmt, das seht ihr.*
* **Erklaere mir kurz etwas ueber Gummibärchen aber Gummibärchen.** — *Gummibärchen, aber Gummibärchen zum Mittagessen, zum Abendessen und sonstwann.*
* **Erklaere mir kurz etwas ueber Monchen wir angeln.** — *Monchen, wir angeln jetzt einmal alle Fische raus, und dann zieh ich dich erst mal an, damit wir hinterher keine...*
* **Erklaere mir kurz etwas ueber Bobos Großvater ist.** — *Bobos Großvater ist nämlich in das Krankenhaus gekommen, und Mama und Bobo gehen ihn besuchen.*
* **Erklaere mir kurz etwas ueber Simone jetzt gucken.** — *Simone, jetzt gucken wir mal in die Hose, ob Mone auch A_A in der Hose hat.*
* **Erklaere mir kurz etwas ueber Wilhelmine klettert hier.** — *Wilhelmine klettert hier rauf und runter wie nichts, wenn sie Lust hat.*
* **Erklaere mir kurz etwas ueber Fußgänger in dunkler.** — *Fußgänger in dunkler Kleidung sind im Nebel oder in der Dämmerung oft nicht gut zu sehen.*
* **Erklaere mir kurz etwas ueber Leo du hast.** — *Leo, du hast jetzt genug Erdbeeren gegessen, hm, es hast ganz zwei ganz große gehabt, du.*
* **Erklaere mir kurz etwas ueber Teichrohrsänger ist auch.** — *Teichrohrsänger ist auch nicht drin, aber ein Teichhuhn ist drin.*
* **Erklaere mir kurz etwas ueber Kakaobohnen gibt es.** — *Kakaobohnen gibt es nämlich wie Kaffeebohnen, gibt es auch Kakaobohnen.*
* **Erklaere mir kurz etwas ueber Heide hat mich.** — *Heide hat mich mal angerufen. da sprang Annette noch um neun da rum. ich hörte immer Annettes Stimmchen.*
* **Erklaere mir kurz etwas ueber Moment ja Augenblick.** — *Moment, ja, Augenblick, ich muss das bloß noch abtrocknen hier, hm.*
* **Erklaere mir kurz etwas ueber Leo ich gucke.** — *Leo, ich gucke nur mal ganz kurz hoch, ob auch alles in Ordnung verläuft.*
* **Erklaere mir kurz etwas ueber Gold zu finden.** — *Gold zu finden ist schon schwierig, die Beute aber dann heil nach Hause zu bringen ist ein wahres Abenteuer.*
* **Erklaere mir kurz etwas ueber Mensch so gründlich.** — *Mensch so gründlich so gründlich wurde die noch noch nie sauber gemacht.*
* **Erklaere mir kurz etwas ueber Entenkücken schwimmen oder.** — *Entenkücken schwimmen oder laufen fast immer hinter ihrer Mutter her.*
* **Erklaere mir kurz etwas ueber Leo geh doch.** — *Leo, geh doch mal wieder rein, ihr müsst doch noch ein_paar Minuten aufnehmen.*
* **Erklaere mir kurz etwas ueber Leo jetzt musst.** — *Leo, jetzt musst du Quietscheente fragen, ob es ihr auch gefallen hat.*
* **Erklaere mir kurz etwas ueber Sanitäter da wollen.** — *Sanitäter, da wollen sie eine Maus retten, die in das Klo gefallen ist.*
* **Erklaere mir kurz etwas ueber Ja jeder von.** — *Ja, jeder von uns baut einen Turm und da machen wir einen Tunnel draus, Arne.*
* **Erklaere mir kurz etwas ueber Ernie ist ja.** — *Ernie ist ja manchmal ein_bisschen ungeschickt, dass er die richtig ausschlürfen kann.*
* **Erklaere mir kurz etwas ueber Na das ist.** — *Na, das ist ja mal wieder ein anderes Bilderbuch bei uns im Dorf.*
* **Erklaere mir kurz etwas ueber Und die Leute.** — *Und die Leute reparieren das Dach, dann haben sie wieder Augen, dann haben die wieder ganz.*
* **Erklaere mir kurz etwas ueber Er sagt dann.** — *Er sagt dann zum Pferd, hört dann den Hund und sagt, Doc, also, wie.*
* **Erklaere mir kurz etwas ueber Würfellaufspiel von zwei.** — *Würfellaufspiel von zwei bis acht Spielern, von acht bis neun und neunzig Jahren.*
* **Erklaere mir kurz etwas ueber Leo dann brauchen.** — *Leo, dann brauchen wir eigentlich nicht weiter aufnehmen eigentlich, hm.*
* **Erklaere mir kurz etwas ueber Schatzeli lass doch.** — *Schatzeli, lass doch mal los, du darfst 's doch gleich wieder nehmen.*
* **Erklaere mir kurz etwas ueber Leo ich wir.** — *Leo, ich wir müssen ein_bisschen in deinem Zimmer aufräumen, Schatz.*
* **Erklaere mir kurz etwas ueber Leo jetzt bitte.** — *Leo, jetzt bitte nicht rumkrakeelen, ich verstehe dich nicht, wenn du weinst.*
* **Erklaere mir kurz etwas ueber Punkt und jetzt.** — *Punkt, und jetzt schreib noch drunter Pauline, das ist die Autorin, die Pauline.*
* **Erklaere mir kurz etwas ueber Elke sie hat.** — *Elke sie hat doch gesagt wir müssen das Bild fertig haben mit den Lauben und mit den Häusern.*
* **Erklaere mir kurz etwas ueber FrauRigol hat mal.** — *Frau_Rigol hat mal einen richtigen Einkaufsbummel gemacht im Spielzeuggeschäft.*
* **Erklaere mir kurz etwas ueber Leo das sind.** — *Leo, das sind die Aufzeichnungen, die legen wir mal, hm, hier rauf.*
* **Erklaere mir kurz etwas ueber Pauline wir machen.** — *Pauline, wir machen das Pflaster drauf, und eine Minute später,, machst de es wieder ab.*
* **Erklaere mir kurz etwas ueber Mutti spielen wir.** — *Mutti spielen wir nachher mal wir Drei gegeneinander, du, ich und der Papa.*
* **Erklaere mir kurz etwas ueber Maxe wenn du.** — *Maxe, wenn du jetzt blau würfelst, dann kriegste 's mit mir zu tun.*
* **Erklaere mir kurz etwas ueber Mama mag das.** — *Mama mag das nicht, wenn du deinen Pulli so weit ziehst, mein Schatz.*
* **Erklaere mir kurz etwas ueber Oma ist der.** — *Oma ist der Welt beste Brückenrepariererin, Leo, musst du wissen.*
* **Erklaere mir kurz etwas ueber Leo weißte diese.** — *Leo, weißte, diese Woche ist das nicht so günstig, weil wir ja noch morgen nochmal Tonbandaufnahme machen müssen.*
* **Erklaere mir kurz etwas ueber Bill ja ich.** — *Bill ja, ich versuche mal, nachher anzurufen, ob Bill da ist, Leo.*
* **Erklaere mir kurz etwas ueber Oma kriegt gleich.** — *Oma kriegt gleich Schock, wenn se sieht, wie ich ihre Wolle verknotet habe.*
* **Erklaere mir kurz etwas ueber Mäuse können ja.** — *Mäuse können ja nicht so lange Beine haben wie Menschen, hm, oder Hunde.*
* **Erklaere mir kurz etwas ueber Glück gehabt weil.** — *Glück gehabt,, weil es so schön geschneit hat und weil mer doch irgendwo fahren konnte.*
* **Erklaere mir kurz etwas ueber Dann bin ich.** — *Dann bin ich ja zwischen den ersten beiden kleinen, blauen Häusern.*
* **Erklaere mir kurz etwas ueber Niklas es ist.** — *Niklas, es ist der Cosima ihr Spielzeug und wenn du mitspielen willst, dann frage sie bitte.*
* **Erklaere mir kurz etwas ueber Mama hat doch.** — *Mama hat doch die wenigstens, da kannst du ihr das doch mal gönnen.*
* **Erklaere mir kurz etwas ueber Leo warte warte.** — *Leo, warte warte warte, ich sehe schon, nein nein nein nein nein.*
* **Erklaere mir kurz etwas ueber Andy ich habe.** — *Andy, ich habe dir schon mal gesagt, du sollst dich vernünftig hinsetzen.*
* **Erklaere mir kurz etwas ueber Mama warum dürfen.** — *Mama, warum dürfen denn Frösche eigentlich gar nicht in der Nase bohren und da sagt sie, weil ihnen der Finger i...*
* **Erklaere mir kurz etwas ueber Valentinchen was kann.** — *Valentinchen, was kann ich dir denn geben, damit du dich ein_bisschen freust, guck mal.*
* **Erklaere mir kurz etwas ueber Lobster darf bei.** — *Lobster darf bei dir mitspielen, das wird mir sonst zu unübersichtlich.*
* **Erklaere mir kurz etwas ueber Leo zeig der.** — *Leo, zeig der Mechthild doch mal das schicke neue Auto, was du von Swantje geschenkt gekriegt hast.*
* **Erklaere mir kurz etwas ueber Leo hier hat.** — *Leo, hier hat eine Omi ein und vierzig Tausender in das Klo geschüttet.*
* **Erklaere mir kurz etwas ueber Ich habe schon.** — *Ich habe schon mit der Mama gesprochen, dass wir da nichts drüber sagen.*
* **Erklaere mir kurz etwas ueber Leo nicht nicht.** — *Leo, nicht nicht drauf treten, da ist mein Fuß drunter, das tut weh, jetzt schauen wir einmal hier nach.*
* **Erklaere mir kurz etwas ueber Und jetzt eins.** — *Und jetzt eins runter noch, dann merkst du, dass es nicht immer so leicht ist.*
* **Erklaere mir kurz etwas ueber Mone hat immer.** — *Mone hat immer gesagt, nein nein, ich mag nicht Karussell fahren, ich hab Angst.*
* **Erklaere mir kurz etwas ueber Herr Merhedin hat.** — *Herr Merhedin hat eine ganz kleine Wohnung 1. einen ganz kleinen Flur und eine winzige Dusche 1..*
* **Erklaere mir kurz etwas ueber Oh Mann aber.** — *Oh Mann, aber der untere lässt sich ja überhaupt nicht mehr bewegen, Arno, hm.*
* **Erklaere mir kurz etwas ueber Leo ich lese.** — *Leo, ich lese dir eine Geschichte vor, und dann gehen wir zum Baden.*
* **Erklaere mir kurz etwas ueber Leo jetzt du.** — *Leo, jetzt du bleib mal hier ein_bisschen drin, Leo, wir machen hier noch Tonbandaufnahme.*
* **Erklaere mir kurz etwas ueber Schweinchen das dumme.** — *Schweinchen, das dumme Ding, das läuft jetzt auch auf den Gleisen herum, das sollte es nicht machen.*
* **Erklaere mir kurz etwas ueber Tommy kann sich.** — *Tommy kann sich daneben setzen, und du zeigst ihm mal das Bild von dem von den kranken Kindern.*
* **Erklaere mir kurz etwas ueber MariekeSchatz ich ziehe.** — *Marieke_Schatz ich ziehe dir mal einmal kurz die Hose aus, Strumpfhose reicht, sonst schwitzt du ja sofort.*
* **Erklaere mir kurz etwas ueber Mama den Flummi.** — *Mama, den Flummi hab ich etwa so hoch geworfen, hab ihn aufgefangen.*
* **Erklaere mir kurz etwas ueber Weichen ist was.** — *Weichen ist was für fortgeschrittene Ingenieure, wie deinen Papa und dich.*
* **Erklaere mir kurz etwas ueber Thomas hier dein.** — *Thomas, hier dein, dein, hier dein, hier da, nein Mone hinlegen. hier hin. gehört das.*
* **Erklaere mir kurz etwas ueber Es muss dir.** — *Es muss dir klar sein, du sollst so viel wie möglich schaffen, bis ich Halt sage.*
* **Erklaere mir kurz etwas ueber Schnecke kann ich.** — *Schnecke kann ich glaube ich auch, Schnecke ist sehr dankbar, Leo.*
* **Erklaere mir kurz etwas ueber Dann kann Ihr.** — *Dann kann Ihr gleich nach dem Spaziergang den Ihm hier mit Mama und Papa macht sich dann an das bett.*
* **Erklaere mir kurz etwas ueber Und heute Morgen.** — *Und heute Morgen hat sie dann halb acht wecken müssen, bis wir zum Fokus kamen.*
* **Erklaere mir kurz etwas ueber Hanna läuft glaube.** — *Hanna läuft, glaube ich, gerade über einen der Zebrastreifen, mit ihrem Papa.*
* **Erklaere mir kurz etwas ueber Cosima du weißt.** — *Cosima, du weißt, dass ich nicht mag, wenn man mit dem Essen spielt.*
* **Erklaere mir kurz etwas ueber Leo jetzt heul.** — *Leo, jetzt heul dich erstmal aus, dann können wir nachher weitermachen.*
* **Erklaere mir kurz etwas ueber Leo deine Nase.** — *Leo, deine Nase läuft und läuft heute, das ist ja eine Schande, warte.*
* **Erklaere mir kurz etwas ueber Leo was hast.** — *Leo, was hast ein du für ein Massaker wieder hier auf deinem Sweat_Shirt.*
* **Erklaere mir kurz etwas ueber Pauline sammel erst.** — *Pauline, sammel erst nochmal die anderen Schächtelchen bitte ein.*
* **Erklaere mir kurz etwas ueber Regenbogenfisch Regenbogenfisch warte.** — *Regenbogenfisch Regenbogenfisch, warte auf mich, gib mir doch eine von deinen Glitzerschuppen.*
* **Erklaere mir kurz etwas ueber Autofahrer komm mal.** — *Autofahrer, komm mal schnell hier runter von den Schienen, da dürfen nur die Züge fahren.*
* **Erklaere mir kurz etwas ueber Mülltüte ist ja.** — *Mülltüte ist ja da hinten, da kannst es ja dann gleich reinpacken, die die nicht mehr funktionieren.*
* **Erklaere mir kurz etwas ueber Niklas nein du.** — *Niklas nein, du weißt, dass ich das net mag so wild in die Sachen reinfahren, dass alles auseinander fällt.*
* **Erklaere mir kurz etwas ueber Mama hat heute.** — *Mama hat heute einen Wagen gekauft für das Baby, einen Stubenwagen.*
* **Erklaere mir kurz etwas ueber Marieke das ist.** — *Marieke, das ist unfair, wenn ich dir sage, du sollst nicht doll drücken, dann musst du nicht extra nochmal rich...*
* **Erklaere mir kurz etwas ueber Eule muss das.** — *Eule muss das Kamel gut festhalten, nicht, dass ein Malheur gibt.*
* **Erklaere mir kurz etwas ueber Osterhase du trinkst.** — *Osterhase, du trinkst Bier, du bist doch noch gar nicht erwachsen.*
* **Erklaere mir kurz etwas ueber Swantje kommt gleich.** — *Swantje kommt gleich, warte nur ab, du musst mit auf den Fotos gucken.*
* **Erklaere mir kurz etwas ueber Leo Joghurt kann.** — *Leo, Joghurt kann man nicht austrinken, wenn er so dickflüssig ist.*
* **Erklaere mir kurz etwas ueber Hannah war viereinhalb.** — *Hannah war viereinhalb Jahre alt und sah aus wie viele andere Kinder auch.*
* **Erklaere mir kurz etwas ueber Baureihe vier hundert.** — *Baureihe vier hundert fünf und siebzig, früher zwei hundert fünf und siebzig, ehemals B_R_Ein hundert fünf und s...*
* **Erklaere mir kurz etwas ueber Und jetzt muss.** — *Und jetzt muss man genau nicht so weit, das ist die erste Aufgabe schon hier.*
* **Erklaere mir kurz etwas ueber Schnitzi da warst.** — *Schnitzi, da warst du aber in der Technik schon mal besser, das ist doch der Puffer,, der Puffer.*
* **Erklaere mir kurz etwas ueber Erdbeermarmelade hat sie.** — *Erdbeermarmelade hat sie mitgebracht, genau das, was Frau jetzt braucht.*
* **Erklaere mir kurz etwas ueber Leo du solltest.** — *Leo, du solltest besser mal schauen, was ich gerade umgelegt habe, Apfelbaum und Birne.*
* **Erklaere mir kurz etwas ueber Tommy und Chrißie.** — *Tommy und Chrißie und Nina war 'n heute überhaupt nicht in der Sandkiste.*
* **Erklaere mir kurz etwas ueber Gans ist einbisschen.** — *Gans ist ein_bisschen aufgeregt, deshalb fällt sie ja immer fast in Ohnmacht, aber jetzt darf sie zum Löwen vorg...*
* **Erklaere mir kurz etwas ueber Moment Vorsicht Vorsicht.** — *Moment, Vorsicht Vorsicht Vorsicht Vorsicht Vorsicht Vorsicht Vorsicht Vorsicht Vorsicht.*
* **Erklaere mir kurz etwas ueber Wilhelmine das ist.** — *Wilhelmine, das ist Leos Hausschuh, den musst du nicht unbedingt aufessen.*
* **Erklaere mir kurz etwas ueber Würfellaufspiel für zwei.** — *Würfellaufspiel für zwei bis acht Spieler von acht bis neun neunzig.*
* **Erklaere mir kurz etwas ueber Simone wenn du.** — *Simone, wenn du deinen Mantel da weiter anhast und der dir von den Schultern rutscht.*
* **Erklaere mir kurz etwas ueber Leo das tust.** — *Leo, das tust du ganz bestimmt nicht, sonst gibt es echt Stress mit mir.*
* **Erklaere mir kurz etwas ueber Ja aber so.** — *Ja, aber so kleine Texte zu lesen, weißt du ja, das ist dann noch etwas schwierig.*
* **Erklaere mir kurz etwas ueber Wenn irgendetwas ist.** — *Wenn irgendetwas ist, was man nicht kann und zum Andenken an die Zeit hier.*
* **Erklaere mir kurz etwas ueber Minden in Westfalen.** — *Minden, in Westfalen, da wenn wir mit dem,, wenn wir im Zug nach Osnabrück gefahren sind, Leo, dann sind wir übe...*
* **Erklaere mir kurz etwas ueber ICE fahren ist.** — *ICE fahren ist so eine Sache, ich glaube nicht, dass das klappt, du, hm.*
* **Erklaere mir kurz etwas ueber Jubel ganz toll.** — *Jubel, ganz toll gemacht, das war eine tolle Idee, da wäre ich erst gar nicht drauf gekommen, du.*
* **Erklaere mir kurz etwas ueber Hilfe Hilfe hilf.** — *Hilfe, Hilfe, hilf mir doch, sonst schießt dich der Jäger tot, armes Häschen komm herein.*
* **Erklaere mir kurz etwas ueber Monchen wir wollen.** — *Monchen, wir wollen doch gleich die Wurst schneiden für 'n Nudelauflauf.*
* **Erklaere mir kurz etwas ueber Kekse du du.** — *Kekse, du, du kannst noch ein_bisschen, guck mal da ist noch Brötchen.*
* **Erklaere mir kurz etwas ueber Maxe kann mir.** — *Maxe kann mir nochmal n Löffel geben, daß wir nochmal meinen Kaffee umrühren.*
* **Erklaere mir kurz etwas ueber Gold ist ein.** — *Gold ist ein sehr, sehr wertvolles Metall, Leo, und viele Leute sind ganz scharf darauf etwas davon zu haben.*
* **Erklaere mir kurz etwas ueber Leo das Telefon.** — *Leo, das Telefon fehlt mir jetzt hier gerade noch so ein_bisschen.*
* **Erklaere mir kurz etwas ueber Der kleine Junge.** — *Der kleine Junge, der steht da und hat sich gerade ein schlabberiges, ne liegt gerade auf.*
* **Erklaere mir kurz etwas ueber Leo das spielen.** — *Leo, das spielen wir aber erst, wenn das andere weggepackt ist, komm mal her.*
* **Erklaere mir kurz etwas ueber Maxe versteht überhaupt.** — *Maxe versteht überhaupt nicht was du sagst, wenn du immer en Lala im Mund hast.*
* **Erklaere mir kurz etwas ueber Geburtstag hm wer.** — *Geburtstag, hm, wer hat ein als nächstes Geburtstag, erstmal überlegen.*
* **Erklaere mir kurz etwas ueber Leo frühstücke doch.** — *Leo, frühstücke doch erstmal was, hm, und dann kannst du noch Karten spielen.*
* **Erklaere mir kurz etwas ueber Leo schimpf nochmal.** — *Leo, schimpf nochmal mit dem Autofahrer und sag, er soll nicht immer auf dem Gleis fahren.*
* **Erklaere mir kurz etwas ueber Dankeschön dann kann.** — *Dankeschön, dann kann ich das Segel ja noch ein bisschen größer malen.*
* **Erklaere mir kurz etwas ueber Schmeckt Das war.** — *Schmeckt Das war wahrscheinlich ein Fehler, dir das Käsebrot zu du auch Durst.*
* **Erklaere mir kurz etwas ueber Kindchen das kann.** — *Kindchen, das kann doch nicht so weiter gehen, dass du jeden Bewerber abweisst.*
* **Erklaere mir kurz etwas ueber Leo ich stelle.** — *Leo, ich stelle die mal lieber hier oben hin, hoffe mal, dass die hier den Empfang nicht stört.*
* **Erklaere mir kurz etwas ueber Mama und Papa.** — *Mama und Papa gehen nämlich abends in das Theater oder in das Kino.*
* **Erklaere mir kurz etwas ueber Cosima wenn du.** — *Cosima, wenn du es nicht haben möchtest, dann kann es der Niklas ham.*
* **Erklaere mir kurz etwas ueber Leo sie wird.** — *Leo, sie wird sich zu Tode erschrecken und wird laut laut schreien.*
* **Erklaere mir kurz etwas ueber Leo musste keine.** — *Leo, musste keine Angst vor haben, die tun dir nichts diese Wattebäusche.*
* **Erklaere mir kurz etwas ueber Pütti so wirst.** — *Pütti, so wirst du in deinem Leben nich mehr einen ganzen Tag belunkert.*
* **Erklaere mir kurz etwas ueber Simon bleib mal.** — *Simon, bleib mal mit den Füßen da auf der Kante und dann vorsichtig wieder absteigen.*
* **Erklaere mir kurz etwas ueber Peter hat gesucht.** — *Peter hat gesucht gesucht und ich hör dann abends immer was klappern.*
* **Erklaere mir kurz etwas ueber Leo ich müsst.** — *Leo, ich müsst mal noch Kartoffeln aufsetzen für ein Kartoffelsalat.*
* **Erklaere mir kurz etwas ueber LeoNachname ich glaube.** — *Leo_Nachname, ich glaube, du hast dich gerade ein_bisschen vertan.*
* **Erklaere mir kurz etwas ueber Schmalz in den.** — *Schmalz in den Kasten, morgen wollen wir fasten, übermorgen Lämmlein streicheln, das soll sagen.*
* **Erklaere mir kurz etwas ueber Mama macht erstmal.** — *Mama macht erstmal die Schale ab, und dann schneid's du die Hälfte klein.*
* **Erklaere mir kurz etwas ueber VetterKurt holt eine.** — *Vetter_Kurt holt eine kleine Lampe und dann lesen wir uns immer was vor.*
* **Erklaere mir kurz etwas ueber Mama trinkt Kaffee.** — *Mama trinkt Kaffee, Bobo trinkt Apfelsaftschorle und Papa schneidet sich ein Stück vom Kuchen ab.*
* **Erklaere mir kurz etwas ueber Eigenname wir wollen.** — *Eigenname wir wollen das aber anders lesen was auf der rechten Seite steht.*
* **Erklaere mir kurz etwas ueber Eisenbahn räum ich.** — *Eisenbahn räum ich dann, glaube ich, mal rein, wenn du mit der gerade nicht spielen willst.*
* **Erklaere mir kurz etwas ueber Leo guck immer.** — *Leo, guck immer hin, wenn du den Becher nimmst, hm, und wenn du ihn wieder absetzt auch, immer hingucken.*
* **Erklaere mir kurz etwas ueber Ich habe eh.** — *Ich habe eh gedacht, dass man die mal wieder ins Wohnzimmer bringen könnte.*
* **Erklaere mir kurz etwas ueber Papa kommt gleich.** — *Papa kommt gleich wieder, Leo, dann macht er mit dir auch noch ein roten Zug.*
* **Erklaere mir kurz etwas ueber Leo aber es.** — *Leo, aber es ist oft so, dass die Busse das nicht wissen, dann halten die überhaupt gar nicht, die Busfahrer.*
* **Erklaere mir kurz etwas ueber Osterhase will eine.** — *Osterhase will eine neue Windel, Osterhase braucht keine Windel anziehen.*
* **Erklaere mir kurz etwas ueber Mone ist jetzt.** — *Mone ist jetzt wieder das das Kind und Maria ist wieder die Mama und Maxe ist wieder der Papa.*
* **Erklaere mir kurz etwas ueber Leo kannst du.** — *Leo, kannst du kurz mal den die Mikrofone selber unterhalten, weil ich will mal noch schnell geschwind eine Wind...*
* **Erklaere mir kurz etwas ueber Triebwagen die kann.** — *Triebwagen, die kann auch auch auf beiden Seiten fahren, und im I.*
* **Erklaere mir kurz etwas ueber Papa und Mama.** — *Papa und Mama sind auch schon mal vom Flughafen hier in Leipzig geflogen.*
* **Erklaere mir kurz etwas ueber Simone du siehst.** — *Simone, du siehst einfach die Grenzen unserer unserer Liberalität.*
* **Erklaere mir kurz etwas ueber Caroline auf welchem.** — *Caroline auf welchem Spielplatz ward ihr denn heute mit der Susanne. mit der Rutsche.*
* **Erklaere mir kurz etwas ueber Fläschchen trinken weil.** — *Fläschchen trinken, weil sie ja dann durch die Nase atmen müssen.*
* **Erklaere mir kurz etwas ueber Monchen nachher gibt.** — *Monchen, nachher gibt 's auch Mittageßen, dann kriegste was anderes.*
* **Erklaere mir kurz etwas ueber Quatsch du bist.** — *Quatsch, du bist doch letztes Mal die letzten Male immer so glücklich da reingerannt und hast gesagt, da sind di...*
* **Erklaere mir kurz etwas ueber Wilhelmine nimm mal.** — *Wilhelmine, nimm mal die Hand aus dem Mund, dann kannst du besser trinken.*
* **Erklaere mir kurz etwas ueber Lars Kleiner hab.** — *Lars Kleiner hab ich glaube ich keine, aber zwei Videos von kleinen Eisbären.*
* **Erklaere mir kurz etwas ueber Wilhelmine macht gerade.** — *Wilhelmine macht gerade hoffentlich noch ein Weilchen ein Schläfchen.*
* **Erklaere mir kurz etwas ueber Vorsicht Wilhelmine pass.** — *Vorsicht, Wilhelmine, pass auf, eine braucht man eine leere flache Dose, kleine Steine, Klebeband, Schere, Papie...*
* **Erklaere mir kurz etwas ueber Maxe gibste mir.** — *Maxe gibste mir mal die Medizin da oben runter, da kann die Simone die Medizin drauf träufeln.*
* **Erklaere mir kurz etwas ueber Pauline das Gehampel.** — *Pauline, das Gehampel auf dem Schoß, das kann ich nicht aushalten.*
* **Erklaere mir kurz etwas ueber Kerstin gucke mal.** — *Kerstin, gucke mal, zeig doch mal dem Wauwau, wo der andere Kuchen ist.*
* **Erklaere mir kurz etwas ueber Monchen da hinten.** — *Monchen, da hinten liegt noch 'n Stück Wurst auf 'm Stuhl bei dir.*
* **Erklaere mir kurz etwas ueber Leo jetzt können.** — *Leo, jetzt können wir nicht gehen, weil die Läden haben jetzt schon zu.*
* **Erklaere mir kurz etwas ueber Mone Rutschbahn kaputt.** — *Mone Rutschbahn kaputt Mone Rutschbahn kaputt Mone Rutschbahn kaputt, Thomas auch ein Kuchen.*
* **Erklaere mir kurz etwas ueber Guck hier stehen.** — *Guck, hier stehen die ganzen Leute, die in den Urlaub fahren wollen.*
* **Erklaere mir kurz etwas ueber Leo hol mal.** — *Leo, hol mal noch zwei, drei Autos, ich glaube, die brauchen wir noch, wir machen einen großen Tunnel gleich, ho...*
* **Erklaere mir kurz etwas ueber Leo das mit.** — *Leo, das mit dem Lautsprecher ist irgendwie so eine schwierige Sache.*
* **Erklaere mir kurz etwas ueber Gräten sollte man.** — *Gräten sollte man nicht verschlucken Leo, das ist ganz unangenehm.*
* **Erklaere mir kurz etwas ueber Opa Henry hat.** — *Opa Henry hat kein keine Email, Leo, stell dir das vor, nur die Oma Anna.*
* **Erklaere mir kurz etwas ueber Lochen ne des.** — *Lochen ne des machen wir morgen wieder. morgen wieder Schatz. es ist schon.*
* **Erklaere mir kurz etwas ueber Wilhelmine du darfst.** — *Wilhelmine, du darfst nicht so kneifen, das tut einfach schrecklich weh.*
* **Erklaere mir kurz etwas ueber Leo komm mal.** — *Leo, komm mal her, ich glaube, wir müssen mal kurz Nase schnauben, das hört sich ja fürchterlich an.*
* **Erklaere mir kurz etwas ueber Pärchen ja die.** — *Pärchen, ja, die müssen immer zusammenpassen, guck, pass mal auf.*
* **Erklaere mir kurz etwas ueber Leo wenn die.** — *Leo, wenn die Sachen da unten stehen, musst du damit rechnen, dass Wilhelmine mal drangeht.*
* **Erklaere mir kurz etwas ueber Merit nein das.** — *Merit, nein, das ist nicht zum Bemalen, guck mal, das ist ja das Spielzeug, was die Oma dir mitgebracht hat.*
* **Erklaere mir kurz etwas ueber Piggy versucht es.** — *Piggy versucht es auf ungewöhnliche Weise, aber ohne den rechten Erfolg.*
* **Erklaere mir kurz etwas ueber Maxe nimmt alles.** — *Maxe nimmt alles auf 'n Tonband auf und wenn du mal groß bist Mone, wenn de mal groß bist, dann hören wir uns da...*
* **Erklaere mir kurz etwas ueber Leo und vorallem.** — *Leo, und vor_allem wir gucken mal noch kurz bitte ein frisches Halstuch für dich.*
* **Erklaere mir kurz etwas ueber Leo vielleicht können.** — *Leo, vielleicht können wir es auch von der Steuer absetzen, als Arbeitsmaterialien.*
* **Erklaere mir kurz etwas ueber Mensch die Löffel.** — *Mensch, die Löffel brauche ich alle noch für die Medizin vom Baby, Mensch.*
* **Erklaere mir kurz etwas ueber Kindchen nun wart.** — *Kindchen, nun wart ein Augenblick, sonst muss ich jetzt aufhören, das kostet uns nur Zeit.*
* **Erklaere mir kurz etwas ueber Leo lass mal.** — *Leo, lass mal die Füße vom vom Dings hier,, sonst muss ich das Mikrofon woanders hinstellen, wenn du da immer mi...*
* **Erklaere mir kurz etwas ueber Schweinchen Schweinchen dir.** — *Schweinchen, Schweinchen, dir ist ja gott_sei_dank gar nichts passiert.*
* **Erklaere mir kurz etwas ueber Das sind so.** — *Das sind so die Sachen, die wir fast immer in den Schwimmbad nehmen.*
* **Erklaere mir kurz etwas ueber Stefan hat gesagt.** — *Stefan hat gesagt, ich spiele heute den ganzen Tag nicht mit dir.*
* **Erklaere mir kurz etwas ueber Mama versucht da.** — *Mama versucht da das Papier da nochmal so ein bisschen rauszuziehen, so.*
* **Erklaere mir kurz etwas ueber Cosima guck mal.** — *Cosima, guck mal in jetzt bitte nicht guck mal in der untersten Reihe.*
* **Erklaere mir kurz etwas ueber Simon der kann.** — *Simon, der kann aber nicht fliegen, und Aufzug fahren kann er auch nicht, weil er so lang ist.*
* **Erklaere mir kurz etwas ueber Leo ich finde.** — *Leo, ich finde, wir haben heute deinem Bäuchlein schon relativ viel zugemutet.*
* **Erklaere mir kurz etwas ueber Martina du brauchst.** — *Martina du brauchst ja nicht die ganze Berichtigung abzuschreiben sondern nur die einzelnen Sätze.*
* **Erklaere mir kurz etwas ueber Von da dritten.** — *Von da dritten nein da wo drei blaue Ho Ho Häuser sch stehen bin ich.*
* **Erklaere mir kurz etwas ueber Niklas du musst.** — *Niklas, du musst fragen, wenn du etwas benutzen willst, was der Cosima gehört.*
* **Erklaere mir kurz etwas ueber FrauRigol du musst.** — *Frau_Rigol, du musst nur stopp sagen, wenn du meinst, das ist der beste.*
* **Erklaere mir kurz etwas ueber Schnatterliese und ihre.** — *Schnatterliese. und ihre kleinen Kinder. und wer schwimmt hier auf dem See.*
* **Erklaere mir kurz etwas ueber Caroline jetzt mach.** — *Caroline. jetzt mach mal schnell. damit wir endlich. damit wir frühstücken können.*
* **Erklaere mir kurz etwas ueber Leo nein bleib.** — *Leo, nein, bleib hier, wir machen einen aus Knete, das findet Eichi viel toller als einen Plastikbecher.*
* **Erklaere mir kurz etwas ueber Hund drin da.** — *Hund drin, da ist ein Hund drin, im Kinderwagen, ist das nicht eine Sensation.*
* **Erklaere mir kurz etwas ueber Moment ich muss.** — *Moment, ich muss mal kurz gucken, Leo, hier sind Pralinen, guck mal.*
* **Erklaere mir kurz etwas ueber LeoNachname du ziehst.** — *Leo_Nachname, du ziehst mal gleich deine Jeans aus bitte und dein Shirt und ziehst die Shorts an, wenn du die an...*
* **Erklaere mir kurz etwas ueber Leo das noch.** — *Leo, das noch nicht aufmachen, das kommt später dran, hm, das noch nicht aufmachen.*
* **Erklaere mir kurz etwas ueber Leo weil ich.** — *Leo, weil ich Essen auch dafür mache, dass dass es euch schmeckt.*
* **Erklaere mir kurz etwas ueber Dann können wir.** — *Dann können wir, dann können wir immer zusammenbleiben und tätärä.*
* **Erklaere mir kurz etwas ueber Leo du du.** — *Leo, du du wolltest ein Brot haben, also jetzt iss es bitte auch.*
* **Erklaere mir kurz etwas ueber Schraube raufstecken Unterlegscheibchen.** — *Schraube raufstecken, Unterlegscheibchen und jetzt musst du noch die Mutter holen.*
* **Erklaere mir kurz etwas ueber Mone nimmt sich.** — *Mone nimmt sich mit 'm großen Löffel mal eine schöne Portion Cornflakes.*
* **Erklaere mir kurz etwas ueber Caroline hat heute.** — *Caroline hat heute morgen schon 1. ein unregelmässiges Verb 1. unregelmässig konjugiert..*
* **Erklaere mir kurz etwas ueber Michel hat nämlich.** — *Michel hat nämlich mal ein kleines Ferkel gerettet vor seiner Muttersau.*
* **Erklaere mir kurz etwas ueber Wilhelmine hat die.** — *Wilhelmine hat die im Mund, das sieht ja auch ganz allerliebst aus.*
* **Erklaere mir kurz etwas ueber Bretter und ein.** — *Bretter und ein Päckchen Nägel von dem Schreiner in de der Stadt wird erledigt Nachbar Kregel..*
* **Erklaere mir kurz etwas ueber Leo ich komme.** — *Leo, ich komme mal gleich wieder, ich muss mir nur mal ein Paar Socken anziehen, mir es kalt.*
* **Erklaere mir kurz etwas ueber Robert du wolltest.** — *Robert, du wolltest doch auch nochmal kommen und dir den Affen angucken.*
* **Erklaere mir kurz etwas ueber Ja und wir.** — *Ja, und wir haben mal, als wir bei der Jule waren, die kennst du ja nicht, da haben wir gespielt.*
* **Erklaere mir kurz etwas ueber Papa Sehnsucht nach.** — *Papa Sehnsucht nach dir hatte, dann hat er schnell ein Bild vom Leuchtturm gemacht.*
* **Erklaere mir kurz etwas ueber Kai versuch du.** — *Kai, versuch du mal, ob du hier die Öffnung findest auf der Seite.*
* **Erklaere mir kurz etwas ueber Leo hat leider.** — *Leo hat leider auch noch ein_paar Bücher, also, dann stapeln wir das heute.*
* **Erklaere mir kurz etwas ueber Frau Name ich.** — *Frau Name, ich gebe ihnen glaub ich mal lieber eine größere Tasche mit.*
* **Erklaere mir kurz etwas ueber Leo ich wollte.** — *Leo, ich wollte ja mal gucken, wieviel du gewogen hast bei deiner U_Vier.*
* **Erklaere mir kurz etwas ueber Anno An Ich.** — *Anno, An Ich kann noch ein bisschen mitspielen, weil die sind sowieso erstmal Spuren.*
* **Erklaere mir kurz etwas ueber Wenn du hier.** — *Wenn du hier runter drückst und dann loslässt, guck, pass auf, eins, zwei, hup.*
* **Erklaere mir kurz etwas ueber Maxe muß mal.** — *Maxe muß mal gucken, in seinem Zimmer, ob er da noch Streichhölzer findet.*
* **Erklaere mir kurz etwas ueber Simon würde da.** — *Simon würde da auch gerne wohnen aber guck, hier steht ja auch das Schild, wer da wohnt.*
* **Erklaere mir kurz etwas ueber Lämmchen ist ist.** — *Lämmchen ist ist ist heute bei meiner Frühstücks_Party eingeladen.*
* **Erklaere mir kurz etwas ueber Caroline bildet jetzt.** — *Caroline bildet jetzt auch schon Sätze. so mit kausalen Relationen. einfach so nebeneinander gestellt 2..*
* **Erklaere mir kurz etwas ueber Malefiz ist auch.** — *Malefiz ist auch nicht ohne Tücke,, warte mal, da muss ich auch nochmal gerade kurz gucken, wie Malefiz so genau...*
* **Erklaere mir kurz etwas ueber Und Und meine.** — *Und Und meine meine Kugel Mutter und ist so Sohn, und das ist eins fertig.*
* **Erklaere mir kurz etwas ueber Vivien wollte ihre.** — *Vivien wollte ihre Kinderkassette hören und du wolltest deine Kinderkassette hören.*
* **Erklaere mir kurz etwas ueber China gegen Südvietnam.** — *China gegen Südvietnam, die haben sich wahrscheinlich um Insel geschlagen.*
* **Erklaere mir kurz etwas ueber Eule na dann.** — *Eule, na dann soll das Eule es nächste Mal machen, aber heute noch nicht.*
* **Erklaere mir kurz etwas ueber Leo da hat.** — *Leo, da hat es ein Erdbeben gegeben, da ist alles zusammengebrochen.*
* **Erklaere mir kurz etwas ueber Leo du kannst.** — *Leo, du kannst gleich noch was essen, guck mal, die Mama macht noch Brötchen.*
* **Erklaere mir kurz etwas ueber Leo du wart.** — *Leo, du wart mal, nicht reißen, weißt, ich muss hier auch ein_paar Dinge noch abheften.*
* **Erklaere mir kurz etwas ueber Leo nicht das.** — *Leo, nicht, das ist deine Medizin, die lass mal hier stehen, das wäre ganz fatal, wenn die umfällt.*
* **Erklaere mir kurz etwas ueber Leo ich will.** — *Leo, ich will mich ja nicht selber loben, aber ich glaube, das wird ein ziemlich großartiges Flugzeug.*
* **Erklaere mir kurz etwas ueber Leo wenn wir.** — *Leo, wenn wir Tonbandaufnahmen machen, können wir keine Kassetten hören.*
* **Erklaere mir kurz etwas ueber Postkarten sind größer.** — *Postkarten sind größer als die. als die Felder hier in dem. in dem Album, Leo.*
* **Erklaere mir kurz etwas ueber WilhelmineHanneNachname ja hinunter.** — *Wilhelmine_Hanne_Nachname, ja hinunter mit dir, mach nicht so ein Lärm.*
* **Erklaere mir kurz etwas ueber Mike würde sich.** — *Mike würde sich bestimmt ganz schön darüber beschweren, wenn du ihn.*
* **Erklaere mir kurz etwas ueber Schließlich liefert ihr.** — *Schließlich liefert ihr die persönliche Betreuerin einen ordentlich ausgefüllten Blatt als Anlage ab.*
* **Erklaere mir kurz etwas ueber Marieke wir können.** — *Marieke, wir können ja wieder wir haben ja schon ganz runde Keksbäuche.*
* **Erklaere mir kurz etwas ueber Manchmal passiert das.** — *Manchmal passiert das, da ist jemand gekommen, hat sie alle aufgefuttert.*
* **Erklaere mir kurz etwas ueber Leo du wirst.** — *Leo, du wirst nicht weinen, wenn die Christiane morgen da ist, bitte, ja.*
* **Erklaere mir kurz etwas ueber Reissalat eine Semmel.** — *Reissalat, eine Semmel, Paniermehl, Müsli, Naturjoghurt, Windelhosen, zwei Liter Milch.*
* **Erklaere mir kurz etwas ueber Helmut guck mal.** — *Helmut guck mal, der Weg war hier so schön, was sind da jetzt auch alles, allein von den Autos gegeben hat.*
* **Erklaere mir kurz etwas ueber Leo irgendwie ist.** — *Leo, irgendwie ist das ohne Anleitung ein_bisschen doof zu spielen.*
* **Erklaere mir kurz etwas ueber Seinen letzten Blick.** — *Seinen letzten Blick in den dunkelsten Ecken, was man hier so sehen kann.*
* **Erklaere mir kurz etwas ueber Donnerstag muss ich.** — *Donnerstag muss ich zum Augenarzt, dann dauert es noch mal vier Wochen, bis ich eine neue bekomme.*
* **Erklaere mir kurz etwas ueber Leo gibst du.** — *Leo, gibst du mir gib mal das Spucki_Tuch,, was da auf der braunen Decke liegt.*
* **Erklaere mir kurz etwas ueber RingelRangelRose Butter in.** — *Ringel_Rangel_Rose, Butter in der Dose, Schmalz in dem Kasten, morgen wollen wir fasten, übermorgen Lämmlein str...*
* **Erklaere mir kurz etwas ueber Cosima du trägst.** — *Cosima, du trägst jetzt ein, was du noch gelernt hast, und für die Ina nehmen wir ein neues Blatt.*
* **Erklaere mir kurz etwas ueber Mama ich war.** — *Mama, ich war ja schon fast den ganzen den ganzen Nachmittag da oben.*
* **Erklaere mir kurz etwas ueber Zucchini mit Kalbfleisch.** — *Zucchini mit Kalbfleisch gefüllt und mit Salbei gewürzt und mit Käse überbacken.*
* **Erklaere mir kurz etwas ueber Laster ja der.** — *Laster, ja, der Laster hat jetzt keinen Fahrer mehr, ja da hast du ganz recht, hm.*
* **Erklaere mir kurz etwas ueber Maren Thorsti und.** — *Maren, Thorsti und Leo, ich bin heute in Frankfurt angekommen und habe auch gleich meine Zimmer in Beschlag geno...*
* **Erklaere mir kurz etwas ueber Guck mal da.** — *Guck mal, da stehen noch ganz viele Autos und da sind Fahrradfahrer drin.*
* **Erklaere mir kurz etwas ueber Schatz das wird.** — *Schatz, das wird nicht klappen, weil ich einfach zu groß bin, wie soll ich denn da durch passen.*
* **Erklaere mir kurz etwas ueber Elefant und Giraffe.** — *Elefant und Giraffe und Zebra und Möwe, die wollen mal richtig schön essen gehen.*
* **Erklaere mir kurz etwas ueber Kerstin sollen wir.** — *Kerstin sollen wir mal ein_bisschen was spielen, mit deinen vielen Spielsachen.*
* **Erklaere mir kurz etwas ueber Leo also meine.** — *Leo, also meine meine Tunnelkonstruktionen sind so eine Sache, du.*
* **Erklaere mir kurz etwas ueber Grün ist die.** — *Grün ist die schönste, weil sie so lebendig ist, Schwarz ist die schönste, weil sie alle Farben in sich birgt.*
* **Erklaere mir kurz etwas ueber Mensch die hat.** — *Mensch, die hat so 'n Durchfall, weißte, des kommt auf einen Schlag.*
* **Erklaere mir kurz etwas ueber Leo das sieht.** — *Leo, das sieht ja echt ein_bisschen bescheiden aus, ich muss nachher mal Wettervorhersage hören.*
* **Erklaere mir kurz etwas ueber Leo du bisschen.** — *Leo, du bisschen leise, nicht den Stuhl durch die Gegend pfeffern.*
* **Erklaere mir kurz etwas ueber Leo mach nicht.** — *Leo, mach nicht so ein Lärm, sonst ziehe ich dir nie wieder Hausschuhe an.*
* **Erklaere mir kurz etwas ueber Entkalkerzeugs für die.** — *Entkalkerzeugs, für die Waschmaschine, damit die nicht mehr kaputtgeht.*
* **Erklaere mir kurz etwas ueber Leo sollen wir.** — *Leo, sollen wir noch einen Fisch oder zwei basteln, damit wir mehr Fische zum Angeln haben.*
* **Erklaere mir kurz etwas ueber Mama friert glaube.** — *Mama friert glaube ich gerade nur ein bisschen, weil sie gerade draußen war.*
* **Erklaere mir kurz etwas ueber Pauline setzt du.** — *Pauline, setzt du dich mal bitte ein bisschen bisschen weiter rüber.*
* **Erklaere mir kurz etwas ueber Leo manchmal gehst.** — *Leo, manchmal gehst du mir wirklich auf ein Zeiger, weißt du das.*
* **Erklaere mir kurz etwas ueber Leo fragst du.** — *Leo, fragst du die Gundula mal morgen, wann der Sankt_Martins_Umzug ist, der Laternenumzug.*
* **Erklaere mir kurz etwas ueber Schatz jetzt die.** — *Schatz jetzt die Fliege kommt da gleich wieder raus. da is sie schon wieder 1..*
* **Erklaere mir kurz etwas ueber HerrDoktor ich wollte.** — *Herr_Doktor, ich wollte mich mal erkundigen, wie es Eule und Osterhase heute so geht.*
* **Erklaere mir kurz etwas ueber Sven du darfst.** — *Sven, du darfst jetzt aber nicht alles zerstören, was wir hier aufgebaut haben.*
* **Erklaere mir kurz etwas ueber Kerstin der Max.** — *Kerstin, der Max wird faul und träge und alt, 'n alter Tattergreis.*
* **Erklaere mir kurz etwas ueber LeoNachname würdest du.** — *Leo_Nachname, würdest du bitte herkommen, damit ich dir die Hose anziehen kann.*
* **Erklaere mir kurz etwas ueber Leo jetzt probiere.** — *Leo, jetzt probiere ich es auch mal, ob ich nicht für dich noch eine kleine Katze oder so machen kann.*
* **Erklaere mir kurz etwas ueber Kängurus können ihre.** — *Kängurus können ihre Babys in einer Tasche durch die Gegend tragen, das ist sehr geschickt.*
* **Erklaere mir kurz etwas ueber Leo erstens bevor.** — *Leo, erstens, bevor du hier jammerst, du hast hier noch Brot liegen.*
* **Erklaere mir kurz etwas ueber Interregio ist ja.** — *Interregio ist ja viel runder, die Regionalbahn an sich ist ja eher eckig.*
* **Erklaere mir kurz etwas ueber Leo wenn ich.** — *Leo, wenn ich vorlese, können mer keine Tonbandaufnahme mehr machen.*
* **Erklaere mir kurz etwas ueber Hannchen mein Hannchen.** — *Hannchen, mein Hannchen, wart noch ein Jahr, wenn die Weiden Kirschen tragen, wird mein Märchen wahr.*
* **Erklaere mir kurz etwas ueber Spielwelt mit hundert.** — *Spielwelt mit hundert neunzig Zentimeter langer Spielstraße und zwanzig Zubehörteilen.*
* **Erklaere mir kurz etwas ueber Leo ich wünschte.** — *Leo, ich wünschte manchmal, du hättest nie diese Staubsaugerspiel gesehen.*
* **Erklaere mir kurz etwas ueber Papa würde jetzt.** — *Papa würde jetzt wieder den letzten Satz lesen, um_zu gucken, ob alles gut aussieht.*
* **Erklaere mir kurz etwas ueber Leo bau die.** — *Leo, bau die mal nicht dazwischen, sondern die müssen wer gleich hier zwischen bauen, hm.*
* **Erklaere mir kurz etwas ueber Kunst ist dass.** — *Kunst ist, dass man es nicht verdrückt verrutscht, weil sonst verschiebt sich das Bild.*
* **Erklaere mir kurz etwas ueber Moritz heißt der.** — *Moritz heißt der Junge, Moritz soll in das Bett gehen, aber er möchte nicht, er möchte noch spielen.*
* **Erklaere mir kurz etwas ueber Martin gibst du.** — *Martin, gibst du mir mal Schreiber, daß ich das anstreichen kann, bitte.*
* **Erklaere mir kurz etwas ueber Das ist ja.** — *Das ist ja immer schön, wenn sie oben an der Straße sind, dann können sie selbst füttern.*
* **Erklaere mir kurz etwas ueber Marieke was machst.** — *Marieke, was machst du denn hier, du Krabbelmaus, du Krabbelkaninchen.*
* **Erklaere mir kurz etwas ueber Haltestelle vom Bus.** — *Haltestelle vom Bus, und dann kommt gleich die scharfe Kurve, das ist ja was.*
* **Erklaere mir kurz etwas ueber Rutsche da und.** — *Rutsche da, und das Haus war da, und ein Ball, und ein Sandkasten.*
* **Erklaere mir kurz etwas ueber Monster und kleine.** — *Monster und kleine Babys können nämlich nicht aus der Tasse trinken.*
* **Erklaere mir kurz etwas ueber Leo das fällt.** — *Leo, das fällt auseinander, du darfst das nur bei diesem Teppich bewegen, hm.*
* **Erklaere mir kurz etwas ueber Und das ist.** — *Und das ist etwas, da könnt ihr vielleicht auch zusammen was unternehmen.*
* **Erklaere mir kurz etwas ueber Coaima Frau der.** — *Coaima, Frau, der zu letzt der der zu letzt den Zylinder hat, der hat gewonnen.*
* **Erklaere mir kurz etwas ueber Leo du schummelst.** — *Leo, du schummelst, einmal heißt, dass man nur noch ein einziges mal nehmen darf.*
* **Erklaere mir kurz etwas ueber Kerstin komm mal.** — *Kerstin, komm mal zu Maxe, komm mal zu Maxe, komm wir holen mal den Katalog.*
* **Erklaere mir kurz etwas ueber Igel Igelstacheln pieken.** — *Igel, Igelstacheln pieken die, immer wieder spießt du drauf irgendwelche Früchte auf.*
* **Erklaere mir kurz etwas ueber Leo da draußen.** — *Leo, da draußen ist ein Presslufthammer, und der macht soviel Lärm, dass das hier vibriert.*
* **Erklaere mir kurz etwas ueber Käse hat nur.** — *Käse hat nur der Leo gekriegt, die Mama hat nur ein Butterbrötchen genommen.*
* **Erklaere mir kurz etwas ueber Leo ist das.** — *Leo, ist das echt alles und die anderen Teile gehen alle nicht mehr, wahrscheinlich müsstest du von deinen ander...*
* **Erklaere mir kurz etwas ueber SanktMartin hat ja.** — *Sankt_Martin hat ja seinen Mantel geteilt und sich den geteilt mit dem Bettler, und der kleine Junge hat seine L...*
* **Erklaere mir kurz etwas ueber Streichhölzer na ich.** — *Streichhölzer, na ich will mal gucken., er hat welche, so ein Glück.*
* **Erklaere mir kurz etwas ueber Jahrhunderte lag sie.** — *Jahrhunderte lag sie unter einer meterhohen Schicht von Lava und Asche, Jahrhunderte ist Nominalphrase.*
* **Erklaere mir kurz etwas ueber Lars hat eine.** — *Lars hat eine kleine kurze Zunge und das Chameleon hat eine ganze lange.*
* **Erklaere mir kurz etwas ueber Ihn Dazu die.** — *Ihn Dazu die gitarre Überhaupt knochen ja auch ohne gitarre Laterne singen doch.*
* **Erklaere mir kurz etwas ueber Leo man kann.** — *Leo, man kann nicht immer nur Tunnel bauen, die Welt besteht nicht nur aus Tunneln.*
* **Erklaere mir kurz etwas ueber Leo nimm mal.** — *Leo, nimm mal deine zarten Finger und hol den Dorn da mal raus, kräftig.*
* **Erklaere mir kurz etwas ueber Jury ja 2.** — *Jury. ja 2. wie heisst der 2. Caroline wer is dis 4. wer is dis 2..*
* **Erklaere mir kurz etwas ueber Leo komm wir.** — *Leo, komm, wir kuscheln uns schnell in die Decke, dann ist es nicht so kalt.*
* **Erklaere mir kurz etwas ueber Mit einem anderen.** — *Mit einem anderen Kind zusammen, nicht nur mit einem Erwachsenen.*
* **Erklaere mir kurz etwas ueber Leo ich sitz.** — *Leo, ich sitz hier so gequetscht, weil du mir den Tisch hierüber gerückt hast, ich muss den mal zurückrücken.*
* **Erklaere mir kurz etwas ueber Regenbogenfisch bitte sei.** — *Regenbogenfisch, bitte sei nicht böse, gib mir doch eine kleine Glitzerschuppe.*
* **Erklaere mir kurz etwas ueber Wilhelmine jetzt nicht.** — *Wilhelmine, jetzt nicht rumheulen, hm, ich gucke mal, ob ich ein schickes Boot finde hierdrin.*
* **Erklaere mir kurz etwas ueber Leo einbisschen ist.** — *Leo, ein_bisschen ist jetzt auch Milch aus dem Kühlschrank dabei, aber ich glaube, es ist nicht so schlimm, ist ...*
* **Erklaere mir kurz etwas ueber Sokrates Platon Mann.** — *Sokrates, Platon, Mann, die gleichen sich ja ehrlich der Leuchtturm von Alexandria.*
* **Erklaere mir kurz etwas ueber Brücke kannst de.** — *Brücke kannst de da schön draus bauen, hast doch so ein ganz langes hier.*
* **Erklaere mir kurz etwas ueber Blumen sollte man.** — *Blumen sollte man nicht essen, weil die nicht schmecken, das stimmt.*
* **Erklaere mir kurz etwas ueber Caroline du kannst.** — *Caroline du kannst es ja jetzt schon richtig. ganz alleine. ein Puzzel mit fünfzehn Teilen 11..*
* **Erklaere mir kurz etwas ueber Leo mit dem.** — *Leo, mit dem großen Lego, da kannst du kaum mehr was bauen, das ist doch langweilig.*
* **Erklaere mir kurz etwas ueber Maria erklär du.** — *Maria, erklär du ihr das, immer abwechselnd hier, immer jeder zeigt abwechselnd eine Karte.*
* **Erklaere mir kurz etwas ueber Dann gehe ich.** — *Dann gehe ich Mittagessen, und dann habe ich von eins bis um drei.*
* **Erklaere mir kurz etwas ueber Leo ich unterbreche.** — *Leo, ich unterbreche nicht gleich nachdem ich eine halbe Sekunde hab laufen lassen.*
* **Erklaere mir kurz etwas ueber Violetta komm jetzt.** — *Violetta komm jetzt mal rein, das wird sonst zu kalt für die Lola.*
* **Erklaere mir kurz etwas ueber Robert wenn du.** — *Robert, wenn du mit der Knete fertig bist, kannst du mal Leder aussuchen.*
* **Erklaere mir kurz etwas ueber Pauline guck jetzt.** — *Pauline, guck, jetzt ist der Clemens in der Schule, der Robert geht jetzt in die Schule und der Dominik ja schon...*
* **Erklaere mir kurz etwas ueber Der trägt gerade.** — *Der trägt gerade einen Aktenkoffer und geht ganz eilig zur Rolltreppe.*
* **Erklaere mir kurz etwas ueber Man muss genau.** — *Man muss genau gucken und soll sich überlegen, was ist denn ein oder anders.*
* **Erklaere mir kurz etwas ueber Marieke du kannst.** — *Marieke, du kannst doch nicht alle Puschen runterwerfen und die dann nicht aufräumen und das gleich zwei Mal.*
* **Erklaere mir kurz etwas ueber Und könnt dann.** — *Und könnt dann in jeder Reihe, könnt ihr es gut benutzen zum Abdecken.*
* **Erklaere mir kurz etwas ueber Leo aber wir.** — *Leo, aber wir sind doch gar nicht beim letzten Mal mit dem Bus zur Oma gefahren, wir sind doch mit dem Zug gefah...*
* **Erklaere mir kurz etwas ueber Stick hat vielleicht.** — *Stick hat vielleicht tatsächlich was mit stickig zu tun, ich kenne es nicht.*
* **Erklaere mir kurz etwas ueber Schatz ich glaube.** — *Schatz, ich glaube, wir müssen deine arme Schnupfennase nochmal gleich bearbeiten.*
* **Erklaere mir kurz etwas ueber Schnur drum Schnur.** — *Schnur drum Schnur drum Schnur drum 3. zukleben zukleben 1. draufschreiben draufschreiben draufschreiben draufsc...*
* **Erklaere mir kurz etwas ueber Agnes ich kann.** — *Agnes, ich kann doch da nach oben fahren und nach unten, jetzt also Richtung Hochhäusern kann ich fahren und Ric...*
* **Erklaere mir kurz etwas ueber Beste wäre es.** — *Beste wäre es, glaube ich, wenn man hier noch ein gerades Stück einbauen täte, Leo.*
* **Erklaere mir kurz etwas ueber Leo vielleicht immer.** — *Leo, vielleicht immer die gleichen Farben, weißte sonst sonst vermischte die miteinander.*
* **Erklaere mir kurz etwas ueber Jetzt würde ich.** — *Jetzt würde ich dich nur bitten, du gehst ein Stückchen weiter nach rechts und du noch ein Stückchen nach links.*
* **Erklaere mir kurz etwas ueber Eule und Osterhase.** — *Eule und Osterhase speisen gerade noch, Leo, die können wir jetzt noch nicht einpacken.*
* **Erklaere mir kurz etwas ueber Leo bring mir.** — *Leo, bring mir mal den Elefanten her, vielleicht kann ich ihn dann abmalen.*
* **Erklaere mir kurz etwas ueber Leo das wollen.** — *Leo, das wollen wir vielleicht besser noch ein_bisschen aufheben, weil das ist ja die Anleitung, oder.*
* **Erklaere mir kurz etwas ueber Eule da bleibt.** — *Eule da bleibt dir wohl nichts anderes übrig, da musst du jetzt durch.*
* **Erklaere mir kurz etwas ueber Robbilein früher konntest.** — *Robbilein, früher konntest du so gut verlieren, da hat es noch echt Spaß gemacht.*
* **Erklaere mir kurz etwas ueber Mist das will.** — *Mist, das will ich nicht, das war dumm von mir, Leo, ich will es zurückmachen.*
* **Erklaere mir kurz etwas ueber Hund sagt wau.** — *Hund sagt wau wau wau werd schnell wieder gesund damit wir spielen können 2..*
* **Erklaere mir kurz etwas ueber Leo du wackelst.** — *Leo, du wackelst so sehr rum, dass mir der Tee gleich rausschwappt.*
* **Erklaere mir kurz etwas ueber Schneemann erst mal.** — *Schneemann erst mal, was kann ich hinsetzen, ein riesengroßer Schneemann.*
* **Erklaere mir kurz etwas ueber Mein liebes Kind.** — *Mein liebes Kind, was haben wir denn eben gesagt, was da rein muss.*
* **Erklaere mir kurz etwas ueber Thomas schüttelt nur.** — *Thomas schüttelt nur seinen Kopf, freut sich, daß er wieder albern sein kann.*
* **Erklaere mir kurz etwas ueber Tiger ist ja.** — *Tiger ist ja schwarz und weiß, aber Tiger sehen eigentlich so aus.*
* **Erklaere mir kurz etwas ueber Ja das sind.** — *Ja, das sind so Bücher und schwere Wörter, die ersetzt man dann mit Bilder.*
* **Erklaere mir kurz etwas ueber Fische sieht man.** — *Fische sieht man gar nicht 2. der frisst doch keine Fische. sondern Würmer 2..*
* **Erklaere mir kurz etwas ueber Kaufladen spielen deshalb.** — *Kaufladen spielen, deshalb hab ich gesagt, müssen wir das erst einräumen.*
* **Erklaere mir kurz etwas ueber Leo holste dir.** — *Leo, holste dir mal ein frisches Halstuch aus der Schublade oben bitte.*
* **Erklaere mir kurz etwas ueber Und da hat.** — *Und da hat die Julia, die hat so eine Wand gebaut, so das Gras hoch gemacht.*
* **Erklaere mir kurz etwas ueber Leo auf der.** — *Leo, auf der Eisenbahn auf der auf den Bahngleisen fahren doch nur die. die hier.*
* **Erklaere mir kurz etwas ueber Ferkel hat auch.** — *Ferkel hat auch einen großen Bauch, Leo, da passt eine Menge Essen hinein.*
* **Erklaere mir kurz etwas ueber Cosima man nimmt.** — *Cosima, man nimmt ein so ein Blättchen ab hier,, und jetzt sucht man den roten Luftballon, wo der hier zu finden...*
* **Erklaere mir kurz etwas ueber Leo guck es.** — *Leo guck, es ist wirklich noch ich lege dir eine hin, damit du es sehen kannst.*
* **Erklaere mir kurz etwas ueber Penatencreme die ist.** — *Penatencreme, die ist blöd, weil die nicht aus 'n Sachen rausgeht.*
* **Erklaere mir kurz etwas ueber Wilhelmine guck mal.** — *Wilhelmine, guck mal, ich habe noch was für dich, das wird dir gefallen, pass mal auf.*
* **Erklaere mir kurz etwas ueber Hunde belln die.** — *Hunde belln die Meise piept ich bin so froh dass es dich gibt 1..*
* **Erklaere mir kurz etwas ueber Und du sollst.** — *Und du sollst jetzt unter den anderen fünf das heraussuchen, was ganz genauso aussieht, wie das andere Paket.*
* **Erklaere mir kurz etwas ueber Kinder im ersten.** — *Kinder im ersten Schuljahr lernen dann, dass man hört, geschrieben.*
* **Erklaere mir kurz etwas ueber Ernie kann die.** — *Ernie kann die Beine nicht so richtig breit machen, das ist das Problem.*
* **Erklaere mir kurz etwas ueber Blattläuse zum Beispiel.** — *Blattläuse zum Beispiel, wie sie unsere Palme befallen haben sind Schädlinge.*
* **Erklaere mir kurz etwas ueber Oh auf pass.** — *Oh, auf, pass auf, es tu tut dir dir nicht nicht weh weh, Pauline, Pauline.*
* **Erklaere mir kurz etwas ueber Simon lass das.** — *Simon, lass das Obst mal auf dem Brett liegen und schneide das mal runter auf das Brett.*
* **Erklaere mir kurz etwas ueber Leo du die.** — *Leo, du, die fällt auseinander, wenn wir die mitnehmen, die Straßenbahn, hm.*
* **Erklaere mir kurz etwas ueber Ihm alles anhaben.** — *Ihm alles anhaben wollen wir mal Gucken hat die eine krone ab da noch nicht als königin Prinzessin war.*
* **Erklaere mir kurz etwas ueber Mone tu doch.** — *Mone, tu doch mal die Lala spuck se mal da oben in die Schüßel rein.*
* **Erklaere mir kurz etwas ueber Maxe zieht sich.** — *Maxe zieht sich schnell an und dann können wir beide zusammen frühstücken.*
* **Erklaere mir kurz etwas ueber Stempel drauf und.** — *Stempel drauf und noch ein Stempel drauf 1. noch ein Stempel drauf. und abgeschickt 2..*
* **Erklaere mir kurz etwas ueber Mensch Caroline du.** — *Mensch Caroline. du kannst ja schon ganz alleine dis Puzzle 4. Donnerwetter. dudu dudu dudu dudu.*
* **Erklaere mir kurz etwas ueber Tommy hat die.** — *Tommy hat die Tür zugeschmißen und du hast die Finger dazwischengehalten.*
* **Erklaere mir kurz etwas ueber Leo hock dich.** — *Leo. hock dich jetzt ordentlich hin, damit wir die Hose anziehen können.*
* **Erklaere mir kurz etwas ueber Professor Medizini hat.** — *Professor Medizini hat verschiedene Gegenstände in seinen Händen, wie heißen sie, trage die Namen in die freien ...*
* **Erklaere mir kurz etwas ueber Schweinetrog aber da.** — *Schweinetrog, aber da deswegen kann ja das Schwein dann daraus fressen.*
* **Erklaere mir kurz etwas ueber Einsatzpatrouille ja das.** — *Einsatzpatrouille, ja, das ist wahr, das ist ein Einsatzpatrouille_Auto.*
* **Erklaere mir kurz etwas ueber Dann steht da.** — *Dann steht da vor dir sen Haus mit ein roten und ein Haus mit ein blauen Dach.*
* **Erklaere mir kurz etwas ueber Pauline findet dass.** — *Pauline findet, dass ihr Brot beim Ausflug viel besser schmeckt, als in der Schule.*
* **Erklaere mir kurz etwas ueber Leo nicht warum.** — *Leo, nicht warum, es ist ein Spiel, da fragt man nicht nach dem Warum.*
* **Erklaere mir kurz etwas ueber Sirene das war.** — *Sirene, das war die Sirene vom Feuerwehrauto oder vom Polizeiauto, eines von beiden.*
* **Erklaere mir kurz etwas ueber Schönheitssets brauchen wir.** — *Schönheitssets brauchen wir eigentlich auch nicht so, wir sind ja eh schon so hübsch.*
* **Erklaere mir kurz etwas ueber Zitronen einfach nur.** — *Zitronen einfach nur Zitronen und Zucker, das reicht ja nicht so richtig.*
* **Erklaere mir kurz etwas ueber Eichhörnchen dann pass.** — *Eichhörnchen, dann pass aber gut auf, wenn du auf die Bäume kletterst, ne.*
* **Erklaere mir kurz etwas ueber Pauline kommst du.** — *Pauline, kommst du nochmal her, damit wir noch ein bisschen weiter sehen.*
* **Erklaere mir kurz etwas ueber Leo das war.** — *Leo, das war aber die Mama diesmal, da musst du dich gar nicht beschweren, Leo.*
* **Erklaere mir kurz etwas ueber Horchgerät des Abhörgerät.** — *Horchgerät. des Abhörgerät 2. ne. des is zum in die Augen zu gucken 3. des ja 2. und. wo. is die Salbe 4. da.*
* **Erklaere mir kurz etwas ueber Niklas ich helfe.** — *Niklas, ich helfe jetzt gerade mal der Cosima suchen, du weißt selber, welche du alle hast.*
* **Erklaere mir kurz etwas ueber Merit Merit nicht.** — *Merit Merit nicht auf, da drauf kannst 0du nicht malen, auf den Deckel.*
* **Erklaere mir kurz etwas ueber Wilhelmine wieso kommst.** — *Wilhelmine, wieso kommst du eigentlich immer immer immer an Tempotaschentuchpackungen.*
* **Erklaere mir kurz etwas ueber Maria mach mal.** — *Maria, mach mal auf dem Bild das mehrmals und dann soll sie 's auch machen ich seh ein.*
* **Erklaere mir kurz etwas ueber Musik kommt da.** — *Musik kommt da nicht raus, da gehen unsere Stimmen und die Geräusche, die gehen da rein.*
* **Erklaere mir kurz etwas ueber Banane 2 Banane.** — *Banane 2. Banane. dis Mädchen isst die Banane. kriegst du solche Haare Caroline..*
* **Erklaere mir kurz etwas ueber Simon muss erst.** — *Simon muss erst viele kleine Stücke schneiden, hier aus der Wurst.*
* **Erklaere mir kurz etwas ueber Leo er ist.** — *Leo, er ist nicht schlechter als der, den ich gerade habe, den Lurch hier.*
* **Erklaere mir kurz etwas ueber Pauline nun machen.** — *Pauline,, nun machen mer mal die Eiermaschine ein bisschen bisschen sauber.*
* **Erklaere mir kurz etwas ueber Pias Hand ist.** — *Pias Hand ist kleiner als Mamas aber wenn Simon mal seine Hand draufhält, dann ist Pias Hand größer.*
* **Erklaere mir kurz etwas ueber Moment jetzt guck.** — *Moment, jetzt guck mal, ob das Teil hier drin ist, Leo, Augenblick.*
* **Erklaere mir kurz etwas ueber Burg soll ich.** — *Burg, soll ich mal eine Burg malen, Merit,, komm jetzt, ich zeige dir mal wie ein Burg aussieht.*
* **Erklaere mir kurz etwas ueber Hannah genierte sich.** — *Hannah genierte sich zwar ein wenig, aber sie wollte auch unbedingt auch um etwas bitte.*
* **Erklaere mir kurz etwas ueber Leo jetzt halt.** — *Leo, jetzt halt mal die Angel ordentlich hinten, so wie ein richtiger Angler.*
* **Erklaere mir kurz etwas ueber Leo geht es.** — *Leo geht es heute nicht so gut und jetzt probieren wir es aber trotzdem einfach.*
* **Erklaere mir kurz etwas ueber Cosima so machst.** — *Cosima, so machst du das Buch kaputt, wenn du die Ecken umknickst.*
* **Erklaere mir kurz etwas ueber Jetzt rennt er.** — *Jetzt rennt er damit weg und der muss auf einem Bein hinterher hüpfen.*
* **Erklaere mir kurz etwas ueber Mensch ich muss.** — *Mensch, ich muss den Einkaufszettel für zum Einkaufen gerade fertig machen.*
* **Erklaere mir kurz etwas ueber Podex sagt so.** — *Podex sagt so jetzt bin ich endlich wieder sauber. das war ja ganz scheusslich grade eben 1. bei der Anna habt i...*
* **Erklaere mir kurz etwas ueber Sven du hast.** — *Sven, du hast jetzt das ganze Schwimmbad abgebaut, jetzt kannst du Marieke wenigstens das Haus geben.*
* **Erklaere mir kurz etwas ueber Pia vielleicht da.** — *Pia vielleicht da in der Ecke ein bisschen Platz machen, dass Simon von da aus etwas vom Sand ausladen kann, auf...*
* **Erklaere mir kurz etwas ueber Käse können wir.** — *Käse können wir noch ein bissschen. oder Käse eigentlich nicht unbedingt..*
* **Erklaere mir kurz etwas ueber Inspektion das kannst.** — *Inspektion, das kannst du noch gar nicht das Wort,, wichtiges Wort.*
* **Erklaere mir kurz etwas ueber Schlamper legt sich.** — *Schlamper legt sich ganz flach hin, er lässt sich gerne striegeln.*
* **Erklaere mir kurz etwas ueber Pauline hat mir.** — *Pauline hat mir erklärt, sie lädt mich nicht zu meinem Geburtstag ein.*
* **Erklaere mir kurz etwas ueber Glockenturm läuten denn.** — *Glockenturm läuten,, denn im Glockenturm sind Glocken, die läuten.*
* **Erklaere mir kurz etwas ueber Kalle hol doch.** — *Kalle, hol doch mal den Schlauch raus, ich glaube wir müssen hier ein bisschen was löschen.*
* **Erklaere mir kurz etwas ueber Wilhelmine hier sind.** — *Wilhelmine, hier sind auch noch ein_paar Teile von deinem Steckspiel.*
* **Erklaere mir kurz etwas ueber Merit das weißt.** — *Merit, das weißt du doch, manchmal sage ich doch, jetzt muss ich mal eben zur Toilette.*
* **Erklaere mir kurz etwas ueber Merit aber ich.** — *Merit, aber ich möchte auch nicht, dass du die über die Füße ziehst, ja.*
* **Erklaere mir kurz etwas ueber Nicole du weißt.** — *Nicole, du weißt doch, daß man nicht in Auge fassen darf, auch bei der Puppe nicht.*
* **Erklaere mir kurz etwas ueber Marieke das verstehe.** — *Marieke, das verstehe ich jetzt nicht, möchtest du nicht mehr puzzeln.*
* **Erklaere mir kurz etwas ueber Auto heute haben.** — *Auto,, heute haben wir kein Auto, Kerstin, das tut mir sehr Leid.*
* **Erklaere mir kurz etwas ueber Frau Klassenlehrerin ich.** — *Frau Klassenlehrerin, ich frage auch mal, ob ich. Blumen mitbringen kann.*
* **Erklaere mir kurz etwas ueber Leo erstmal die.** — *Leo, erstmal die Kärtchen rein, die Karten tu großen Karten tun wir später rein.*
* **Erklaere mir kurz etwas ueber Traudels Auto hat.** — *Traudels Auto hat keinen Namen, aber könnte trotzdem da durch fahren.*
* **Erklaere mir kurz etwas ueber Max weiß dass.** — *Max weiß, dass er den Sicherheitsgurt nicht ohne Erlaubnis öffnen darf.*
* **Erklaere mir kurz etwas ueber SanktMartin ist nämlich.** — *Sankt_Martin ist nämlich ein Römer gewesen und der hat so einen roten Mantel.*
* **Erklaere mir kurz etwas ueber Thorsten das geht.** — *Thorsten das geht nicht, weil die dann zu nah zusammen stehen, ne.*
* **Erklaere mir kurz etwas ueber Mama versucht mal.** — *Mama versucht mal, ob sie auch so ein Schneckenhaus malen kann mit einer Schnecke drin.*
* **Erklaere mir kurz etwas ueber Leo du darfst.** — *Leo, du darfst nicht zu doll reinfassen, dann bricht der auseinander.*
* **Erklaere mir kurz etwas ueber Robert dann mach.** — *Robert, dann mach doch was mit den Männlein, wie du es angefangen hast.*
* **Erklaere mir kurz etwas ueber Merit das tut.** — *Merit, das tut weh, das ist nicht gut, nicht damit so feste klopfen, das tut ja dann weh.*
* **Erklaere mir kurz etwas ueber Linsen habe ich.** — *Linsen habe ich keine mehr, aber Bohnen habe ich noch ganz viele, gucke.*
* **Erklaere mir kurz etwas ueber Leo dann hol.** — *Leo, dann hol dir wenigstens mal die Wolldecke her, damit dir nicht so kalt ist.*
* **Erklaere mir kurz etwas ueber Da hast du.** — *Da hast du nämlich tagsüber, glaube ich, nur zwanzig Minuten geschlafen.*
* **Erklaere mir kurz etwas ueber Leo nicht so.** — *Leo, nicht so reindrücken, hm, sonst kriegen wir das nachher nicht mehr aus der Pfanne raus, dann bleibt es kleb...*
* **Erklaere mir kurz etwas ueber Freunde manchmal ist.** — *Freunde, manchmal ist der www gekommen mit seinem Freund, rüber zu uns.*
* **Erklaere mir kurz etwas ueber Leo ich helfe.** — *Leo, ich helfe dir nur, die Decke runterzumachen, wenn du mir versprichst, nicht von der Leiter runterzuspringen.*
* **Erklaere mir kurz etwas ueber Kuh vielleicht musst.** — *Kuh, vielleicht musst dich aber auch noch einen Moment gedulden bis der richtig fertig ist.*
* **Erklaere mir kurz etwas ueber Ekrim sein Freund.** — *Ekrim, sein Freund, kleiner Türkenjunge, der hat eins getreten und er zwei.*
* **Erklaere mir kurz etwas ueber Bikingxx ja das.** — *Bikingxx, ja das ist English, weil die Barbie ja aus Amerika kommt, ge.*
* **Erklaere mir kurz etwas ueber Fliegenpilz siehst du.** — *Fliegenpilz, siehst du, immer, wenn die drei unten gleich sind, dann ist das richtige Wort.*
* **Erklaere mir kurz etwas ueber Pauline macht das.** — *Pauline macht das einfacher, die macht das kürzer und schmerzloser.*
* **Erklaere mir kurz etwas ueber Leo ich ziehe.** — *Leo, ich ziehe dir jetzt schon mal eine Hose an, weil wir wollen ja dann gleich noch los, hm.*
* **Erklaere mir kurz etwas ueber Kerstin ich weiss.** — *Kerstin, ich weiss nicht, kann mir net helfen, du riechst komisch.*
* **Erklaere mir kurz etwas ueber Leo mir fällt.** — *Leo, mir fällt gerade auf, dass ich heute eigentlich noch nichts so recht gegessen habe.*
* **Erklaere mir kurz etwas ueber Fröschebein und Krebs.** — *Fröschebein und Krebs und Fisch. hurtig Kinder kommt zu Tisch 7..*
* **Erklaere mir kurz etwas ueber Kuh du kannst.** — *Kuh, du kannst jetzt nach Hause gehen und in einer Woche kommst du nochmal wieder, da müssen wir nachgucken, ob ...*
* **Erklaere mir kurz etwas ueber Dann kann ich.** — *Dann kann ich auch nicht weiter ich kann dann nur nochmal so um das ganz kleine Haus rumfahren.*
* **Erklaere mir kurz etwas ueber Tommy gib mal.** — *Tommy gib mal auch ein Keks Mone Thomas Keks liegt da, mein Keks.*
* **Erklaere mir kurz etwas ueber Kolja Kollegen haben.** — *Kolja, Kollegen haben ihm einen auch so einen schönen Herd gekauft, der wollte gerne was zu kochen haben.*
* **Erklaere mir kurz etwas ueber Mensch toll Caroline.** — *Mensch toll Caroline. du machst das ja wirklich schon alleine 3. ganz toll 6..*
* **Erklaere mir kurz etwas ueber Leo da muss.** — *Leo, da muss aber noch was übrig bleiben aus deinem Regenstiefel, hm.*
* **Erklaere mir kurz etwas ueber Baby hat auch.** — *Baby hat auch A_A in der Hose gehabt und Mone hat bestimmt auch ein bißchen A_A in der Hose.*
* **Erklaere mir kurz etwas ueber Leo vielleicht habe.** — *Leo, vielleicht habe ich gerade den einen Fehler gemacht bei der Aufnahme, ich hoffe mal nicht.*
* **Erklaere mir kurz etwas ueber Leo Papa muss.** — *Leo, Papa muss morgen mal arbeiten, wir sind je erst heute aus dem Urlaub wieder zurückgekommen.*
* **Erklaere mir kurz etwas ueber Leo hol doch.** — *Leo, hol doch mal deine Holzklötzchen, mach einen großen Tunnel für die Autos.*
* **Erklaere mir kurz etwas ueber Flächen mit schwarzer.** — *Flächen mit schwarzer Nummer auf der bedruckten S_Seite mit Klebstoff bestrichen.*
* **Erklaere mir kurz etwas ueber Pauline bring mir.** — *Pauline, bring mir doch bitte das große Flugzeug wieder runter, da muss ich noch paar Düsen dran machen.*
* **Erklaere mir kurz etwas ueber Schienen brauchen wir.** — *Schienen brauchen wir nicht, wir brauchen Bauklötzchen und die sind in der grünen Kiste drin.*
* **Erklaere mir kurz etwas ueber Leo ich kann.** — *Leo, ich kann nicht wieso beantworten, wenn ich nicht weiß, was du meinst.*
* **Erklaere mir kurz etwas ueber Simon nicht so.** — *Simon, nicht so feste in deinem Bett hüpfen, ne, nicht dass das nachher kaputt ist.*
* **Erklaere mir kurz etwas ueber Leo steigt aus.** — *Leo steigt aus, ich habe Hunger, ich möchte gerne ein Würstchen haben.*
* **Erklaere mir kurz etwas ueber Ich spiele nämlich.** — *Ich spiele nämlich gleich mit mir in meinem Haus, wo es die Botten liegen gewohnt.*
* **Erklaere mir kurz etwas ueber Leo irgendwann wollte.** — *Leo, irgendwann wollte ich aber auch mal wieder deine Holzeisenbahn aufbauen.*
* **Erklaere mir kurz etwas ueber Fips wird mit.** — *Fips wird mit geföhnt, die Ohren fliegen schon weg, meine Herren.*
* **Erklaere mir kurz etwas ueber Eichi muss auch.** — *Eichi muss auch trinken, aber ich glaube, Eichi kann von oben trinken, muss nicht drin baden.*
* **Erklaere mir kurz etwas ueber Ich weiß nicht.** — *Ich weiß nicht, ob da noch ein Auto in der Tonne noch eins gefunden.*
* **Erklaere mir kurz etwas ueber Christiane die hat.** — *Christiane die hat doch schon so viel geredet, die kann bald nichts mehr sagen.*
* **Erklaere mir kurz etwas ueber Frederik du kannst.** — *Frederik, du kannst den Andreas holen, ihr kommt ja dann gleich wieder.*
* **Erklaere mir kurz etwas ueber Ernie will ein.** — *Ernie will ein Würstchen, es ist ihm egal, ob das Paris ist oder Rom oder Frankfurt.*
* **Erklaere mir kurz etwas ueber Salzstängel sind das.** — *Salzstängel sind das, genau, aber die kann man ja nicht trinken, die kann man ja nur essen, Leo.*
* **Erklaere mir kurz etwas ueber Glühbirnen kaufen wir.** — *Glühbirnen kaufen wir auch, ja, die eine Glühbirne ist für die alte Wohnung.*
* **Erklaere mir kurz etwas ueber Augenblick dann mache.** — *Augenblick, dann mache ich mich mal an die Waggons auftragsgemäß.*
* **Erklaere mir kurz etwas ueber Maxe guckt mit.** — *Maxe guckt mit dir en bißchen ach erst erst nachher wenn wer in 's Bett gehen machen.*
* **Erklaere mir kurz etwas ueber Sie hat Toilettenpapier.** — *Sie hat Toilettenpapier genommen und hat es in diesen notüberlaufen Waschbänk reingegeben.*
* **Erklaere mir kurz etwas ueber Pizzas mit Champignons.** — *Pizzas mit Champignons, Pizzas mit Oliven, mit Salami, mit Paprika, mit Pepperoni.*
* **Erklaere mir kurz etwas ueber Leo noch ein.** — *Leo, noch ein kleinen Moment bleiben wir, und dann ziehen wir uns an.*
* **Erklaere mir kurz etwas ueber Mensch dir möchte.** — *Mensch, dir möchte ich ja wünschen, daß doch eine Eins oder Zwei kriegst.*
* **Erklaere mir kurz etwas ueber Ellenbogen Nase gezogen.** — *Ellenbogen, Nase gezogen großer patsch, kleiner patsch, kribbele, krabbele.*
* **Erklaere mir kurz etwas ueber Duplomännchen besorgen ne.** — *Duplomännchen besorgen, ne, dass das eine Jette mit einem richtigen Popo ist und richtigen Füßen, dass die auch ...*
* **Erklaere mir kurz etwas ueber Pauline willst du.** — *Pauline, willst du denn nun ein bisschen bisschen malen oder was basteln.*
* **Erklaere mir kurz etwas ueber Osterhase schläft mit.** — *Osterhase schläft mit dem Osterei, dann wird es ihm bestimmt bald besser gehen.*
* **Erklaere mir kurz etwas ueber Wilhelmine ist vielleicht.** — *Wilhelmine, ist vielleicht auch nicht so günstig, direkt in das Lego reinzutreten, hm.*
* **Erklaere mir kurz etwas ueber Mehl haben wir.** — *Mehl haben wir noch, Zucker haben wir noch, Butter, glaube ich, auch.*
* **Erklaere mir kurz etwas ueber HerrBusfahrer sie fahren.** — *Herr_Busfahrer, sie fahren ganz falsch, das ist ein großer Umweg.*
* **Erklaere mir kurz etwas ueber Kinder die braver.** — *Kinder, die braver sind als du, die kriegen immer so 'n Kuchen, wenn sie Geburtstag haben.*
* **Erklaere mir kurz etwas ueber Purzelmännchen nennt man.** — *Purzelmännchen nennt man das, oben hinlegen, dann rollt das runter.*
* **Erklaere mir kurz etwas ueber Kerstin renn nicht.** — *Kerstin, renn nicht immer so viel rum, sonst muss der Maxe sich so.*
* **Erklaere mir kurz etwas ueber Leo da müssen.** — *Leo, da müssen wer nächste Woche mal in die Stadt und das Geburtstagsgeschenk für Papa noch besorgen, das Farben...*
* **Erklaere mir kurz etwas ueber Simone setzt sich.** — *Simone setzt sich mit dem alten Stinkpopo mal nicht auf 'n Teppich hier.*
* **Erklaere mir kurz etwas ueber Die gehen gerade.** — *Die gehen gerade herum und schauen, ob alles in Ordnung ist oder ob sich jemand daneben benimmt.*
* **Erklaere mir kurz etwas ueber Anne die hat.** — *Anne, die hat so langes Haar, so ein bisschen bisschen unter die Schultern.*
* **Erklaere mir kurz etwas ueber Mone ach obwohl.** — *Mone ach, obwohl könnt mer vielleicht auch ne halbe Stunde machen.*
* **Erklaere mir kurz etwas ueber Alexander ansich ist.** — *Alexander an_sich ist ja nicht ganz so einfach, aber er ist ein sehr sehr lieber Junge.*
* **Erklaere mir kurz etwas ueber Mechthild kommt mit.** — *Mechthild kommt mit zum Bahnhof, klar, einer muss ja das Gepäck schleppen.*
* **Erklaere mir kurz etwas ueber Mama ist jetzt.** — *Mama ist jetzt einkaufen, da müssen wir noch ein_bisschen warten.*
* **Erklaere mir kurz etwas ueber Leo wie das.** — *Leo, wie das hier unten aussieht, sieht man nämlich auch ganz und gar schlecht.*
* **Erklaere mir kurz etwas ueber Helmut du hast.** — *Helmut, du hast das ja heute mitgekriegt, daß ich jetzt vorhabe, nach Norderney zu fahrn.*
* **Erklaere mir kurz etwas ueber Ernie muss natürlich.** — *Ernie muss natürlich gleich kommen und gucken, was passiert und ob er helfen kann.*
* **Erklaere mir kurz etwas ueber Leo irgendwie irgendwie.** — *Leo, irgendwie irgendwie bin ich heute mit meinen Brezeln nicht ganz zufrieden, die sehen nicht so aus wie ich s...*
* **Erklaere mir kurz etwas ueber Mone du hast.** — *Mone, du hast doch Maxe versprochen, daß die die Lalas nicht nimmst.*
* **Erklaere mir kurz etwas ueber Nikolas muss das.** — *Nikolas muss das Gerät auf jeden Fall, unbedingt heile zurückbekommen.*
* **Erklaere mir kurz etwas ueber Und da geht.** — *Und da geht es jetzt darum, dass ihr, wenn ich los sage, immer die richtigen Zeichen unten drunter zu malen.*
* **Erklaere mir kurz etwas ueber Wilhelmine aber das.** — *Wilhelmine, aber das hier wird dir dann auch nicht mehr allzu lange passen, hm, was du da anhast.*
* **Erklaere mir kurz etwas ueber Andreas der Papa.** — *Andreas, der Papa hat doch eben gesagt, du sollst da nicht drauffahren.*
* **Erklaere mir kurz etwas ueber Christiane jetzt haben.** — *Christiane, jetzt haben wir die Haferflocken hier schon in Strumpfschublade.*
* **Erklaere mir kurz etwas ueber Juli ist sehr.** — *Juli ist sehr traurig, denn sie hat ihren Lieblingsschal verloren und weiß nicht mehr wo.*
* **Erklaere mir kurz etwas ueber Entschuldigung ich habe.** — *Entschuldigung, ich habe. im Schaufenster gesehen, dass sie auch. so Armreifen haben.*
* **Erklaere mir kurz etwas ueber Mama wollte mal.** — *Mama wollte mal in das Buch gucken, ne, wir haben ein neues Buch ausgeliehen, ne, aus der Bücherei, aus der Kind...*
* **Erklaere mir kurz etwas ueber Marieke jeden Tag.** — *Marieke, jeden Tag darf man eine Sache abmachen und du hast ja sogar schon zwei Sachen abgemacht, eine Erdbeere ...*
* **Erklaere mir kurz etwas ueber Leo quatsch mal.** — *Leo, quatsch mal was, sonst haben wir hier eine ganz stumme zehn Minuten.*
* **Erklaere mir kurz etwas ueber Lena wird nicht.** — *Lena wird nicht mehr getragen, denn sonst drückt sie zu sehr auf den neuen Bruder.*
* **Erklaere mir kurz etwas ueber Leo ich denke.** — *Leo, ich denke mit Graus daran, was wir morgen alles mitnehmen müssen nach Stuttgart.*
* **Erklaere mir kurz etwas ueber Leo deine Tante.** — *Leo, deine Tante haut sich ja wieder eine ganz große Portion rein.*
* **Erklaere mir kurz etwas ueber Leo da legen.** — *Leo, da legen wir aber mal die Karten weg, hm, die Karten müssen wir mal weglegen.*
* **Erklaere mir kurz etwas ueber Leo wir müssten.** — *Leo, wir müssten auch noch überlegen, was wir alles mitnehmen in unseren Urlaub für dich.*
* **Erklaere mir kurz etwas ueber Leo ich höre.** — *Leo, ich höre mir nur mal kurz die Nachricht auf dem Anrufbeantworter an, vielleicht war das was von Papa.*
* **Erklaere mir kurz etwas ueber Der ist doch.** — *Der ist doch ganz ruhig bei schnell, der macht nicht nur tsch tsch.*
* **Erklaere mir kurz etwas ueber Wilhelmine mach nicht.** — *Wilhelmine mach nicht gar so viel Lärm, sonst verstehen uns gar nicht alle.*
* **Erklaere mir kurz etwas ueber Und ein roter.** — *Und ein roter Stift und ein blau oder grüner Stift, wie ihr wollt.*
* **Erklaere mir kurz etwas ueber Pudding ja Pudding.** — *Pudding, ja Pudding hast du schon verschiedentlich gegessen, das ist wahr.*
* **Erklaere mir kurz etwas ueber Annika streift inzwischen.** — *Annika streift inzwischen Kara das Halfter über und hilft Lena mit Biene.*
* **Erklaere mir kurz etwas ueber Leo letztendlich läuft.** — *Leo, letztendlich läuft es sowieso darauf hinaus, dass ich des alles machen muss.*
* **Erklaere mir kurz etwas ueber Leo tust du.** — *Leo, tust du wenigstens mal die Reifen in die Reparaturwerkstatt zum Bus.*
* **Erklaere mir kurz etwas ueber Leo guck sie.** — *Leo, guck sie dir mal an, ja weißt, guck dir mal den einen Socken an, der hat nämlich jetzt schon ein Loch.*
* **Erklaere mir kurz etwas ueber Muss man die.** — *Muss man die Seite, also die Seite und dann die Seite rausnehmen.*
* **Erklaere mir kurz etwas ueber Wenn wir ein.** — *Wenn wir ein paar Tage warten, habe ich wieder ein bisschen Bart an.*
* **Erklaere mir kurz etwas ueber Leo es gibt.** — *Leo, es gibt jeden Tag für den Adventskalender ein Türchen vom ersten Dezember bis zum vier und zwanzigsten Deze...*
* **Erklaere mir kurz etwas ueber Kopfstand Dusche Eis.** — *Kopfstand, Dusche, Eis auf Wange, doch kein Mittel hilft für lang.*
* **Erklaere mir kurz etwas ueber Robert sieben Meter.** — *Robert, sieben Meter rundherum, da hab ich mal eine Scheibe gesehen, in London, im Museum.*
* **Erklaere mir kurz etwas ueber Caroline guck es.** — *Caroline. guck es is schon so spät. Liebe müssen uns jetzt mal anziehen.*
* **Erklaere mir kurz etwas ueber Und dann nimmt.** — *Und dann nimmt das Meister an zur Hand, er sagt dann Tschüss, sagt Bye-Bye.*
* **Erklaere mir kurz etwas ueber Leo hat ein.** — *Leo hat ein neues Bilderbuch in der Hand, das heißt “vom kleinen Maulwurf, der wissen wollte, wer ihm auf den Ko...*
* **Erklaere mir kurz etwas ueber Mama wollte einen.** — *Mama wollte einen Kletterturm für die Giraffe bauen, aber weil die so einen langen Hals hat, passt das nicht.*
* **Erklaere mir kurz etwas ueber Leo du fliegst.** — *Leo, du fliegst ja über die Mauern, das geht nicht, halte dich schön an die Wege.*
* **Erklaere mir kurz etwas ueber Und sie ist.** — *Und sie ist ja fürchterlich im Zug, bei der die Türen nicht auf sind.*
* **Erklaere mir kurz etwas ueber Peter Peters Schuhe.** — *Peter, Peters Schuhe, ja, die stehen bei uns noch im Schrank, ich weiß.*
* **Erklaere mir kurz etwas ueber Leo ich würde.** — *Leo, ich würde ja gerne noch ein_bisschen mit dem Bauernhof rumbasteln mit dir.*
* **Erklaere mir kurz etwas ueber Annette wenn du.** — *Annette, wenn du die Asche jetzt abmachst, dann kommt Feuer raus.*
* **Erklaere mir kurz etwas ueber Leo der braucht.** — *Leo, der braucht ja noch Ladung, da ist ja erst eine kleine Kartoffel drin.*
* **Erklaere mir kurz etwas ueber Ja wenn du.** — *Ja, wenn du das eigentlich weg nimmst, dann ist das ja kein Problem.*
* **Erklaere mir kurz etwas ueber Du kannst es.** — *Du kannst es auch so machen, wir brauchen ja bloß unten etwas abzudecken.*
* **Erklaere mir kurz etwas ueber Merit aber nicht.** — *Merit, aber nicht auf die Fensterbank, Merit, komm mal da runter.*
* **Erklaere mir kurz etwas ueber Caroline machen wir.** — *Caroline. machen wir jetzt ma Abendbrot 3. machen wir jetzt ma Abendbrot 5. faltest du was 14..*
* **Erklaere mir kurz etwas ueber Leo nicht zu.** — *Leo, nicht zu nah, das stört, nicht so nah, lass mal, Leo, es ist nicht gut.*
* **Erklaere mir kurz etwas ueber Caroline wenn du.** — *Caroline wenn du jetz nicht kommst dann frühstück ich alleine 1..*
* **Erklaere mir kurz etwas ueber Pu erkennt Haus.** — *Pu erkennt Haus noch nicht so richtig, weil er es noch nicht kannte.*
* **Erklaere mir kurz etwas ueber Niklas ich gebe.** — *Niklas, ich gebe jetzt der Cosima gerade was, jetzt hör auf, schon wieder hinter mir her zu schreien.*
* **Erklaere mir kurz etwas ueber Leo genug geschleckt.** — *Leo, genug geschleckt, du sollst ja auch gleich noch was essen, hm.*
* **Erklaere mir kurz etwas ueber Robbi also wenn.** — *Robbi, also wenn es auch Robbi ist, Robbi ist auch ein sehr freundlicher Roboter.*
* **Erklaere mir kurz etwas ueber Rotkraut Blaukraut bleibt.** — *Rotkraut “Blaukraut bleibt Blaukraut und Brautkleid bleibt Brautkleid”, sag das mal.*
* **Erklaere mir kurz etwas ueber VerbalIQ das heißt.** — *Verbal_I_Q, das heißt, alles was mit Sprechen zu tun hat beziehungsweise Denken.*
* **Erklaere mir kurz etwas ueber Leo bleibt heute.** — *Leo bleibt heute zuhause, weil er ein_bisschen Schnupfen und die Stimme ein_bisschen rau klingt.*
* **Erklaere mir kurz etwas ueber Caroline 3 komm.** — *Caroline 3. komm. jetzt wolln wir dich mal anziehn 2. der Hund wartet schon 6. ich möchte gerne frühstücken. Car...*
* **Erklaere mir kurz etwas ueber Fabio ist ja.** — *Fabio ist ja ich glaube, der ist im November auf die Welt gekommen.*
* **Erklaere mir kurz etwas ueber Wildschwein ja aber.** — *Wildschwein ja aber. der der Vater Wildschwein der hat noch ein andern Namen und der heisst Eber.*
* **Erklaere mir kurz etwas ueber Cosima hier ist.** — *Cosima, hier ist auch noch bisschen Banane, du wolltest doch Banane haben.*
* **Erklaere mir kurz etwas ueber Erbsen Enten Enten.** — *Erbsen Enten, Enten, ob Enten da sind, ja, können wir auch gucken.*
* **Erklaere mir kurz etwas ueber Maxe schneidet jetzt.** — *Maxe schneidet jetzt genau zwei Hälften und bricht die auseinander.*
* **Erklaere mir kurz etwas ueber Leo sprich mal.** — *Leo, sprich mal ein_bisschen mehr zum Mikrofon hin, dass die dich auch gut verstehen.*
* **Erklaere mir kurz etwas ueber Leo hampel nicht.** — *Leo, hampel nicht so rum, sonst geht das ganz schlecht mit dem ICE.*
* **Erklaere mir kurz etwas ueber Balthasar wir danken.** — *Balthasar, wir danken dir, nächstes Jahr komm wieder her, lustig, lustig.*
* **Erklaere mir kurz etwas ueber Leo hatte Schwarz.** — *Leo hatte Schwarz, ich habe Blau gewürfelt und du wirst wahrscheinlich jetzt auch wieder Schwarz würfeln.*
* **Erklaere mir kurz etwas ueber SchwesterMechthild hat aber.** — *Schwester_Mechthild hat aber einen hübschen Verband hier gemacht gemacht für des Lämmchen.*
* **Erklaere mir kurz etwas ueber Leo ich bin.** — *Leo, ich bin ein_bisschen verzweifelt hier mit dieser Konstruktion.*
* **Erklaere mir kurz etwas ueber Leo das geht.** — *Leo, das geht nicht mehr so, wenn du da noch eine Kurve dazwischenbaust.*
* **Erklaere mir kurz etwas ueber Leo jetzt hast.** — *Leo, jetzt hast du immer noch nicht die Hausschuh angezogen, wo hast sie denn jetzt wieder hingetan, da vorne.*
* **Erklaere mir kurz etwas ueber Rudi fotografiert dich.** — *Rudi fotografiert dich jetzt mit deinem “zukünftigen Auto”, ein Gruppenbild.*
* **Erklaere mir kurz etwas ueber Papa hat nur.** — *Papa hat nur das Kalenderblatt ein_bisschen länger hängen lassen.*
* **Erklaere mir kurz etwas ueber Robert wenn die.** — *Robert, wenn die so sitzen, da kann man mit ihnen sprechen und da kann man ihnen auch was zu essen geben und so.*
* **Erklaere mir kurz etwas ueber Mehr muss der.** — *Mehr muss der Hubschauber, glaube ich alle, okay, wenn du willst, dass die Autos auch was trinken, dann mach ich...*
* **Erklaere mir kurz etwas ueber Frau Ernsting schwimmt.** — *Frau Ernsting schwimmt wie eine Wilde, ihr scheint es wirklich wieder gut zu gehen.*
* **Erklaere mir kurz etwas ueber Roman das Spiel.** — *Roman, das Spiel ist immer noch nicht zu Ende, das kannst tagelang spielen.*
* **Erklaere mir kurz etwas ueber Dann müssen wir.** — *Dann müssen wir mal aufprobieren, Dann müssen wir aufprobieren die Kamera, dann kann man irgendwie Datum einsche...*
* **Erklaere mir kurz etwas ueber Dann stehste zwischen.** — *Dann stehste zwischen so ein kleines.. eh, Haus und so ein eh. rotes.*
* **Erklaere mir kurz etwas ueber Robert schieb doch.** — *Robert schieb doch mal dein Glas ein bisschen bisschen unter den Schreibtisch ja.*
* **Erklaere mir kurz etwas ueber Leo ist auch.** — *Leo ist auch gekrabbelt, aus lauter Solidarität, das habe ich wohl gesehen.*
* **Erklaere mir kurz etwas ueber Papa stellt schon.** — *Papa stellt schon mal die rote Tonne raus,, hier steht eine Mülltonne.*
* **Erklaere mir kurz etwas ueber Tja Arno rennt.** — *Tja, Arno rennt leider hin und her zwischen Kinderzimmer und Wohnzimmer.*
* **Erklaere mir kurz etwas ueber Mensch habee doch.** — *Mensch, habee doch kein Geld, habee doch eben meine viertausendsoundso weggegeben.*
* **Erklaere mir kurz etwas ueber Dann also dahin.** — *Dann also, dahin, wo du an so ein rot, so ein Haus, an so ein rotes Haus kommst.*
* **Erklaere mir kurz etwas ueber Mama hat auch.** — *Mama hat auch einen Spaten draußen ne und gräbt um im Garten bei uns ja.*
* **Erklaere mir kurz etwas ueber Groby sagt ne.** — *Groby sagt ne ich warte lieber bis du wieder kommst 2. viel Spass 4..*
* **Erklaere mir kurz etwas ueber Kerstin ich kann.** — *Kerstin, ich kann doch keine Aufnahme machen, wenn ich alles machen soll.*
* **Erklaere mir kurz etwas ueber Leo wenn es.** — *Leo, wenn es natürlich an dieser primitiven Anleitung schon wieder scheitern wird, ist natürlich sehr unangenehm.*
* **Erklaere mir kurz etwas ueber Simon guck mal.** — *Simon, guck mal, hier das Buch hast du noch angefangen hier, mit den Fahrzeugen.*
* **Erklaere mir kurz etwas ueber Kartoffeln sind auch.** — *Kartoffeln sind auch mal was Feines, du hast jetzt zwei Tage lang hintereinander mittags Kartoffeln gekriegt.*
* **Erklaere mir kurz etwas ueber Wurst an der.** — *Wurst an der Nase habe, und ich gehe durch die Straße dann jeder mal kommen und an meiner Wurst mal beißen.*
* **Erklaere mir kurz etwas ueber Und da legen.** — *Und da legen wir dann immer das Blatt hier, das eine Blatt, das legen wir dann so hin, dass wir nur das Beispiel...*
* **Erklaere mir kurz etwas ueber Sindbad hatte sich.** — *Sindbad hatte sich von seinem Schreck erholt und sagte, dass sie ohne Wind nicht weitersegeln könnten.*
* **Erklaere mir kurz etwas ueber Leo du interessierst.** — *Leo, du interessierst dich echt für Sachen, ich glaube, da habe ich mich in deinem Alter null für interessiert.*
* **Erklaere mir kurz etwas ueber Leo es geht.** — *Leo, es geht nicht, du weißt doch, dass man bei der Tonbandaufnahme keine Geschichten vorlesen kann.*
* **Erklaere mir kurz etwas ueber Annette kennt sich.** — *Annette kennt sich doch hier nicht aus gut dann ich lieber bei dir.*
* **Erklaere mir kurz etwas ueber Leo du hältst.** — *Leo, du hältst den Stift jetzt richtig klasse, weißt du das, ganz toll, ganz klasse.*
* **Erklaere mir kurz etwas ueber Guck mal hier.** — *Guck mal hier, da gibt es einen kleinen Kiosk, da kann man Eis kaufen, Apfelsaft, Tee, Kaffee, Würstchen, Schoko...*
* **Erklaere mir kurz etwas ueber Da muss man.** — *Da muss man dann auch all die Mittel und Arzneimittel, die man in letzter Zeit geschluckt hat, über ihr reichte ...*
* **Erklaere mir kurz etwas ueber Nahrung steht hier.** — *Nahrung steht hier auch “Wühlmäuse, andere kleine Säuger, Jungvögel, Kaltblüter, Insekten und Aß”.*
* **Erklaere mir kurz etwas ueber Kerstin wir gehen.** — *Kerstin, wir gehen wieder nochmal in die Stube und fahren den Kinderwagen in die Stube.*
* **Erklaere mir kurz etwas ueber Ich habe jetzt.** — *Ich habe jetzt die Lautstärke hier bei den Geräten ein bisschen höher gestellt und hoffe mal, dass das Gerät nic...*
* **Erklaere mir kurz etwas ueber Brettchen her gleich.** — *Brettchen her, gleich, wenn ich dem Stefan seines auch noch geschmiert habe.*
* **Erklaere mir kurz etwas ueber Niklas dein Stück.** — *Niklas, dein Stück Schokolade liegt in der Küche auf dem Tisch, wenn du das möchtest.*
* **Erklaere mir kurz etwas ueber Mensch hier hinten.** — *Mensch hier hinten ist, ja wirklich ein durcheinander, das ist, ja furchtbar.*
* **Erklaere mir kurz etwas ueber Caroline was hast.** — *Caroline was hast du eigentlich für ein Bild gemlat auf dem 1. Spielplatz 2. mit dem. Kreiden..*
* **Erklaere mir kurz etwas ueber Wilhelmine wir gucken.** — *Wilhelmine, wir gucken mal, ob wir dir ein lustigen lustiges Buch finden, hm oder ja hier der Bus, der ist doch ...*
* **Erklaere mir kurz etwas ueber Schätzchen wir müssen.** — *Schätzchen, wir müssen das zusammen angucken, nicht ziehen, Walross, Lobster, Zitterallgäufisch.*
* **Erklaere mir kurz etwas ueber Magneten ziehen sie.** — *Magneten ziehen sie an den Mast gebunden, das haben Jim und Lukas selbst erfunden.*
* **Erklaere mir kurz etwas ueber Aber wenn es.** — *Aber wenn es wieder kalt wird und der Schnee hat und kalt ist, braucht man den.*
* **Erklaere mir kurz etwas ueber Weißt du das.** — *Weißt du, das ist so, weißt du, kennst du die Galaxica, kennst den Schwuden.*
* **Erklaere mir kurz etwas ueber Leo für dich.** — *Leo, für dich gibt es echt nur eines, du willst immer nur eines, Zug.*
* **Erklaere mir kurz etwas ueber Radieschen soll man.** — *Radieschen soll man nicht ausspucken, die kaut man und schluckt sie dann.*
* **Erklaere mir kurz etwas ueber Wilhelmine hast schon.** — *Wilhelmine hast schon wieder deine Söckchen ausgezogen, wenn du so weitermachst, dann muss ich dir jetzt eine St...*
* **Erklaere mir kurz etwas ueber Da ist der.** — *Da ist der Stefan hingegangen und wenn der dich von was wegziehen will, der macht das dann einfach, der zert dann.*
* **Erklaere mir kurz etwas ueber Genau wenn noch.** — *Genau wenn noch mal noch im fuß Weil so schön ist ja da der Papa.*
* **Erklaere mir kurz etwas ueber Leo sag nicht.** — *Leo, sag nicht, dass du den Zug wieder zum Entgleisen gebracht hast.*
* **Erklaere mir kurz etwas ueber Mama hat einen.** — *Mama hat einen dicken Bauch, einen sehr dicken Bauch und er wird immer dicker.*
* **Erklaere mir kurz etwas ueber Pfadfinder das sind.** — *Pfadfinder, das sind in der Regel Gruppen von älteren Kindern.. die sich zusammentun, um draußen in der freien N...*
* **Erklaere mir kurz etwas ueber Da haben wir.** — *Da haben wir also da eine, ist auch ganz gut, da ist mein Semester auch zu Ende.*
* **Erklaere mir kurz etwas ueber Leo vielleicht finden.** — *Leo, vielleicht finden wir noch ein anderen tollen Fisch für dich, hm.*
* **Erklaere mir kurz etwas ueber Leo deine Weltkarte.** — *Leo, deine Weltkarte anzugucken ist für mich auch immer sehr interessant.*
* **Erklaere mir kurz etwas ueber Frank hat sich.** — *Frank hat sich eben abgemüht, da ein Wort zu lesen, und alle anderen haben zugehört und gar nix gesagt.*
* **Erklaere mir kurz etwas ueber Leo ich lege.** — *Leo, ich lege mich hier nur gerade ein Moment auf ein Teppich, aber ich habe die Augen weit offen.*
* **Erklaere mir kurz etwas ueber Weiß malt schon.** — *Weiß malt schon, Leo, aber auf dem weißen Block sieht man das nicht so toll.*
* **Erklaere mir kurz etwas ueber Kissen brauchen die.** — *Kissen brauchen die noch,, damit das richtig bequem ist, ne, ich verstehe.*
* **Erklaere mir kurz etwas ueber Juli klatscht begeistert.** — *Juli klatscht begeistert in die Hände und die Menschen dort wundern sich, weil so etwas noch nie vom Sturm herbe...*
* **Erklaere mir kurz etwas ueber Und bei der.** — *Und bei der Ina muss ich halt eben noch wissen, wann sie Geburtstag hat.*
* **Erklaere mir kurz etwas ueber Steckdose und du.** — *Steckdose und du muss ein bisschen weiter rüberrücken, weil ich mich neben dich setzen muss.*
* **Erklaere mir kurz etwas ueber Leo ist gerade.** — *Leo ist gerade zu beschäftigt, um mit mir blöde Spielchen zu machen, ich sehe es schon.*
* **Erklaere mir kurz etwas ueber Vorsicht mit der.** — *Vorsicht mit der Heizung Alisia. dass ihr euch da nicht wehtut. hier 1..*
* **Erklaere mir kurz etwas ueber Wilhelmine bei der.** — *Wilhelmine, bei der Tonbandaufnahme soll es nicht so viele Nebengeräusche geben.*
* **Erklaere mir kurz etwas ueber Leo du wir.** — *Leo, du, wir wollen doch schließlich die Brunnen machen, oder nicht, im in der Badewanne.*
* **Erklaere mir kurz etwas ueber Sch Guck mal.** — *Sch Guck mal hier, wo hast du eigentlich deine Lok jetzt im Metan.*
* **Erklaere mir kurz etwas ueber Niklaus ist ein.** — *Niklaus ist ein braver Mann. den man nicht gnug loben kann lustig lustig tralalala. bald ist Niklausabend da bal...*
* **Erklaere mir kurz etwas ueber IlseBilse auf den.** — *Ilse_Bilse auf den Kopf stellen und mit den weichen Pinselhaaren zarte Kinderhaut streicheln.*
* **Erklaere mir kurz etwas ueber Maxe wenn da.** — *Maxe, wenn da so 'n Druck hintersitzt, dann gibt die dir den nicht.*
* **Erklaere mir kurz etwas ueber Marieke weiß ja.** — *Marieke weiß ja noch nicht, in welche Richtung sie das machen muss.*
* **Erklaere mir kurz etwas ueber Kerstin wir müssen.** — *Kerstin, wir müssen jetzt mal gut überlegen, was wir noch spielen.*
* **Erklaere mir kurz etwas ueber Leo oben drauf.** — *Leo, oben drauf geht klappt nicht so toll, warte, oben drauf ist nicht so gut mit den Stiften.*
* **Erklaere mir kurz etwas ueber Eisenbahnpräsident hin Eisenbahnpräsident.** — *Eisenbahnpräsident hin, Eisenbahnpräsident her, aber das ging nicht gut.*
* **Erklaere mir kurz etwas ueber Tiger ist nicht.** — *Tiger ist nicht unter dem Sofa und nicht hinter der Heizung, auch nicht im Schrank und nicht auf der Hutablage.*
* **Erklaere mir kurz etwas ueber Vorischt Alisia nich.** — *Vorischt Alisia nich mit dem Fuss musst du aufpassen 4. guck mal was ist denn da da was ist denn da.*
* **Erklaere mir kurz etwas ueber Ernie kommt jetzt.** — *Ernie kommt jetzt hier hin, dahinter ist ein Würstchenverkäufer und Ernie sagt, einmal Würstchen mit Senf, bitte.*
* **Erklaere mir kurz etwas ueber Caroline stell dir.** — *Caroline stell dir vor die Lieblingsfarbe von Alex is auch schwarz.*
* **Erklaere mir kurz etwas ueber Das sind also.** — *Das sind also vier Wege und ihr fangt vorne an und geht so weit wie ihr könnt.*
* **Erklaere mir kurz etwas ueber Lobster dass ist.** — *Lobster, dass ist nett, dass du dich liebevoll auf meinen Schoß setzt.*
* **Erklaere mir kurz etwas ueber Papp Genau das.** — *Papp Genau das ist die mutter von Jasmin und das ist der vater von Fabian.*
* **Erklaere mir kurz etwas ueber Händler und so.** — *Händler und so was ja Gaukler waren Unterhaltungsleute was haben die denn da gemacht die Händler die haben ja ni...*
* **Erklaere mir kurz etwas ueber Pauline gibst de.** — *Pauline, gibst de mir mal die Anleitung, da steht doch drunter, was man auf welchen Feldern machen kann.*
* **Erklaere mir kurz etwas ueber Leo aber den.** — *Leo, aber den kriegen wir ja gott_sei_dank nicht, wir kriegen ja den Spargel aus der Magdeburger Börde.*
* **Erklaere mir kurz etwas ueber Die stehen da.** — *Die stehen da auf der Straße und warten darauf, dass der Zug wieder durchgefahren ist und dass dann die Schranke...*
* **Erklaere mir kurz etwas ueber Doch mit ein.** — *Doch, mit ein bisschen Mühe, Arno geht Kiwi ist ein bisschen sap.*
* **Erklaere mir kurz etwas ueber Sven hat die.** — *Sven hat die heute in einen Schuhkarton gepackt, damit die immer mal zusammenbleiben.*
* **Erklaere mir kurz etwas ueber Leo eigentlich könnten.** — *Leo, eigentlich könnten wir mal für das Fenster ein schönen Drachen basteln, du.*
* **Erklaere mir kurz etwas ueber Leo ich wage.** — *Leo, ich wage es ja gar nicht, dir zu sagen, dass es ein Thema gibt im Kindergarten und ich überlege die ganze Z...*
* **Erklaere mir kurz etwas ueber Marieke dann ist.** — *Marieke, dann ist das nicht das richtige Spiel, dann spielen wir was anderes.*
* **Erklaere mir kurz etwas ueber Schau mal das.** — *Schau mal, das ist ein Schulbus, da sind nurust acht, neun, zehn, siebenunddreißig, genau.*
* **Erklaere mir kurz etwas ueber Schaf und Kuh.** — *Schaf und Kuh kriegen jetzt einen großen Topf voll mit Tomatensalat.*
* **Erklaere mir kurz etwas ueber Julie wird das.** — *Julie wird das Geld auch nicht überweisen, weil sie kein Geld hat.*
* **Erklaere mir kurz etwas ueber Mensch jetzt haste.** — *Mensch jetzt haste nur noch eins. und wer hat. den Vogel mit dem Kukuck 3..*
* **Erklaere mir kurz etwas ueber Leo vielleicht sollten.** — *Leo, vielleicht sollten wir das noch besser auf ein Teppich machen, hm.*
* **Erklaere mir kurz etwas ueber Mechthild möchte noch.** — *Mechthild möchte noch gerne ein_paar kluge Worte von dir hören, bevor sie die Kamera abstellt.*
* **Erklaere mir kurz etwas ueber Sollen wir noch.** — *Sollen wir noch ein bisschen mit deinen Autos Oh, guck mal was der geladen hat hier.*
* **Erklaere mir kurz etwas ueber Batterien haben wir.** — *Batterien haben wir schon ausgetauscht und ging trotzdem nicht mehr an.*
* **Erklaere mir kurz etwas ueber Wilhelmine wollte einbisschen.** — *Wilhelmine wollte ein_bisschen was machen und du reißt wieder alles an dich, das ist ganz schön blöd von dir.*
* **Erklaere mir kurz etwas ueber Leo guck guck.** — *Leo, guck guck guck auf deine Karten und dann entscheide, was du brauchen könntest.*
* **Erklaere mir kurz etwas ueber Auto ist ja.** — *Auto ist ja auch da vorne, das gehört ja überhaupt gar nicht auf die Gleise, hm.*
* **Erklaere mir kurz etwas ueber Leo noch einmal.** — *Leo, noch einmal den Ton und ich nehme es weg, noch einen Ton und ich nehme ihn weg.*
* **Erklaere mir kurz etwas ueber Eichi jetzt musst.** — *Eichi, jetzt musst du hier durch den Tunnel hindurch, um an die Nuss heranzukommen.*
* **Erklaere mir kurz etwas ueber Leo des ist.** — *Leo, des ist ein kluger Spruch, der da heißt, die dümmsten Bauern ernten die größten Kartoffeln.*
* **Erklaere mir kurz etwas ueber Maria und Josef.** — *Maria und Josef, die haben den kleinen Jesus ganz fest im Arm und freuen sich, dass er da ist, ne.*
* **Erklaere mir kurz etwas ueber Leo hör mit.** — *Leo hör mit dem Geknipse auf, das nervt jetzt gerade ein_bisschen.*
* **Erklaere mir kurz etwas ueber Papa hat mir.** — *Papa hat mir ja, Papa hat mir gesagt, der Opa hat das mitgebracht.*
* **Erklaere mir kurz etwas ueber Mone kriegt das.** — *Mone kriegt das, das gehört da hin, nein das gehört da hin guck mal hier ist eine Gabel.*
* **Erklaere mir kurz etwas ueber Maxe ist hier.** — *Maxe ist hier an seinem Regal und sucht hier nach dem Zoobilderbuch.*
* **Erklaere mir kurz etwas ueber Beduinen sind Menschen.** — *Beduinen sind Menschen, die in der Wüste oder Fast leben und immer weiterziehen.*
* **Erklaere mir kurz etwas ueber Leo Leo geh.** — *Leo Leo, geh bitte runter, du bist mitten auf meinem Magen sitzt du drauf, bitte nicht.*
* **Erklaere mir kurz etwas ueber Mama ihr kommt.** — *Mama, ihr kommt mal, und wenn ihr gekommen seid und weg wieder seid, ziehe ich auch eine Hose an.*
* **Erklaere mir kurz etwas ueber Waschschaum die Bürsten.** — *Waschschaum, “die Bürsten wirbeln los und schrubben schrubbel schrubbel schrubbel schrubbel schrubbel schrubbel ...*
* **Erklaere mir kurz etwas ueber Jetzt legen wir.** — *Jetzt legen wir wieder oben hin, Da haben wir nämlich das Beispiel, wo wir lernen, wie es geht.*
* **Erklaere mir kurz etwas ueber Reis mit Zwiebel.** — *Reis mit Zwiebel, Möhre, Erbsen und Ei und Kräutern noch gerieben.*
* **Erklaere mir kurz etwas ueber Schnecken sind das.** — *Schnecken sind das, genau, die laufen immer durch den Garten und fressen den Salat an, hm.*
* **Erklaere mir kurz etwas ueber Schatz du darfst.** — *Schatz, du darfst die nur behalten, wenn du ein Pärchen hast, das bedeutet, wenn beide gleich sind.*
* **Erklaere mir kurz etwas ueber Leo sie hat.** — *Leo, sie hat es wirklich nicht bös gemeint, sie ist einfach ein kleines.*
* **Erklaere mir kurz etwas ueber Düsenflugzeuge und so.** — *Düsenflugzeuge und so Hubschrauber, wo du mit in Kinderladen fliegst.*
* **Erklaere mir kurz etwas ueber Schätzelein die Ina.** — *Schätzelein, die Ina soll auch ein bisschen bisschen Obst essen, die isst viel zu wenig Obst.*
* **Erklaere mir kurz etwas ueber Auto wollen mal.** — *Auto, wollen mal sehen, ja ein kleines Auto, kleines, feines Auto.*
* **Erklaere mir kurz etwas ueber Sindbad holte sich.** — *Sindbad holte sich eine Säge und sägte den brennenden Mast. warte. einfach ab.*
* **Erklaere mir kurz etwas ueber Mama wollte eigentlich.** — *Mama wollte eigentlich was zu essen machen für Papa und für mich, du.*
* **Erklaere mir kurz etwas ueber Tim verabschiedet sich.** — *Tim verabschiedet sich vom Papa, Anna sitzt hier und heißt Helga, sie tröstet Ingo.*
* **Erklaere mir kurz etwas ueber Leo irgendwie könnt.** — *Leo, irgendwie könnt dein Papa auch mal bald kommen, finde ich so.*
* **Erklaere mir kurz etwas ueber Leo aber dann.** — *Leo, aber dann dann können wir ja hier nirgendwo mehr durchlaufen.*
* **Erklaere mir kurz etwas ueber Leo dein TShirt.** — *Leo, dein T_Shirt sieht echt verheerend aus, das müssen wir in die Wäsche tun, fürchte ich.*
* **Erklaere mir kurz etwas ueber Dass man dich.** — *Dass man dich nicht keine fünf Minuten an den Augen lassen kann, das ist dann irgendwas.*
* **Erklaere mir kurz etwas ueber Leo wir hatten.** — *Leo, wir hatten eigentlich gesagt, dass wir keine Knete mehr machen.*
* **Erklaere mir kurz etwas ueber Wilhelmine jetzt musst.** — *Wilhelmine, jetzt musst du mal zur S_Seite, jetzt muss ich den Leo mal trösten.*
* **Erklaere mir kurz etwas ueber Kerstin steig erst.** — *Kerstin, steig erst mal wieder in die Hose, sonst sonst gucken wir nicht, komm.*
* **Erklaere mir kurz etwas ueber Wilhelmine komm wir.** — *Wilhelmine, komm, wir bauen mal hier ein Bahnhof hin, wenn der Leo so ist.*
* **Erklaere mir kurz etwas ueber Ernie du hast.** — *Ernie, du hast erst gerade ein Zweigangmenü zu dir genommen, was recht üppig war.*
* **Erklaere mir kurz etwas ueber Vielleicht hätte ich.** — *Vielleicht hätte ich das Mikro doch besser gleich im Kinderzimmer aufstellen sollen.*
* **Erklaere mir kurz etwas ueber Marieke aber im.** — *Marieke, aber im Schwimmbad wird es auf die Dauer ziemlich nass zum wohnen.*
* **Erklaere mir kurz etwas ueber Schnecke na das.** — *Schnecke, na das ist eigentlich der Schwanz vom Nashorn, oder nicht.*
* **Erklaere mir kurz etwas ueber Oh Arno ich.** — *Oh Arno, ich muss dir auch noch ein Tuch holen, habe ich vergessen.*
* **Erklaere mir kurz etwas ueber Wilhelmine nicht hier.** — *Wilhelmine nicht hier runterklettern wieder, ich weiß, dass du das auch schon probiert hast, aber ich finde das ...*
* **Erklaere mir kurz etwas ueber Medizin kriegt der.** — *Medizin kriegt der natürlich auch und ein_bisschen Salbe, pass auf.*
* **Erklaere mir kurz etwas ueber Leo du klingst.** — *Leo, du klingst heute so komisch, du klingst heute so, hm, ich weiß auch nicht.*
* **Erklaere mir kurz etwas ueber Leon stellt sich.** — *Leon stellt sich schon mal ein bisschen an, ne, der mag keinen Hustensaft und der weint beim Haare auswaschen.*
* **Erklaere mir kurz etwas ueber Marieke du wolltest.** — *Marieke, du wolltest ja gerade die Triola haben, jetzt hast du die Triola und Sven die Flöte.*
* **Erklaere mir kurz etwas ueber Leo was ist.** — *Leo, was ist mit dem alten V_W_Käfer, ich habe es dir doch eigentlich erklärt.*
* **Erklaere mir kurz etwas ueber Leo geh mal.** — *Leo,, geh mal raus, hier gibt es jetzt wirklich nichts zu sehen jetzt für dich.*
* **Erklaere mir kurz etwas ueber Helmut schau mal.** — *Helmut, schau mal, der Platz sieht auch gut aus, die fahrn auch nie drauf, die nehmen auch ihren Wagen nicht mit.*
* **Erklaere mir kurz etwas ueber Simon da ist.** — *Simon, da ist doch der Sandkasten zu Ende, da wo Mama sitzt, guck mal.*
* **Erklaere mir kurz etwas ueber Ich war noch.** — *Ich war noch ein Kindergartenkind, die Anne war ein Schulkinder, die war immer durch die Wand gerannt.*
* **Erklaere mir kurz etwas ueber Leo sag mal.** — *Leo, sag mal, willst du nicht deine Hausschuhe anziehen, nicht dass du frierst.*
* **Erklaere mir kurz etwas ueber Mama muss erst.** — *Mama muss erst mal etwas finden, wie sie das da wieder rauskriegt.*
* **Erklaere mir kurz etwas ueber Wilhelmine hat wieder.** — *Wilhelmine hat wieder mal die phänomenal kältesten Füße, die ich kenne.*
* **Erklaere mir kurz etwas ueber Papa der hat.** — *Papa der hat nächste Woche auch Ferien, dann fahren wir morgens in die Stadt.*
* **Erklaere mir kurz etwas ueber Mama muss jetzt.** — *Mama muss jetzt gleich wieder losfahren und die Pia wieder abholen, die konnte aufbleiben, Simon.*
* **Erklaere mir kurz etwas ueber Sindbad lehnte an.** — *Sindbad lehnte an der Reling und schaute trübselig zu seinem Segel hinauf.*
* **Erklaere mir kurz etwas ueber Kopfschmerzen heißen Kopfschmerzen.** — *Kopfschmerzen heißen Kopfschmerzen, weil dann ja der Kopf wehtut.*
* **Erklaere mir kurz etwas ueber Tobias da geh.** — *Tobias, da geh ich manchmal nach Mainz und da sind doch auch ganz viele Doktoren.*
* **Erklaere mir kurz etwas ueber Und das sind.** — *Und das sind echte Wände, hier kann man also da nicht die Maus ist schon tot.*
* **Erklaere mir kurz etwas ueber Katze hör du.** — *Katze, hör du mal da auf, beim Mikado kannst de doch nicht hier rumrennen.*
* **Erklaere mir kurz etwas ueber Caroline will mir.** — *Caroline will mir mein Strickzeug aus der Hand nehmen und. auf mich draufklettern 3. hopp hopp hopp hopp hopp.*
* **Erklaere mir kurz etwas ueber Leo vorsichtig Mensch.** — *Leo, vorsichtig, Mensch, hier ist die Wilhelmine, tritt sie bitte nicht.*
* **Erklaere mir kurz etwas ueber Leo wenn das.** — *Leo, wenn das so weiter geht, kann ich das Ding hier gleich abbauen.*
* **Erklaere mir kurz etwas ueber Niklas Niklas du.** — *Niklas Niklas, du musst ein bisschen weggehen, sonst sehe ich die Cosima nicht.*
* **Erklaere mir kurz etwas ueber Wenn ich euch.** — *Wenn ich euch gehen geladen hätte, hättet ihr euch gleich die Köpfe eingeschlagen.*
* **Erklaere mir kurz etwas ueber Leo da können.** — *Leo, da können wir nur schwer Magneten befestigen an dieser hier, hm.*
* **Erklaere mir kurz etwas ueber Schußscheibenlaufspiel für zwei.** — *Schußscheibenlaufspiel für zwei bis fünf Spieler, von acht bis neun und neunzig Jahren.*
* **Erklaere mir kurz etwas ueber Robert rutsch doch.** — *Robert, rutsch doch einfach bisschen dahinten hin und mach da was mit den Autos.*
* **Erklaere mir kurz etwas ueber Hilfe Leo ich.** — *Hilfe Leo, ich glaube, das wird nichts, ich glaube, wir müssen das noch mal machen.*
* **Erklaere mir kurz etwas ueber Stufe für Stufe.** — *Stufe für Stufe, Sprosse für Sprosse muss ich wieder hinauf, ich armer armer Klettermax.*
* **Erklaere mir kurz etwas ueber Leo versuche nicht.** — *Leo, versuche nicht, mich zu hauen, ich bin wirklich stärker als du.*
* **Erklaere mir kurz etwas ueber Cosima du musst.** — *Cosima, du musst Niklas rutsch einmal bissel, dass sie an die Giraffen kann.*
* **Erklaere mir kurz etwas ueber Spaghetti gab es.** — *Spaghetti gab es erst dann, als die Leute anfingen, nach Italien zu verreisen.*
* **Erklaere mir kurz etwas ueber Papa hat sein.** — *Papa hat sein Handy vergessen auf lautlos zu stellen und jetzt pfeift das immer.*
* **Erklaere mir kurz etwas ueber Piemmchen hast du.** — *Piemmchen hast du immer aufs Klo gemacht. ja aber Schietchen nicht..*
* **Erklaere mir kurz etwas ueber Cosima komm wir.** — *Cosima, komm wir gehen heute in den Zoo, schlugen Tante und Onkel vor.*
* **Erklaere mir kurz etwas ueber Moment nee das.** — *Moment.. nee, das sind jetzt die kleinen Haare, die wir da sehn du, das is nur von dem jetzt is. das is nich.*
* **Erklaere mir kurz etwas ueber Guck da läuft.** — *Guck, da läuft die Mama nochmal ganz schnell zurück und holt den kleinen Bären.*
* **Erklaere mir kurz etwas ueber Leo tritt mal.** — *Leo, tritt mal nicht dagegen, was immer du trittst, mach es nicht.*
* **Erklaere mir kurz etwas ueber Simone also bevor.** — *Simone also bevor die Mutter das Kind in 's Bett legt, gibt sie ihm etwas zu eßen.*
* **Erklaere mir kurz etwas ueber Robert du weißt.** — *Robert, du weißt mit dem Hände anmalen und so, das muss man im Sommer machen.*
* **Erklaere mir kurz etwas ueber Und seht ihr.** — *Und seht ihr braucht immer bloß, da könnt ihr anfangen, da könnt Ihr aufhören.*
* **Erklaere mir kurz etwas ueber Schnecke die hat.** — *Schnecke, die hat manchmal so eine lange Zunge, die da vorne raus guckt.*
* **Erklaere mir kurz etwas ueber Ja da gibt.** — *Ja, da gibt es ja so einen Spruch, deswegen sagt es Messer, Gabel, Kinder.*
* **Erklaere mir kurz etwas ueber Leo ich pack.** — *Leo, ich pack dann jetzt mal das Entenspiel ein, wenn du das nicht mehr mit mir spielen möchtest, hm.*
* **Erklaere mir kurz etwas ueber Oma ich bin.** — *Oma, ich bin doch nur ein süßer Osterhase, da musst du ja keine Angst haben.*
* **Erklaere mir kurz etwas ueber Leo ich versuche.** — *Leo, ich versuche mich mal hier an der Giraffe, die gefällt mir ja eigentlich ziemlich gut, vielleicht kann ich ...*
* **Erklaere mir kurz etwas ueber Mama macht den.** — *Mama macht den Anspitzer auf, weil da jetzt eine Spitze drin feststeckt.*
* **Erklaere mir kurz etwas ueber Rippen kannst du.** — *Rippen, kannst du fühlen, das sind hier diese diese Knochen, die hier so quer laufen, guck, fühl.*
* **Erklaere mir kurz etwas ueber Quatsch aber ihm.** — *Quatsch, aber ihm zu Ehren ist auch die Max_Klinger_Brücke ja benannt.*
* **Erklaere mir kurz etwas ueber Ja und gibt.** — *Ja, und gibt ja diese Bücher mit diesen kleinen Bildchen da drin.*
* **Erklaere mir kurz etwas ueber So und jetzt.** — *So und jetzt haben wir hier ein Blatt, damit können wir abdecken.*
* **Erklaere mir kurz etwas ueber Leo die können.** — *Leo, die können doch jetzt nicht zum Mittagessen fahren, wir haben hier einen Brand.*
* **Erklaere mir kurz etwas ueber Übermut und Tunichtgut.** — *Übermut und Tunichtgut gehen auf die Reise, patschen durch die Sümpfe, nass sind Schuh und Strümpfe.*
* **Erklaere mir kurz etwas ueber Schatz wir können.** — *Schatz, wir können jetzt damit keinen Otto hören, die Batterien im Kassettenrekorder sind leer.*
* **Erklaere mir kurz etwas ueber Eule ist auch.** — *Eule ist auch noch nicht erwachsen, darf auch noch kein Bier trinken.*
* **Erklaere mir kurz etwas ueber Pauline du musst.** — *Pauline, du musst immer Augen aufmachen und gucken, ob ich es richtig gemacht hab.*
* **Erklaere mir kurz etwas ueber Motorboote gibt es.** — *Motorboote gibt es da, ganz große Boote, ja Schiffe kannst du da sehen, genau.*
* **Erklaere mir kurz etwas ueber Sauce brauche ich.** — *Sauce brauche ich auch, ich mag nämlich nicht Nudeln wenn die ohne Sauce sind.*
* **Erklaere mir kurz etwas ueber Leo jetzt such.** — *Leo, jetzt such doch mal die Zwischenteile, die wir vorhin noch hatten.*
* **Erklaere mir kurz etwas ueber Glas ist gerade.** — *Glas ist gerade ein_bisschen schwer erhältlich, hier ist nämlich keines mehr drin.*
* **Erklaere mir kurz etwas ueber Maxe holt n.** — *Maxe holt 'n Hocker in der Küche und du holst 'n Hocker im Kinderzimmer.*
* **Erklaere mir kurz etwas ueber Mone die kann.** — *Mone die kann doch schon richtig auf 's auf den se auf den Sitz sitzen wie große Leute.*
* **Erklaere mir kurz etwas ueber Vier min Minuten.** — *Vier min Minuten, wenn man auf den Weihnachtsmann wartet, aufs Klingeln, sind sehr lange.*
* **Erklaere mir kurz etwas ueber Eule ist hier.** — *Eule ist hier und Osterhase ist nämlich hier, guck, es sind nämlich alle da.*
* **Erklaere mir kurz etwas ueber Leo eigentlich könntest.** — *Leo, eigentlich könntest du diese Jacke auch mit dem T_Shirt drunter anziehen.*
* **Erklaere mir kurz etwas ueber Bilder angucken ist.** — *Bilder angucken ist, dass wir drüber sprechen und so, aber kein kein Vorlesen.*
* **Erklaere mir kurz etwas ueber Stefan warte ich.** — *Stefan, warte, ich hab ihn halb nur geschnitten, nimm dir ein Tellerchen.*
* **Erklaere mir kurz etwas ueber Maus sag doch.** — *Maus, sag doch ein Ton, dass ich bitte aufstehen soll oder sonst irgendwas.*
* **Erklaere mir kurz etwas ueber Leo drängel mich.** — *Leo, drängel mich nicht so, jetzt hat der Elefant hinten einen Klumpfuß gekriegt.*
* **Erklaere mir kurz etwas ueber Pauline guckst de.** — *Pauline, guckst de mal, dass du die vielleicht mit dem Löffel isst.*
* **Erklaere mir kurz etwas ueber Dann hast du.** — *Dann hast du lei hat er vielleicht leise gesagt, aber dann kannst du nicht hören.*
* **Erklaere mir kurz etwas ueber Leo tu das.** — *Leo, tu das mal mal da sicherheitshalber wieder in das Körbchen rein, nicht dass das verloren geht.*
* **Erklaere mir kurz etwas ueber Apfelsaftschorle ist ja.** — *Apfelsaftschorle ist ja grundsätzlich was Leckeres, aber wenn was anderes erwartet, schmeckt das ziemlich eklig.*
* **Erklaere mir kurz etwas ueber Fänger und Joachim.** — *Fänger und Joachim zwölf fünf finger jetzt schwimmen wir alle zusammen.*
* **Erklaere mir kurz etwas ueber Wenn man gegen.** — *Wenn man gegen die Mauer läuft, dann kann ich das Kästchen nicht rechnen.*
* **Erklaere mir kurz etwas ueber Leo da ging.** — *Leo, da ging doch schon was. schief hier bei mir gerade wieder mal.*
* **Erklaere mir kurz etwas ueber Marieke waren denn.** — *Marieke waren denn heute alle Kinder da bei den Kirchenmäusen oder waren auch welche.*
* **Erklaere mir kurz etwas ueber Fuchs du hast.** — *Fuchs du hast die. Gans gestohlen. gib sie wieder her, gib sie wieder her.*
* **Erklaere mir kurz etwas ueber Leo die die.** — *Leo, die, die, der arme Zug muss ja wieder durch, ohne Gleise fahren, das ist ja wirklich lästig, das können wir...*
* **Erklaere mir kurz etwas ueber Von unten bis.** — *Von unten bis ganz nach oben und da bin ich jetzt drauf mit meinem Auto.*
* **Erklaere mir kurz etwas ueber Lokführer müssen wir.** — *Lokführer müssen wir noch in den ICE reinsetzen, den hat Mechthild vergessen, hm.*
* **Erklaere mir kurz etwas ueber Leo soweit ich.** — *Leo, soweit ich weiß, habt ihr doch auch im. Zoo gewisse Dinge gegessen.*
* **Erklaere mir kurz etwas ueber Caroline hat jetzt.** — *Caroline hat jetzt grade angefangen so. einzelne Stellen zu malen.*
* **Erklaere mir kurz etwas ueber Mechthild hier ist.** — *Mechthild, hier ist die Maren, du, wir haben ein Problem mit einem Mikro.*
* **Erklaere mir kurz etwas ueber Pauline ich würde.** — *Pauline ich würde dich bitten, nicht alle Gummis auf einmal zu essen.*
* **Erklaere mir kurz etwas ueber Mama muss erstmal.** — *Mama muss erstmal gucken, wie man denn so einen Frosch malen kann.*
* **Erklaere mir kurz etwas ueber Agnes setzt dich.** — *Agnes, setzt dich mal hin und die Füße da draus das ist einfacher so.*
* **Erklaere mir kurz etwas ueber Donnerstag oder Freitag.** — *Donnerstag oder Freitag, die müssen erst Bescheid kriegen, wo sie jetzt hin sollen.*
* **Erklaere mir kurz etwas ueber Wie du eben.** — *Wie du eben, also durchstreichen und gut ja man muss das so heraus suchen was genauso aussieht wie das vor dem s...*
* **Erklaere mir kurz etwas ueber Mama hat letzten.** — *Mama hat letzten ein paar wieder hier in den Korb geworfen, weil die. einfach nur so im Wohnzimmer lagen.*
* **Erklaere mir kurz etwas ueber Genau dann wird.** — *Genau, dann wird die Lok abgekoppelt, dann macht es ganz lauten Lärm, das hast du ja Dopingkontrolle.*
* **Erklaere mir kurz etwas ueber Carsten wir können.** — *Carsten, wir können jetzt die Hände waschen, Mittagessen is gleich fertig.*
* **Erklaere mir kurz etwas ueber Zeppelin kennst du.** — *Zeppelin, kennst du das schon, da können unten auch Menschen mitfahren.*
* **Erklaere mir kurz etwas ueber Merit du bist.** — *Merit, du bist ein bisschen eklig im Moment mit deinem Hunde_A_A.*
* **Erklaere mir kurz etwas ueber Weihnachten ist erst.** — *Weihnachten ist erst, wenn du das letzte Türchen von deinem Adventskalender aufgemacht hast.*
* **Erklaere mir kurz etwas ueber Dann machst du.** — *Dann machst du davor und in der Schweiz kletterst Du gleich weiter.*
* **Erklaere mir kurz etwas ueber Wilhelmine die Gummiringe.** — *Wilhelmine, die Gummiringe lass mal da, die braucht der Leo glaube ich.*
* **Erklaere mir kurz etwas ueber Leo also zwei.** — *Leo, also zwei Eisenbahnen glaube ich wird verkraftet dein Zimmer nicht.*
* **Erklaere mir kurz etwas ueber Scheren auf dem.** — *Scheren auf dem Boden finde ich nicht so prickelnd, wenn ich ehrlich sein soll.*
* **Erklaere mir kurz etwas ueber Leo halt mal.** — *Leo, halt mal mit der Hand das Töpfchen fest. und mit der löffelst du.*
* **Erklaere mir kurz etwas ueber Marieke ist ja.** — *Marieke ist ja gar nicht da, ne, dann kann sie ihn auch nicht kaputt machen.*
* **Erklaere mir kurz etwas ueber Kerstin weisste was.** — *Kerstin, weisste was, du kannst gleich mal ein_paar hinter die Ohren haben.*
* **Erklaere mir kurz etwas ueber Ende von dem.** — *Ende von dem Lied ist immer daß sie hier volle Pulle aufdreht, Stöpsel reinmacht und hier wegläuft, und dann sch...*
* **Erklaere mir kurz etwas ueber Mone werf mal.** — *Mone, werf mal den Lala in 's Bett, den brauchst du nicht. jetzt.*
* **Erklaere mir kurz etwas ueber Olaf kann soviel.** — *Olaf kann soviel mit dem Schnee anfangen, dieser freche Schneemann hat sich Papas Mütze ausgeliehen, sie steht i...*
* **Erklaere mir kurz etwas ueber Wilhelmine ich muss.** — *Wilhelmine, ich muss dir dringend die Fingernägel schneiden ganz dringend.*
* **Erklaere mir kurz etwas ueber Das weiß ich.** — *Das weiß ich alles, da habe ich ja auch schon alles aufgeschrieben.*
* **Erklaere mir kurz etwas ueber Und dann in.** — *Und dann in der Woche, oh, da kann ich auch mit dem Sebastian noch und mit dem Martin.*
* **Erklaere mir kurz etwas ueber Robert du musst.** — *Robert, du musst jetzt aufhören, das ist zu großer Stress für mich.*
* **Erklaere mir kurz etwas ueber Seid ihr so.** — *Seid ihr so, weil ihr müsst die Figur suchen, die nicht hineinpasst.*
* **Erklaere mir kurz etwas ueber Kleid das kann.** — *Kleid, das kann man zum kurzen Kleid machen, und dann das Jäckchen ausziehen, dann ist es so ein Kleid wie deine...*
* **Erklaere mir kurz etwas ueber Leo ist gar.** — *Leo, ist gar nicht so, das ist ein Sammler für Hundedreck, hier, hm.*
* **Erklaere mir kurz etwas ueber Oma ist gekommen.** — *Oma ist gekommen ne zu Pias Geburtstagsfeier und hat den Puppen mitgebracht hat den Puppenwagen geschenkt.*
* **Erklaere mir kurz etwas ueber Leo ist leer.** — *Leo, ist leer, du musst ihn den Rest aus deinem Töpfchen geben, in der Pfanne ist keine Sauce mehr.*
* **Erklaere mir kurz etwas ueber Leo die Knete.** — *Leo, die Knete nicht unten in ein Boden bitte mit der Knete spielen.*
* **Erklaere mir kurz etwas ueber Maxe möchte jetzt.** — *Maxe möchte jetzt mal en bißchen ich komm jetzt rein in 'n Kaufladen.*
* **Erklaere mir kurz etwas ueber Henny hat auch.** — *Henny hat auch einen Ringelpullover an und kurze, blaue Hosen genau wie Totte.*
* **Erklaere mir kurz etwas ueber Atlantis haben schon.** — *Atlantis haben schon viele gesucht, Leo, man weiß nicht so genau, wo die sind.*
* **Erklaere mir kurz etwas ueber Freiheit ist das.** — *Freiheit ist das, was man tut oder was man nicht tut ohne jemand anderen zu schaden.*
* **Erklaere mir kurz etwas ueber Blumenkohl mit Käse.** — *Blumenkohl mit Käse überbacken esse ich gern, Blumenkohlsuppe esse ich gern.*
* **Erklaere mir kurz etwas ueber Elefantenhose ist nicht.** — *Elefantenhose ist nicht da. doch 1. aber die ist glaube ich zu eng..*
* **Erklaere mir kurz etwas ueber Auto Monchen wir.** — *Auto Monchen, wir nehmen auch keine Sachen mit in Kinderladen weil die alle wegkommen.*
* **Erklaere mir kurz etwas ueber Leo nachher mache.** — *Leo, nachher mache ich es wieder falsch und du bist sauer auf mich, hm.*
* **Erklaere mir kurz etwas ueber Leo das das.** — *Leo, das das nächste Mal kommt hier wieder der Arbeitstisch hin zum Knete Machen, damit das klar ist, diese Saue...*
* **Erklaere mir kurz etwas ueber Wilhelmine gib mir.** — *Wilhelmine, gib mir die mal her, weißt die können leicht verloren gehen, die kleinen Ringe.*
* **Erklaere mir kurz etwas ueber Mama soll Mama.** — *Mama soll, Mama möchte die jetzt nicht ausschütten, das macht so einen Krach, wenn wir die ausschütten.*
* **Erklaere mir kurz etwas ueber Leo ich sage.** — *Leo, ich sage es dir ungern, aber du hast das System ein bisschen zerstört.*
* **Erklaere mir kurz etwas ueber Löwen waren auf.** — *Löwen waren auf alle Fälle in dem Zoo, in dem wer im Herbst waren.*
* **Erklaere mir kurz etwas ueber Simone in solchen.** — *Simone, in solchen Fällen muß man anfangen den Teller auszulecken.*
* **Erklaere mir kurz etwas ueber Mone und das.** — *Mone und das muß und das muß noch hier rein, das ist auch solche Kuchen.*
* **Erklaere mir kurz etwas ueber Und dann legen.** — *Und dann legen wir das einfach hier so und ich lege das so übereinander und dann suche ich mir das nachher aus.*
* **Erklaere mir kurz etwas ueber Christiane du sagtest.** — *Christiane, du sagtest vorhin, die eine Gruppe oder nur ein Teil oder so.*
* **Erklaere mir kurz etwas ueber Leo erstens habe.** — *Leo, erstens habe ich dir die mit Pu und Tiger heute schon vorgelesen.*
* **Erklaere mir kurz etwas ueber Dann ist da.** — *Dann ist da nichts mehr, es sti- also mich siehst du da nicht mehr.*
* **Erklaere mir kurz etwas ueber Immer weiter wenn.** — *Immer weiter, wenn du mit der einen Halt hältst, bis die nächste Zunge macht.*
* **Erklaere mir kurz etwas ueber Nicole Papa hat.** — *Nicole, Papa hat dir doch das Papier gegeben, damit du darauf malen sollst und nicht auf deinem Tischchen.*
* **Erklaere mir kurz etwas ueber Billi wird wahrscheinlich.** — *Billi wird wahrscheinlich schon wieder aus dem Mittagsschlaf bald erwachen.*
* **Erklaere mir kurz etwas ueber Wohnungen weiß ich.** — *Wohnungen weiß ich nicht, aber zumindest haben die da eine Kajüte oder so was.*
* **Erklaere mir kurz etwas ueber Pauline Pauline die.** — *Pauline Pauline, die Hühner sind zwar schön, aber du bist schöner.*
* **Erklaere mir kurz etwas ueber Leon will die.** — *Leon will die Medizin nicht nehmen, erst als Lotta auch von den Tropfen probiert, macht er den Mund auf.*
* **Erklaere mir kurz etwas ueber Mikros und den.** — *Mikros und den Batterien ist, aber irgendwie durchschaue ich das nie.*
* **Erklaere mir kurz etwas ueber Papa hat doch.** — *Papa hat doch immer geschimpft, dass die die ganzen Fliegen reingekommen sind, wenn bei schönem Wetter die Tür a...*
* **Erklaere mir kurz etwas ueber Leo vorallem die.** — *Leo, vor_allem, die wahren Qualitäten einer Praline sieht man ja sowieso nicht, Leo.*
* **Erklaere mir kurz etwas ueber Leo jedes kleine.** — *Leo, jedes kleine Taschentuch hilft Janosch seine Bude auf Mallorca finanzieren.*
* **Erklaere mir kurz etwas ueber Leo jetzt muss.** — *Leo, jetzt muss ich mal gucken, ob das überhaupt stimmt, wie ich das gerade hier lege.*
* **Erklaere mir kurz etwas ueber Leo dann kriegen.** — *Leo, dann kriegen wer hinterher die Knete nicht mehr auseinander, du.*
* **Erklaere mir kurz etwas ueber Simon ich hatte.** — *Simon, ich hatte das dahin gelegt, damit wir die Teile alle sehen.*
* **Erklaere mir kurz etwas ueber Pia und Papa.** — *Pia und Papa kommen auch gleich wieder, dann könnt ihr Kinder auch draußen spielen.*
* **Erklaere mir kurz etwas ueber Tisch drauf und.** — *Tisch drauf, und das findste jetzt toll, ich find das nicht toll, da kommst du gleich runter.*
* **Erklaere mir kurz etwas ueber Mäuslein wenn man.** — *Mäuslein, wenn man soviel Schokolade isst, dann isst man nachher beim Abendbrot nix mehr.*
* **Erklaere mir kurz etwas ueber Simon musst du.** — *Simon, musst du denn nochmal Hecke schneiden oder fahren wir noch eine Runde Trecker.*
* **Erklaere mir kurz etwas ueber Mama wir können.** — *Mama, wir können hier noch die Dusche machen und das ist das Nichtschwimmerbecken.*
* **Erklaere mir kurz etwas ueber Vorsicht Vorsicht Vorsicht.** — *Vorsicht Vorsicht Vorsicht Vorsicht, das kann nämlich, glaube ich, in das Auge gehen.*

---
## 3. Modell-Architektur & Training (`Falcon-H1` 4-Bit `FHQ4` + `VFPU`)
* **Quantisiertes 4-Bit-Sprachmodell (`model.fhq4`):** Kompakte `Falcon-H1`-Hybridarchitektur (Mamba + Attention), trainiert über `train_and_export_fhq4.py` auf deutschen Datensätzen (`psp_master_finetune.jsonl`, `psp_master_babylm_finetune.jsonl`, `psp_weltwissen_*.jsonl`).
* **PSP-`VFPU`-Hardware-Kernels (`falcon_q4_psp.c`):** 4-Bit-Tile-Matrixmultiplikation (`falcon_q4_tile4_m3/m4/m5`), Int8-Attention (`falcon_vfpu_attn_score`) und Mamba-State-Update laufen direkt in den `VFPU`-Registern (`M400–M730`) für maximale Geschwindigkeit im `32 MB RAM`.
* **Hybrid-Retrieval (`psp_knowledge.c`):** Umlaut-Normalisierung (`ä/ö/ü/ß` → `ae/oe/ue/ss`), Stoppwort-Filter und 5-Zeichen-Wortstamm-Suche (`stem`) verknüpfen die Wissensdatenbank mit dem Sprachmodell.

---
## 4. Was noch nicht so gut funktioniert (Bekannte Einschränkungen)
1. **Freie Textgenerierung bei unbekannten Themen (`Halluzinationen`):** Durch die extrem kompakte 4-Bit-Modellgröße (`32 MB RAM`-Limit der PSP-1000) kann das neuronale Netz bei Themen außerhalb von `wissen.bin` ungenaue oder abbrechende Sätze erzeugen.
2. **Stichwort- & Wortstamm-Suche statt echter Vektor-Embeddings:** Stark umschriebene Fragen ohne passende Schlüsselwörter treffen trotz Wortstamm-Abgleich nicht immer den idealen Eintrag.
3. **Begrenztes Kontextfenster (`KV-Cache`):** Lange Mehr-Runden-Dialoge werden wegen des knappen Arbeitsspeichers gekürzt.
4. **Mehrzeilige Mathematik & Programmcode:** Komplexe Gleichungen oder längerer Code sollten über den integrierten Taschenrechner (`psp_calc_ui.c`) statt über freie Textgenerierung gelöst werden.
5. **Sprachausgabe (`TTS`) bei englischen Abkürzungen:** Technische Einheiten (`MHz`, `mV`, `ADS-B`, `VFPU`) werden von der deutschen Sprachsynthese (`psp_tts.c`) noch rein deutsch ausgesprochen.
