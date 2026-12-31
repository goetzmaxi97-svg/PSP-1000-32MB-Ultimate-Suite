import asyncio, os, re, struct, subprocess, time
from collections import Counter
from pathlib import Path

t0 = time.time()
WDB_PATH = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
TTS_DIR = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE")
TTS_DIR.mkdir(parents=True, exist_ok=True)

# 1. Gesamte wissen.bin analysieren und Top-7.000 Woerter nach Haeufigkeit ermitteln
freq = Counter()
with open(WDB_PATH, "rb") as f:
    assert f.read(4) == b"WDB1"
    cnt = struct.unpack("<I", f.read(4))[0]
    idx = [struct.unpack("<IHH", f.read(8)) for _ in range(cnt)]
    for off, ql, al in idx:
        f.seek(off)
        txt = f.read(ql + al).decode("utf-8", errors="ignore").lower()
        for w in re.findall(r"[a-z]+", txt):
            if 2 <= len(w) <= 24:
                freq[w] += 1

# 2. Umlaut-Rekonstruktion fuer natuerliche deutsche Edge-TTS-Aussprache (ae/oe/ue -> ä/ö/ü)
NO_UMLAUT = {
    "abenteuer", "aktuell", "aktuelle", "aktuellen", "aktueller", "aktuelles", "aerodynamik",
    "aerosol", "bakterien", "baustein", "bausteine", "bedeutet", "bereich", "bereiche",
    "bereichen", "betrieb", "beziehung", "beziehungsweise", "blau", "blaue", "blauen",
    "dauer", "dauerhaft", "dauerhafte", "dauerhaften", "dreieck", "eigentlich", "einheit",
    "einheiten", "einstellung", "einstellungen", "elektronisch", "elektronische", "energie",
    "ereignis", "ereignisse", "erfahrung", "feuer", "feuerwehr", "frequenz", "frequenzen",
    "freund", "gleichzeitig", "heute", "heutigen", "industrie", "kategorie", "kategorien",
    "konfiguration", "leuchtet", "linie", "linien", "material", "materie", "medium",
    "medien", "michael", "neue", "neuen", "neuer", "neues", "neutral", "oberflaeche",
    "orientierung", "periode", "pneumatik", "poesie", "projekt", "projekte", "prozess",
    "quelle", "quellen", "radioaktiv", "reaktion", "realitaet", "region", "regionen",
    "reihe", "reihen", "sauerstoff", "schleife", "schleifen", "schwierig", "serie",
    "serien", "sicherheit", "speicher", "speichern", "spiel", "spiele", "spielen",
    "steuer", "steuerung", "steuern", "stromkreis", "studie", "studien", "system",
    "teil", "teile", "teilen", "teilweise", "temperatur", "theorie", "tief", "tiefe",
    "tiefen", "treibstoff", "ueber", "ueberall", "uebertragung", "umgebung", "variabel",
    "variable", "variablen", "verbindung", "verbindungen", "verfahren", "vergleich",
    "verkehr", "vermeidet", "verschieden", "verschiedene", "verschiedenen", "verteilung",
    "video", "videos", "viel", "viele", "vielen", "vier", "viertel", "voraussetzung",
    "wahrscheinlich", "wasserstoff", "weiter", "weitere", "weiteren", "werkzeug",
    "wieder", "wiederum", "ziel", "ziele", "zielen", "zugriff", "zusammen", "zwei", "zweite"
}

def to_natural_german(w: str) -> str:
    if w in NO_UMLAUT:
        return w
    s = w
    # Haeufige deutsche Wortstaemme und Endungen sauber auf Umlaute setzen
    s = re.sub(r"fuer", "für", s)
    s = re.sub(r"ueber", "über", s)
    s = re.sub(r"hoehe", "höhe", s)
    s = re.sub(r"hoeher", "höher", s)
    s = re.sub(r"koennen", "können", s)
    s = re.sub(r"koennte", "könnte", s)
    s = re.sub(r"muessen", "müssen", s)
    s = re.sub(r"muesste", "müsste", s)
    s = re.sub(r"fuer", "für", s)
    s = re.sub(r"groesse", "größe", s)
    s = re.sub(r"groesser", "größer", s)
    s = re.sub(r"groesste", "größte", s)
    s = re.sub(r"waere", "wäre", s)
    s = re.sub(r"waehrend", "während", s)
    s = re.sub(r"waerme", "wärme", s)
    s = re.sub(r"geraet", "gerät", s)
    s = re.sub(r"laeuft", "läuft", s)
    s = re.sub(r"laenge", "länge", s)
    s = re.sub(r"staerke", "stärke", s)
    s = re.sub(r"flaeche", "fläche", s)
    s = re.sub(r"schuetzt", "schützt", s)
    s = re.sub(r"prueft", "prüft", s)
    s = re.sub(r"pruefung", "prüfung", s)
    s = re.sub(r"stoerung", "störung", s)
    s = re.sub(r"lueftung", "lüftung", s)
    s = re.sub(r"kuehlung", "kühlung", s)
    s = re.sub(r"unterkuehlung", "unterkühlung", s)
    s = re.sub(r"militaer", "militär", s)
    s = re.sub(r"muenchen", "münchen", s)
    s = re.sub(r"oesterreich", "österreich", s)
    s = re.sub(r"zuerich", "zürich", s)
    s = re.sub(r"nuernberg", "nürnberg", s)
    s = re.sub(r"koeln", "köln", s)
    s = re.sub(r"duesseldorf", "düsseldorf", s)
    s = re.sub(r"altoetting", "altötting", s)
    s = re.sub(r"muehldorf", "mühldorf", s)
    s = re.sub(r"koenigssee", "königssee", s)
    s = re.sub(r"grossglockner", "großglockner", s)
    s = re.sub(r"foehn", "föhn", s)
    s = re.sub(r"verschluesselung", "verschlüsselung", s)
    s = re.sub(r"schluessel", "schlüssel", s)
    return s

CONRAD_ALERT_WORDS = {
    "achtung", "alarm", "warnung", "notfall", "luftnotfall", "squawk", "transponder",
    "flug", "fluglotse", "fluglotsen", "flugflaeche", "kollisionswarnung", "staffelung",
    "sinkflug", "steigflug", "militaer", "bundeswehr", "eurofighter", "hubschrauber",
    "blackout", "stromausfall", "hochwasser", "gewitter", "blitzschutz", "gasgeruch",
    "notruf", "feuerwehr", "co", "kohlenmonoxid", "unterkuehlung", "herzinfarkt",
    "schlaganfall", "copilot", "system", "bereit", "aktiv", "logbuch", "aufzeichnung"
}

top_7000 = [w for w, _ in freq.most_common(7000)]
todo = list()
for w in top_7000:
    out_wav = TTS_DIR / f"{w}.wav"
    if not out_wav.exists():
        voice = "de-DE-ConradNeural" if w in CONRAD_ALERT_WORDS else "de-DE-KatjaNeural"
        spoken = to_natural_german(w)
        todo.append((w, spoken, voice, out_wav))

print(f"Starte Studio-HD-Aufbau: {len(todo)} Clips (44.100 Hz / 16-Bit PCM, 192 kbps Studio-Master, Trimming + Lautheitsabgleich) ...")

async def build_all():
    import edge_tts
    sem = asyncio.Semaphore(14)
    done = 0

    async def synth_one(raw_word, spoken_word, voice, out_wav):
        nonlocal done
        async with sem:
            tmp_mp3 = f"/tmp/sthd_{os.getpid()}_{raw_word}.mp3"
            for attempt in range(3):
                try:
                    comm = edge_tts.Communicate(
                        spoken_word,
                        voice,
                        rate="+4%",
                        output_format="audio-48khz-192kbitrate-mono-mp3"
                    )
                    await comm.save(tmp_mp3)
                    # Studio-Nachbearbeitung: exakter 44.1 kHz PSP-Hardwaretakt + Stille-Trimming + gleichmaessige Lautheit
                    af_chain = (
                        "silenceremove=start_periods=1:start_duration=0.01:start_threshold=-48dB:"
                        "stop_periods=1:stop_duration=0.03:stop_threshold=-48dB,"
                        "dynaudnorm=f=75:g=11:p=0.92"
                    )
                    subprocess.run(
                        [
                            "ffmpeg", "-y", "-loglevel", "error",
                            "-i", tmp_mp3,
                            "-af", af_chain,
                            "-ar", "44100",
                            "-ac", "1",
                            "-acodec", "pcm_s16le",
                            str(out_wav)
                        ],
                        check=True
                    )
                    done += 1
                    if done % 500 == 0:
                        elapsed = time.time() - t0
                        print(f"  Studio-HD Fortschritt: {done} / {len(todo)} Clips fertig ({elapsed:.0f} Sek.) ...")
                    break
                except Exception:
                    await asyncio.sleep(0.6 * (attempt + 1))
                finally:
                    if os.path.exists(tmp_mp3):
                        os.remove(tmp_mp3)

    await asyncio.gather(*(synth_one(rw, sw, v, p) for rw, sw, v, p in todo))

if todo:
    asyncio.run(build_all())

total_final = len(list(TTS_DIR.glob("*.wav")))
print(f"\nFERTIG! {total_final} Studio-HD-WAV-Clips (44.1 kHz, Katja & Conrad) bereit in {TTS_DIR} ({time.time() - t0:.1f} Sek.)!")
