import json
from pathlib import Path

p = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")

WORLD_BASICS = [
    ("Wie hoch ist der Eiffelturm in Paris?", "Der Eiffelturm in Paris ist inklusive Antennenspitze 330 Meter hoch und wurde 1889 zur Weltausstellung errichtet."),
    ("Wer malte die Mona Lisa?", "Die Mona Lisa wurde Anfang des 16. Jahrhunderts vom italienischen Universalgelehrten Leonardo da Vinci gemalt und haengt im Louvre in Paris."),
    ("Wie viele Knochen hat ein erwachsener Mensch?", "Das Skelett eines erwachsenen Menschen besteht aus rund 206 einzelnen Knochen."),
    ("Wie viele Zaehne hat ein erwachsener Mensch?", "Ein vollstaendiges Gebiss eines erwachsenen Menschen umfasst inklusive der vier Weisheitszaehne 32 Zaehne."),
    ("Wie weit ist der Mond von der Erde entfernt?", "Die durchschnittliche Entfernung zwischen Erde und Mond betraegt rund 384.400 Kilometer."),
    ("Wie weit ist die Sonne von der Erde entfernt?", "Die mittlere Entfernung zwischen Erde und Sonne betraegt rund 149,6 Millionen Kilometer (eine Astronomische Einheit)."),
    ("Welcher ist der laengste Fluss der Erde?", "Der Nil in Afrika (ca. 6.650 km) und der Amazonas in Suedamerika (ca. 6.400–6.992 km) gelten als die laengsten Fluesse der Erde."),
    ("Welcher ist der hoechste Berg der Erde?", "Der Mount Everest im Himalaya ist mit 8.848,86 Metern ueber dem Meeresspiegel der hoechste Berg der Erde."),
    ("Welcher ist der hoechste Berg Deutschlands?", "Die Zugspitze im Wettersteingebirge in Bayern ist mit 2.962 Metern der hoechste Berg Deutschlands."),
    ("Wie viele Bundeslaender hat Deutschland?", "Die Bundesrepublik Deutschland besteht aus 16 Bundeslaendern, von denen Bayern flaechenmaessig das groesste ist."),
    ("Wer erfand den Buchdruck mit beweglichen Lettern?", "Johannes Gutenberg erfand um 1450 in Mainz den modernen Buchdruck mit beweglichen Metalllettern und der Druckerpresse."),
    ("Wer entwickelte die Relativitaetstheorie?", "Albert Einstein veroeffentlichte 1905 die Spezielle und 1915 die Allgemeine Relativitaetstheorie (E = m * c^2).")
]

ex = p.read_text(encoding="utf-8") if p.exists() else ""
add = 0
with open(p, "a", encoding="utf-8") as f:
    for q, a in WORLD_BASICS:
        if q not in ex:
            f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")
            add += 1
print(f"Weltwissen-Klassiker ergaenzt: +{add} Eintraege!")
