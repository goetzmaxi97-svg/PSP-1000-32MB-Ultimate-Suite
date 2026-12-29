import json, os, re, struct

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V19_JSONL = os.path.join(TRAIN_DIR, "psp_spezial_v19_deepdive.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS

QA_V19 = [
    ("Wie funktioniert Load Line Calibration LLC im PC BIOS?", "Load-Line-Calibration gleicht den natuerlichen Spannungsabfall Vdroop des Prozessors unter voller Rechenlast aus, sodass die Kernspannung stabil bleibt."),
    ("Was bedeutet AVX Offset beim Uebertakten einer CPU?", "Ein AVX-Offset senkt den Prozessortakt bei rechenintensiven Vektorbefehlen um einen festen Faktor ab, um Ueberhitzung und Spannungsspitzen zu vermeiden."),
    ("Wozu dient Resizable BAR oder Smart Access Memory im BIOS?", "Resizable BAR erlaubt es dem Prozessor auf den gesamten Grafikspeicher der Grafikkarte gleichzeitig zuzugreifen statt nur in kleinen zweihundertsechsundfuenfzig Megabyte Haeppchen."),
    ("Was ist der Unterschied zwischen CSM Legacy Boot und reinem UEFI Boot?", "Reines UEFI startet moderne Betriebssysteme schneller ueber GPT-Partitionen und unterstuetzt Funktionen wie Secure Boot und Resizable BAR, waehrend CSM alte MBR-Systeme emuliert."),
    ("Wie rettet man ein Mainboard nach einem fehlgeschlagenen BIOS Update?", "Mit BIOS-Flashback per USB-Stick ohne eingebaute CPU oder durch direktes Beschreiben des achtbeinigen SPI-Flash-Chips mit einem CH341A-Programmer laesst sich das BIOS wiederherstellen."),
    ("Was bewirkt das Entsperren versteckter BIOS Menues mit AMIBCP oder UEFITool?", "Mit Werkzeugen wie UEFITool und AMIBCP lassen sich ausgeblendete Spannungs-, Luefter-, PCIe-Bifurcation- und Speichertiming-Optionen im UEFI-Abbild freischalten."),
    ("Wie funktioniert PCIe Bifurcation auf einem Mainboard?", "PCIe-Bifurcation teilt einen sechzehnfach-Steckplatz elektrisch in mehrere kleinere Kanaele wie acht mal acht oder vier mal vier mal vier mal vier fuer mehrere NVMe-SSDs auf."),
    ("Was ist der Unterschied zwischen TLC und QLC NAND Flash in SSDs?", "TLC speichert drei Bit pro Speicherzelle und bietet hohe Schreibgeschwindigkeit und Lebensdauer, waehrend QLC vier Bit pro Zelle speichert und bei vollem Cache langsamer schreibt."),
    ("Wie funktioniert die Kuehlung in einer Heatpipe?", "In einer geschlossenen Kupferroehre verdampft eine kleine Fluessigkeitsmenge an der heissen CPU, stroemt zum kuehlen Ende, kondensiert dort und fliesst per Kapillarwirkung zurueck."),
    ("Was bedeutet PWM Steuerung bei Gehaeuse- und CPU-Lueftern?", "Vierpolige PWM-Luefter erhalten dauerhaft zwoelf Volt und regeln ihre Drehzahl verlustfrei ueber ein hochfrequentes Steuersignal auf der vierten Leitung."),
    ("Was ist der Unterschied zwischen Mutex und Semaphor beim Multithreading?", "Ein Mutex schuetzt eine gemeinsame Ressource exklusiv fuer genau einen Thread, waehrend ein Semaphor eine begrenzte Anzahl gleichzeitiger Zugriffe erlaubt."),
    ("Wie verhindert man Race Conditions bei paralleler Programmierung?", "Durch atomare Operationen, Sperren wie Mutexes oder sperrfreie Ringpuffer stellt man sicher, dass zwei Threads niemals gleichzeitig ungeschuetzt dieselben Daten aendern."),
    ("Wozu dient das Schluesselwort volatile in C und C++?", "Volatile weist den Compiler an, eine Variable bei jedem Zugriff direkt aus dem Speicher oder Hardware-Register zu lesen statt sie in einem Prozessorregister zwischenzuspeichern."),
    ("Was ist ein Buffer Overflow und warum ist er sicherheitskritisch?", "Ein Pufferueberlauf entsteht, wenn mehr Daten in ein Array geschrieben werden als Speicherplatz reserviert wurde, wodurch benachbarte Variablen oder Ruecksprungadressen ueberschrieben werden."),
    ("Wie funktioniert ein Disassembler oder Debugger wie GDB bei der Fehlersuche?", "Ein Debugger haelt ein laufendes Programm an Haltepunkten an, zeigt Prozessorregister, Aufrufstapel und Speicherinhalte an und verfolgt Abstuerze bis zur exakten Codezeile."),
    ("Was bedeutet O2 oder O3 Optimierung beim Kompilieren mit GCC?", "Hoehere Optimierungsstufen wie O2 und O3 weisen den Compiler an, Schleifen abzurollen, Funktionen einzubetten und Register optimal auszunutzen, damit der Maschinencode schneller laeuft."),
    ("Worin unterscheiden sich Git Merge und Git Rebase?", "Git Merge fuehrt zwei Entwicklungszweige mit einem eigenen Zusammenfuehrungs-Commit zusammen, waehrend Git Rebase eigene Commits sauber auf den neuesten Stand eines Zweigs umschreibt."),
    ("Was macht ein Bootloader beim Einschalten eines Computers oder Smartphones?", "Der Bootloader initialisiert grundlegende Hardware wie Arbeitsspeicher und Speichercontroller, prueft Signaturen und laedt anschliessend den Betriebssystem-Kernel in den RAM."),
    ("Wie funktioniert virtueller Speicher und Paging im Betriebssystem?", "Die Memory Management Unit uebersetzt virtuelle Programm-Adressen ueber Seitentabellen in echte physische RAM-Adressen und trennt so verschiedene Prozesse sicher voneinander."),
    ("Was ist der Unterschied zwischen einem Prozess und einem Thread?", "Ein Prozess besitzt einen eigenen abgeschotteten Adressraum, waehrend mehrere Threads innerhalb desselben Prozesses gemeinsam auf denselben Speicher zugreifen."),
]

QA_V19 += [
    ("Wie loest man verklebte Smartphone Akkus ohne Beschädigung?", "Man traeuft einige Tropfen hochprozentiges Isopropanol unter den Akkurand, wartet zwei Minuten bis sich der Klebestreifen loest und hebt den Akku behutsam mit einem Kunststoffhebel an."),
    ("Was ist Microsoldering bei der Smartphone Hauptplatinen Reparatur?", "Unter dem Stereomikroskop werden winzige SMD-Kondensatoren, Lade-ICs oder abgerissene FPC-Steckverbinder mit Heissluft und feiner Loetspitze auf der Platine ersetzt."),
    ("Wozu dient ein USB Strom- und Spannungs-Tester bei der Smartphone Diagnose?", "Ein USB-Leistungsmesser zeigt sofort an, ob das Smartphone mit fuenf Volt, neun Volt Power-Delivery oder gar keinem Ladestrom startet, was auf defekte Ladebuchsen oder Ladechips hinweist."),
    ("Was passiert beim Bootloop eines Android Smartphones nach einem Mod?", "Wenn ein fehlerhaftes Magisk-Modul oder ein unpassender Kernel den Systemstart blockiert, startet man in das Custom Recovery oder den abgesicherten Modus und deaktiviert das Modul."),
    ("Was sind A/B Seamless System Partitionen bei modernen Android Geraeten?", "Geraete mit A/B-Partitionen besitzen zwei vollstaendige System-Slots, sodass Updates im Hintergrund auf den inaktiven Slot installiert werden und bei Fehlern automatisch zurueckgerollt werden."),
    ("Wie extrahiert man die boot img Datei aus einer Android Firmware payload bin?", "Mit Werkzeugen wie payload-dumper-go entpackt man die Datei payload Punkt bin einer OTA-Firmware, um das originale Boot-Image fuer Magisk oder KernelSU zu gewinnen."),
    ("Was ist der Unterschied zwischen Permissive und Enforcing bei Android SELinux?", "Im Modus Enforcing blockiert SELinux strikt jeden nicht erlaubten Zugriff zwischen Apps und Systemdiensten, waehrend Permissive Verstoesse nur protokolliert."),
    ("Wozu dient fastboot flash boot und fastboot boot bei Android Modding?", "Mit fastboot boot testet man ein Kernel- oder Recovery-Abbild einmalig im Arbeitsspeicher ohne es dauerhaft zu schreiben, waehrend fastboot flash die Partition dauerhaft beschreibt."),
    ("Was macht ein Device Tree Overlay DTBO bei Android Custom Kernels?", "Das Device Tree Blob Overlay speichert herstellerspezifische Anpassungen fuer Display, Kamerasensoren und Touchcontroller getrennt vom eigentlichen Linux-Kernel."),
    ("Warum muss man nach dem Entsperren des Bootloaders oft einen Factory Reset durchfuehren?", "Aus Sicherheitsgruenden loescht Android beim Entsperren des Bootloaders die verschluesselte Benutzerpartition userdata, damit niemand unbefugt auf persoenliche Daten zugreifen kann."),
    ("Wie funktioniert ein VOR Drehfunkfeuer in der Luftfahrt?", "Ein VOR-Funkfeuer sendet auf einhundertacht bis einhundertachtzehn Megahertz ein ungerichtetes Bezugssignal und ein umlaufendes Richtungssignal aus, woraus der Bordempfaenger den genauen Kurswinkel berechnet."),
    ("Was misst das DME Entfernungsmessgeraet im Cockpit?", "Das Distance Measuring Equipment misst die Laufzeit von Funkimpulsen zur Bodenstation und zeigt dem Piloten die genaue Schraegentfernung in nautischen Meilen an."),
    ("Was bedeutet CAT III beim Instrumentenlandesystem ILS?", "Kategorie drei erlaubt zertifizierten Flugzeugen und Besatzungen vollautomatische Landungen selbst bei dichtem Nebel und nahezu null Metern Sichtweite auf der Landebahn."),
    ("Warum starten und landen Flugzeuge moeglichst immer gegen den Wind?", "Gegenwind erhoeht die Anstroemgeschwindigkeit an den Tragflaechen bei geringerer Geschwindigkeit ueber Grund, wodurch Start- und Landestrecke deutlich kuerzer werden."),
    ("Was sind Wirbelschleppen Wake Turbulence hinter grossen Verkehrsflugzeugen?", "An den Fluegelspitzen schwerer Flugzeuge entstehen kraeftige gegenlaeufige Luftwirbel, weshalb Fluglotsen hinter Grossraumflugzeugen groessere zeitliche und raeumliche Staffelungsabstaende einhalten."),
    ("Wie funktioniert die Kommunikation zwischen Piloten und Fluglotsen ueber CPDLC?", "Controller Pilot Data Link Communications uebertraegt Routinefreigaben fuer Hoehe, Kurs und Funkfrequenzen als digitale Textnachrichten direkt auf das Cockpit-Display und entlastet den Sprechfunk."),
    ("Was bedeuten die Lichter der PAPI Gleitwinkelbefeuerung neben der Landebahn?", "Vier Lichtkaesten zeigen dem Piloten den Sinkwinkel an: Zwei weisse und zwei rote Lichter bedeuten exakt auf dem richtigen Gleitpfad, vier weisse zu hoch und vier rote zu tief."),
    ("Welche Aufgabe hat die Blackbox Flight Data Recorder und Cockpit Voice Recorder?", "Der Flugdatenschreiber zeichnet hunderte Flugparameter wie Hoehe, Geschwindigkeit und Ruderstellungen auf, waehrend der Stimmenrekorder Funkverkehr und Cockpitgespraeche der letzten Stunden speichert."),
    ("Was bedeutet ETOPS bei zweistrahligen Langstreckenflugzeugen?", "ETOPS legt fest, wie viele Flugminuten ein zweistrahliges Verkehrsflugzeug im Falle eines Triebwerksausfalls mit nur einem laufenden Triebwerk bis zum naechsten Ausweichflughafen fliegen darf."),
    ("Wie navigiert ein Flugzeug mit dem Traegheitsnavigationssystem IRS ohne GPS?", "Hochpraezise Laserkreisel und Beschleunigungssensoren messen jede Drehung und Geschwindigkeitsaenderung kontinuierlich ab der Startposition ganz ohne aeussere Funksignale."),
]

# Zusaetzliche systematische Fach-Kombinationen (Flughafen-Codes, Squawk-Codes, Linux/Android-Befehle, PC-Ports)
AIRPORTS = [
    ("MUC", "Muenchen Franz Josef Strauss", "zwei parallelen vier Kilometer langen Startbahnen 08L/26R und 08R/26L"),
    ("FRA", "Frankfurt am Main", "vier Start- und Landebahnen und dem groessten Luftfrachtdrehkreuz Deutschlands"),
    ("SZG", "Salzburg W. A. Mozart", "der alpinen Lage nahe der bayerischen Grenze und anspruchsvollen Anflugverfahren"),
    ("VIE", "Wien Schwechat", "zwei gekreuzten Pisten und der Funktion als wichtiges Drehkreuz nach Osteuropa"),
    ("ZRH", "Zuerich Kloten", "drei Startbahnen und der hohen Lage im Schweizer Mittelland"),
    ("INN", "Innsbruck Kranebitten", "einer der anspruchsvollsten Tal-Anfluege Europas mitten in den Tiroler Alpen"),
]
for code, aname, ainfo in AIRPORTS:
    QA_V19.append((f"Wofuer steht der Flughafen Code {code}?", f"Der IATA-Flughafencode {code} steht fuer den Flughafen {aname}, bekannt fuer {ainfo}."))

COMMANDS = [
    ("adb devices", "listet alle per USB oder WLAN verbundenen Android-Geraete mit Seriennummer und Verbindungsstatus auf"),
    ("adb logcat", "zeigt den laufenden System- und App-Diagnose-Log des Android-Kernels und der Dienste in Echtzeit an"),
    ("fastboot oem unlock", "entsperrt auf unterstuetzten Android-Geraeten den Bootloader fuer Custom Recoveries und eigene ROMs"),
    ("git status", "zeigt geaenderte, neu angelegte und fuer den naechsten Commit vorgemerkte Dateien im Repository an"),
    ("make clean", "loescht alle zuvor kompilierten Objektdateien und Binaerdateien fuer einen sauberen Neuaufbau"),
]
for cmd, cdesc in COMMANDS:
    QA_V19.append((f"Was bewirkt der Befehl {cmd}?", f"Der Befehl {cmd} {cdesc}."))

SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen ohne zu raten."
with open(V19_JSONL, "w", encoding="utf-8") as f:
    for q, a in QA_V19:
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
    "psp_spezial_v19_deepdive.jsonl", "psp_spezial_v18_tech_aviation.jsonl", "psp_spezial_v17_grand.jsonl",
    "psp_praxis_v16.jsonl", "psp_dialog_v15.jsonl", "psp_troubleshoot_v14.jsonl",
    "psp_kurzfragen_v13.jsonl", "psp_spezial_v11_de.jsonl", "psp_spezial_v10_mega.jsonl",
    "psp_spezial_v9_de.jsonl", "psp_spezial_v8_de.jsonl", "psp_spezial_v7_de.jsonl",
    "psp_spezial_v6_de.jsonl", "psp_spezial_v5_de.jsonl", "psp_spezial_v4_de.jsonl",
    "psp_spezial_v3_de.jsonl", "psp_spezial_v2_de.jsonl", "psp_spezial_v12_ultra.jsonl",
    "psp_spezial_training_de.jsonl", "psp_weltwissen_16_module.jsonl", "psp_weltwissen_105_qa.jsonl"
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
print(f"Deep-Dive Wissensbank v19 fertig: {len(merged)} gepruefte Eintraege in wissen.bin gespeichert!")
