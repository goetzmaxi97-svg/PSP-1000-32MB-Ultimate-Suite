import asyncio, os, re, struct, subprocess, time, wave
from collections import Counter
from pathlib import Path

t0 = time.time()
WDB_PATH = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
TTS_DIR = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE")
TTS_DIR.mkdir(parents=True, exist_ok=True)

# Exaktes WAV-Format der bestehenden 340 Clips uebernehmen (Standard 16000 Hz, 1 Kanal)
sr, ch = 16000, 1
ex_wavs = list(TTS_DIR.glob("*.wav"))
if ex_wavs:
    try:
        with wave.open(str(ex_wavs[0]), "rb") as wf:
            sr, ch = wf.getframerate(), wf.getnchannels()
    except Exception:
        pass

print(f"Lese gesamte wissen.bin ({WDB_PATH}) | Ziel-Format: {sr} Hz, {ch}ch PCM ...")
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

# Co-Pilot-, Funk-, Luftfahrt- & Notfall-Signalwoerter (werden mit de-DE-ConradNeural vertont)
CONRAD_ALERT_WORDS = {
    "achtung", "alarm", "warnung", "notfall", "luftnotfall", "squawk", "transponder",
    "flug", "fluglotse", "fluglotsen", "flugflaeche", "kollisionswarnung", "staffelung",
    "sinkflug", "steigflug", "militaer", "bundeswehr", "eurofighter", "hubschrauber",
    "blackout", "stromausfall", "hochwasser", "gewitter", "blitzschutz", "gasgeruch",
    "notruf", "feuerwehr", "co", "kohlenmonoxid", "unterkuehlung", "herzinfarkt",
    "schlaganfall", "copilot", "system", "bereit", "aktiv", "logbuch", "aufzeichnung"
}

# Top 7.000 haeufigste Woerter aus der gesamten Wissensbank auswaehlen
top_7000 = [w for w, _ in freq.most_common(7000)]
todo = list()
for w in top_7000:
    out_wav = TTS_DIR / f"{w}.wav"
    if not out_wav.exists():
        voice = "de-DE-ConradNeural" if w in CONRAD_ALERT_WORDS else "de-DE-KatjaNeural"
        todo.append((w, voice, out_wav))

print(f"Bereits vorhanden: {len(ex_wavs)} WAVs | Neu zu generieren bis 7.000: {len(todo)} WAVs")

async def build_all():
    import edge_tts
    sem = asyncio.Semaphore(16)
    done = 0

    async def synth_one(word, voice, out_wav):
        nonlocal done
        async with sem:
            tmp_mp3 = f"/tmp/ntts_{os.getpid()}_{word}.mp3"
            for attempt in range(3):
                try:
                    await edge_tts.Communicate(word, voice, rate="+5%").save(tmp_mp3)
                    subprocess.run(
                        ["ffmpeg", "-y", "-loglevel", "error", "-i", tmp_mp3, "-ar", str(sr), "-ac", str(ch), "-acodec", "pcm_s16le", str(out_wav)],
                        check=True
                    )
                    done += 1
                    if done % 500 == 0:
                        elapsed = time.time() - t0
                        print(f"  Fortschritt: {done} / {len(todo)} neu erstellt ({elapsed:.0f} Sek.) ...")
                    break
                except Exception:
                    await asyncio.sleep(0.5 * (attempt + 1))
                finally:
                    if os.path.exists(tmp_mp3):
                        os.remove(tmp_mp3)

    await asyncio.gather(*(synth_one(w, v, p) for w, v, p in todo))

if todo:
    asyncio.run(build_all())

total_final = len(list(TTS_DIR.glob("*.wav")))
print(f"\nFERTIG! Insgesamt {total_final} Neural-HD-WAV-Clips (Katja + Conrad) bereit in {TTS_DIR} ({time.time() - t0:.1f} Sek.)!")
