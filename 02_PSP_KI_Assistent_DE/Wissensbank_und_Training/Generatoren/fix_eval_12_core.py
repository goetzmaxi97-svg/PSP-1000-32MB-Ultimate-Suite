import json
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")

CORE_12 = [
    ("Wie laeuft der 3DMark Benchmark auf meiner PSP 1001?",
     "Der PSP-3DMark-Benchmark testet die 333-MHz-CPU, die VFPU-Vektoreinheit und die 3D-Hardware-GPU mit Echtzeit-Szenen und berechnet am Ende einen reproduzierbaren Gesamtscore."),
    ("Was macht der 20 Loop Stresstest?",
     "Der 20-Loop-Stresstest wiederholt die 3D-Benchmark-Szenen zwanzigmal hintereinander, um Stabilitaet, Temperaturverhalten und Akkulaufzeit der PSP-1001 unter Dauerlast zu pruefen."),
    ("Wie oeffne ich den 3D Viewer im Benchmark?",
     "Den interaktiven 3D-Viewer oeffnest du direkt im Hauptmenue des 3DMark-Benchmarks ueber den Menuepunkt 3D-Viewer und steuerst die Kamera mit Analogstick und Schultertasten."),
    ("Wo liegt Haiming am Inn genau?",
     "Haiming liegt in Oberbayern im Landkreis Altoetting direkt am Zusammenfluss von Inn und Salzach nahe Burghausen auf 48,21 Grad Nord und 12,89 Grad Ost."),
    ("Welche zwei Fluesse treffen sich bei Haiming?",
     "Bei Haiming in Oberbayern muendet die aus Salzburg kommende Salzach in den Inn (Inn-Salzach-Zusammenfluss)."),
    ("Wie lang ist die Burg in Burghausen?",
     "Die Burg zu Burghausen ist mit 1.051 Metern Laenge die laengste Burganlage der Welt und liegt hoch ueber der Salzach nahe Haiming."),
    ("Wie hoch ist die maximale CPU Taktfrequenz der PSP?",
     "Die maximale CPU-Taktfrequenz der Sony PSP betraegt 333 MHz (und 166 MHz Systembus-Takt) fuer volle Leistung bei Benchmarks und lokaler KI."),
    ("Wie berechne ich den elektrischen Widerstand R?",
     "Nach dem Ohmschen Gesetz berechnet man den elektrischen Widerstand R in Ohm als Spannung U in Volt geteilt durch Stromstaerke I in Ampere (R = U / I)."),
    ("Auf welcher Frequenz senden Flugzeuge ADS B?",
     "Flugzeuge senden ihre ADS-B- und Mode-S-Transponderdaten weltweit auf der Frequenz 1.090 MHz (1090 MHz) aus."),
    ("Wofuer nutzt man DratiniFS exFAT?",
     "DratiniFS exFAT ist ein speziell optimierter exFAT-Treiber fuer die PSP, mit dem grosse SDXC-Speicherkarten (64 GB, 128 GB und groesser) stabil genutzt werden koennen."),
    ("Wie speichere ich dir eigenes Wissen?",
     "Eigenes Wissen speicherst du direkt im Chat mit dem Befehl merke: Deine Frage = Deine Antwort — es wird sofort dauerhaft in user_wissen.txt abgelegt."),
    ("Wie macht man ein Bildschirmfoto mit dem Plugin?",
     "Ein Bildschirmfoto (Screenshot) erstellst du jederzeit mit dem Screenshot-Plugin durch Druecken der NOTE-Taste (oder der konfigurierten Tastenkombination) als BMP/PNG auf ms0:/PICTURE/.")
]

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in CORE_12:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Kern-Fakten verankert: +{add} Eintraege!")
