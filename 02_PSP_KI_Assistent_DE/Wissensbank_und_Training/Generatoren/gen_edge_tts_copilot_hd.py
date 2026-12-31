import asyncio, glob, json, os, re, subprocess, wave
from pathlib import Path

SH_JSONL = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
DEST_BASE = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig")

# Vorhandenen TTS_VOICE-Ordner und WAV-Format (Sample-Rate / Kanaele) ermitteln
voice_dirs = [
    DEST_BASE / "PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE",
    DEST_BASE / "TTS_VOICE",
    Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/TTS_VOICE"),
    Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App/TTS_VOICE"),
]
target_dir = next((d for d in voice_dirs if d.exists()), voice_dirs[0])
target_dir.mkdir(parents=True, exist_ok=True)

sample_rate, channels = 16000, 1
existing_wavs = list(target_dir.glob("*.wav"))
if existing_wavs:
    try:
        with wave.open(str(existing_wavs[0]), "rb") as w:
            sample_rate = w.getframerate()
            channels = w.getnchannels()
    except Exception:
        pass

print(f"Zielordner: {target_dir} | Vorhandene WAVs: {len(existing_wavs)} | Format: {sample_rate} Hz, {channels}ch PCM")

# Neue Woerter & Schluesselbegriffe aus den neuesten 400 Co-Pilot-, ATC-, Funk- & QRH-Regeln sammeln
lines = open(SH_JSONL, encoding="utf-8").readlines()[-450:]
words = set()
for line in lines:
    try:
        msgs = json.loads(line).get("messages", list())
        for m in msgs:
            for tok in re.findall(r"[A-Za-z0-9äöüÄÖÜß]+", m["content"]):
                if 2 <= len(tok) <= 24:
                    words.add(tok.lower())
    except Exception:
        pass

# Wichtige Co-Pilot-, Luftfahrt-, Funk- und Notfall-Woerter priorisieren
priority_terms = [
    "achtung", "luftnotfall", "transponder", "squawk", "flug", "fluglotse", "fluglotsen",
    "flugflaeche", "hoehe", "fuss", "meter", "knoten", "kilometer", "peilung", "grad",
    "kurs", "gegenkurs", "sinkflug", "steigflug", "kollisionswarnung", "staffelung",
    "militaer", "bundeswehr", "eurofighter", "hubschrauber", "rettungshubschrauber",
    "flughafen", "muenchen", "salzburg", "haiming", "inn", "salzach", "oberbayern",
    "wetter", "gewitter", "luftdruck", "taupunkt", "hochwasser", "storm", "sturm",
    "amateurfunk", "rufzeichen", "locator", "maidenhead", "kurzwelle", "ukw", "relais",
    "frequenz", "megahertz", "kilohertz", "morse", "satellit", "noaa", "iss", "aprs",
    "notfall", "blackout", "stromausfall", "akku", "lifepo4", "spannung", "solar",
    "warnung", "alarm", "logbuch", "aufzeichnung", "aktiv", "bereit", "system", "copilot"
]

missing = list()
for w in priority_terms + sorted(words):
    safe = re.sub(r"[^a-z0-9_]", "", w.replace("ä", "ae").replace("ö", "oe").replace("ü", "ue").replace("ß", "ss"))
    if not safe:
        continue
    wav_p = target_dir / f"{safe}.wav"
    if not wav_p.exists() and (w, wav_p) not in missing:
        missing.append((w, wav_p))
    if len(missing) >= 220:
        break

print(f"Fehlende neue HD-Sprachschnipsel zum Generieren: {len(missing)}")

async def synth_all():
    import edge_tts
    sem = asyncio.Semaphore(6)

    async def one(word, out_wav):
        async with sem:
            tmp_mp3 = f"/tmp/tts_{out_wav.stem}.mp3"
            try:
                comm = edge_tts.Communicate(word, "de-DE-KatjaNeural", rate="+5%")
                await comm.save(tmp_mp3)
                subprocess.run(
                    ["ffmpeg", "-y", "-loglevel", "error", "-i", tmp_mp3, "-ar", str(sample_rate), "-ac", str(channels), "-acodec", "pcm_s16le", str(out_wav)],
                    check=True
                )
            except Exception as e:
                print(f"Warnung bei {word}: {e}")
            finally:
                if os.path.exists(tmp_mp3):
                    os.remove(tmp_mp3)

    await asyncio.gather(*(one(w, p_out) for w, p_out in missing))

if missing:
    asyncio.run(synth_all())
print(f"FERTIG! Jetzt {len(list(target_dir.glob('*.wav')))} HD-WAV-Schnipsel in {target_dir}!")
