#!/usr/bin/env python3
import asyncio, json, os, subprocess, time
from pathlib import Path

t0 = time.time()
MISSING_IN = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/missing_100k_tts.json")
TTS_DIR = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE")
TTS_DIR.mkdir(parents=True, exist_ok=True)

data = json.loads(MISSING_IN.read_text(encoding="utf-8"))
missing_freq = data["missing_freq"]
tts_hits_before = data["tts_hits_before"]
tts_total_words = max(1, data["tts_total_words"])

avail_now = {p.stem.lower() for p in TTS_DIR.glob("*.wav")}
to_synth = [w for w in missing_freq.keys() if w not in avail_now][:1500]

CONRAD_ALERT_WORDS = {
    "achtung","alarm","warnung","notfall","luftnotfall","squawk","transponder",
    "flug","fluglotse","fluglotsen","flugflaeche","kollisionswarnung","staffelung",
    "sinkflug","steigflug","militaer","bundeswehr","eurofighter","hubschrauber",
    "blackout","stromausfall","hochwasser","gewitter","blitzschutz","gasgeruch"
}

print(f"Starte Studio-HD-Nachvertonung (44.1 kHz PCM): {len(to_synth)} neue Top-Woerter ...")
added_now = 0

async def synth_batch():
    global added_now
    import edge_tts
    sem = asyncio.Semaphore(16)
    af = "silenceremove=start_periods=1:start_duration=0.01:start_threshold=-48dB:stop_periods=1:stop_duration=0.03:stop_threshold=-48dB,dynaudnorm=f=75:g=11:p=0.92"
    async def one(word):
        global added_now
        async with sem:
            mp3 = f"/tmp/ev100k_p2_{os.getpid()}_{word}.mp3"
            wav = TTS_DIR / f"{word}.wav"
            voice = "de-DE-ConradNeural" if word in CONRAD_ALERT_WORDS else "de-DE-KatjaNeural"
            spoken = word.replace("fuer","für").replace("ueber","über").replace("hoehe","höhe").replace("muenchen","münchen").replace("militaer","militär").replace("oesterreich","österreich").replace("groesse","größe").replace("waehrend","während")
            try:
                await edge_tts.Communicate(spoken, voice, rate="+4%").save(mp3)
                subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", mp3, "-af", af, "-ar", "44100", "-ac", "1", "-acodec", "pcm_s16le", str(wav)], check=True)
                added_now += 1
            except Exception:
                pass
            finally:
                if os.path.exists(mp3): os.remove(mp3)
    await asyncio.gather(*(one(w) for w in to_synth))

if to_synth:
    asyncio.run(synth_batch())

avail_after = {p.stem.lower() for p in TTS_DIR.glob("*.wav")}
tts_hits_after = tts_hits_before + sum(cnt for w, cnt in missing_freq.items() if w in avail_after)
print(f"TEIL 2 FERTIG ({time.time() - t0:.1f} Sek.): +{added_now} neue 44.1 kHz WAVs | Gesamtbestand: {len(avail_after)} WAVs | Wort-Abdeckung: {100.0 * tts_hits_before / tts_total_words:.1f}% -> {100.0 * tts_hits_after / tts_total_words:.1f}%")
