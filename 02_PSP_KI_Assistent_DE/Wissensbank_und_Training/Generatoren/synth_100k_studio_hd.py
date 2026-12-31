import asyncio, json, os, subprocess, time
from pathlib import Path

t0 = time.time()
MISSING_JSON = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/missing_tts_words.json")
TTS_DIR = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE")
TTS_DIR.mkdir(parents=True, exist_ok=True)

word_freq = json.loads(MISSING_JSON.read_text(encoding="utf-8")) if MISSING_JSON.exists() else dict()
avail_before = {p.stem.lower() for p in TTS_DIR.glob("*.wav")}
todo = [w for w in word_freq.keys() if w not in avail_before][:350]

CONRAD_ALERT_WORDS = {
    "achtung", "alarm", "warnung", "notfall", "luftnotfall", "squawk", "transponder",
    "flug", "fluglotse", "fluglotsen", "flugflaeche", "kollisionswarnung", "staffelung",
    "sinkflug", "steigflug", "militaer", "bundeswehr", "eurofighter", "hubschrauber",
    "blackout", "stromausfall", "hochwasser", "gewitter", "blitzschutz", "gasgeruch"
}

def to_natural_german(w: str) -> str:
    s = w.replace("fuer", "für").replace("ueber", "über").replace("hoehe", "höhe")
    s = s.replace("koennen", "können").replace("muessen", "müssen").replace("groesse", "größe")
    s = s.replace("waehrend", "während").replace("geraet", "gerät").replace("laeuft", "läuft")
    s = s.replace("militaer", "militär").replace("muenchen", "münchen").replace("oesterreich", "österreich")
    return s

print(f"Starte Studio-HD-Nachvertonung (44.1 kHz PCM): {len(todo)} neue Top-Woerter ...")

async def run_tts():
    import edge_tts
    sem = asyncio.Semaphore(14)
    added = 0
    af_chain = (
        "silenceremove=start_periods=1:start_duration=0.01:start_threshold=-48dB:"
        "stop_periods=1:stop_duration=0.03:stop_threshold=-48dB,"
        "dynaudnorm=f=75:g=11:p=0.92"
    )
    async def one(word):
        nonlocal added
        async with sem:
            tmp_mp3 = f"/tmp/sthd_p2_{os.getpid()}_{word}.mp3"
            out_wav = TTS_DIR / f"{word}.wav"
            voice = "de-DE-ConradNeural" if word in CONRAD_ALERT_WORDS else "de-DE-KatjaNeural"
            try:
                await edge_tts.Communicate(to_natural_german(word), voice, rate="+4%", output_format="audio-48khz-192kbitrate-mono-mp3").save(tmp_mp3)
                subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp_mp3, "-af", af_chain, "-ar", "44100", "-ac", "1", "-acodec", "pcm_s16le", str(out_wav)], check=True)
                added += 1
            except Exception:
                pass
            finally:
                if os.path.exists(tmp_mp3):
                    os.remove(tmp_mp3)
    await asyncio.gather(*(one(w) for w in todo))
    return added

added_cnt = asyncio.run(run_tts()) if todo else 0
avail_after = {p.stem.lower() for p in TTS_DIR.glob("*.wav")}
tot_weight = sum(word_freq.values()) or 1
cov_after = sum(cnt for w, cnt in word_freq.items() if w in avail_after)
print(f"TEIL 2 FERTIG ({time.time() - t0:.1f} Sek.): +{added_cnt} neue 44.1 kHz Studio-HD-WAVs | Bestand: {len(avail_after)} WAVs | Wort-Abdeckung: {100.0 * cov_after / tot_weight:.2f}%")
