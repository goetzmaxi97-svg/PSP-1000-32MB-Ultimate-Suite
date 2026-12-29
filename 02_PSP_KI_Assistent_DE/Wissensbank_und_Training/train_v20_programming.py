import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V20_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_v20_programming.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

CODE_QA = [
    ("Wie kann ich mir von dir ein Skript oder Programmcode schreiben lassen?", "Schreibe einfach schreibe python script, schreibe psp c programm, schreibe bash script, schreibe html webseite oder schreibe makefile. Ich zeige dir den Code sofort an und speichere ihn automatisch im Ordner ms0:/CODE auf deiner Speicherkarte."),
    ("Was ist ein Zeiger Pointer in der Programmiersprache C?", "Ein Zeiger ist eine Variable, die nicht einen direkten Zahlenwert, sondern die Speicheradresse einer anderen Variable im Arbeitsspeicher speichert."),
    ("Worin unterscheiden sich struct und union in C?", "In einer Struktur belegt jedes Mitglied eigenen Speicherplatz hintereinander, waehrend sich in einer Union alle Mitglieder denselben Speicherbereich teilen."),
    ("Was macht der Preprozessor mit include und define in C?", "Vor dem eigentlichen Kompilieren fuegt der Preprozessor Headerdateien mit include ein und ersetzt Textersatz-Makros mit define im gesamten Quellcode."),
    ("Was ist der Unterschied zwischen malloc und calloc in C?", "malloc reserviert einen uninitialisierten Speicherblock auf dem Heap, waehrend calloc den reservierten Speicher gleichzeitig komplett mit Nullen ueberschreibt."),
    ("Warum verwendet man Header Dateien mit der Endung Punkt h in C und C++?", "Headerdateien enthalten Funktionsdeklarationen, Strukturen und Konstanten, damit mehrere Quelldateien dieselben Schnittstellen sauber gemeinsam nutzen koennen."),
    ("Was ist RAII in modernem C++?", "Resource Acquisition Is Initialization bindet Speicher, Dateien oder Sperren an die Lebensdauer eines Objekts, sodass der Destruktor beim Verlassen des Blocks alles automatisch freigibt."),
    ("Worin unterscheiden sich Python Listen und Tupel?", "Listen in eckigen Klammern lassen sich nachtraeglich veraendern, erweitern und sortieren, waehrend Tupel in runden Klammern unveraenderlich und dadurch speichersparender sind."),
    ("Wie funktioniert eine List Comprehension in Python?", "Eine List Comprehension erzeugt eine neue Liste kompakt in einer einzigen lesbaren Zeile aus einer Schleife und optionalen Filterbedingungen."),
    ("Was bewirkt async und await in Python und JavaScript?", "Mit async und await laufen langsame Ein- und Ausgabeaufgaben wie Netzwerkanfragen oder Audio-Synthese parallel ab, ohne den Hauptprogrammfluss zu blockieren."),
    ("Was macht das Ownership Prinzip in der Programmiersprache Rust?", "In Rust hat jeder Speicherwert genau einen Besitzer und wird beim Verlassen des Gueltigkeitsbereichs automatisch freigegeben, was Speicherlecks und Zeigerfehler bereits beim Kompilieren verhindert."),
    ("Wie funktioniert MIPS Assembler auf dem Prozessor der Sony PSP?", "Der MIPS-R4000-Prozessor nutzt zweiunddreissig Register wie dollar v0 fuer Rueckgabewerte und dollar a0 bis a3 fuer Funktionsargumente und verarbeitet feste zweiunddreissig Bit lange Maschinenbefehle."),
    ("Was macht der Befehl syscall in MIPS Assembler?", "Der Befehl syscall unterbricht den normalen Programmablauf gezielt und uebergibt die Steuerung anhand der Funktionsnummer im Register dollar v0 an den Betriebssystemkernel."),
    ("Worin unterscheiden sich grep, sed und awk unter Linux und Bash?", "grep sucht gezielt nach Textmustern in Dateien, sed ersetzt oder loescht Textzeilen im Datenstrom und awk verarbeitet spaltenweise strukturierte Textdaten."),
    ("Was bewirkt eine Pipe mit dem senkrechten Strich in der Linux Shell?", "Eine Pipe leitet die Standardausgabe eines Befehls direkt als Eingabe an den naechsten Befehl weiter, sodass sich komplexe Datenfilter verkettet aufbauen lassen."),
    ("Was bedeutet chmod plus x bei einem Shell oder Python Skript?", "Mit chmod plus x setzt man das Ausfuehrungsrecht in den Dateirechten von Linux, damit ein Skript direkt ueber seine Shebang-Zeile gestartet werden kann."),
    ("Worin unterscheiden sich SQL Datenbanken und NoSQL Datenbanken?", "SQL-Datenbanken speichern Daten in festen Tabellen mit Beziehungen und garantieren strenge Konsistenz, waehrend NoSQL-Systeme flexible Dokumente oder Schluessel-Wert-Paare skalieren."),
    ("Was ist JSON und warum wird es in Programmen so oft genutzt?", "JavaScript Object Notation ist ein leicht lesbares Textformat aus Schluessel-Wert-Paaren und Listen fuer Konfigurationsdateien, Trainingsdaten und den Datenaustausch zwischen Programmen."),
    ("Was bedeutet Rekursion beim Programmieren?", "Bei einer rekursiven Funktion ruft sich die Funktion mit einem verkleinerten Teilproblem selbst wieder auf, bis eine klare Abbruchbedingung erreicht ist."),
    ("Was ist der Unterschied zwischen O(1), O(log n) und O(n) Laufzeitkomplexitaet?", "O von eins benoetigt immer konstante Zeit unabhaengig von der Datenmenge, O von log n halbiert den Suchraum bei jedem Schritt wie bei der binaeren Suche und O von n waechst linear mit der Anzahl der Elemente."),
    ("Wie funktioniert die binaere Suche in einer sortierten Liste?", "Die binaere Suche vergleicht das gesuchte Element mit dem mittleren Eintrag, verwirft sofort die falsche Haelfte und findet unter einer Million Eintraegen in hoechstens zwanzig Schritten den Treffer."),
    ("Was ist ein Hash Wert bzw eine Hash Tabelle?", "Eine Hash-Funktion wandelt einen Schluessel wie ein Wort in einen Zahlenindex um, wodurch Nachschlagen in einer Hash-Tabelle nahezu sofort in konstanter Zeit gelingt."),
    ("Wofuer steht REST API bei Webdiensten?", "Eine REST-Schnittstelle nutzt Standard-HTTP-Methoden wie GET zum Lesen, POST zum Erstellen, PUT zum Aktualisieren und DELETE zum Loeschen strukturierter Daten."),
    ("Was ist der Unterschied zwischen UTF-8 und ASCII Zeichenkodierung?", "ASCII kodiert einhundertachtundzwanzig englische Zeichen in sieben Bit, waehrend UTF-8 vollstaendig abwaertskompatibel zu ASCII ist und zusaetzlich alle Umlaute und internationalen Schriften abbildet."),
    ("Warum sind Unit Tests beim Entwickeln von Software so wertvoll?", "Automatisierte Einzeltests pruefen jede Funktion isoliert auf korrekte Ergebnisse und Grenzfaelle, sodass Fehler nach Code-Aenderungen sofort auffallen."),
]

SYS = "Du bist ein praeziser deutscher Offline-Programmier- und Technik-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen."
with open(V20_JSONL, "w", encoding="utf-8") as f:
    for q, a in CODE_QA:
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
    "psp_spezial_v20_programming.jsonl", "psp_spezial_v19_deepdive.jsonl", "psp_spezial_v18_tech_aviation.jsonl",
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
print(f"Programmier- & Code-Wissensbank v20 fertig: {len(merged)} gepruefte Eintraege!")
