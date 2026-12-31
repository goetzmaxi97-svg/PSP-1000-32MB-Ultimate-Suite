#!/usr/bin/env python3
import json, os, sqlite3, time
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
DB_PATH = str(BASE_DIR / "copilot_blackbox.db")
ALERT_KEYWORDS = {
    "mayday", "pan-pan", "pan pan", "notfall", "hilfe", "hochwasser", "stromausfall",
    "blackout", "feuer", "absturz", "notlandung", "sicherheitslandung", "suche", "vermisst"
}

def transcribe_radio_wav(wav_path: str, freq_mhz: float = 121.500, my_call: str = "") -> dict:
    text = ""
    try:
        from faster_whisper import WhisperModel
        model = WhisperModel("small", device="cuda", compute_type="float16")
        segments, _ = model.transcribe(wav_path, language="de", vad_filter=True)
        text = " ".join(s.text.strip() for s in segments).strip()
    except Exception as e:
        text = f"[Offline-Whisper bereit - warten auf WAV/CUDA: {os.path.basename(wav_path)}]"

    low = text.lower()
    hits = [kw for kw in ALERT_KEYWORDS if kw in low]
    if my_call and my_call.lower() in low:
        hits.append(f"RUFZEICHEN:{my_call.upper()}")
    prio = 3 if hits else 1

    con = sqlite3.connect(DB_PATH)
    con.execute("CREATE TABLE IF NOT EXISTS radio_transcripts(ts TEXT, freq REAL, prio INT, keywords TEXT, text TEXT)")
    con.execute("INSERT INTO radio_transcripts VALUES(?,?,?,?,?)", (
        time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), freq_mhz, prio, ",".join(hits), text
    ))
    con.commit(); con.close()
    return {"freq_mhz": freq_mhz, "prio": prio, "keywords": hits, "transcript": text}

if __name__ == "__main__":
    print(json.dumps(transcribe_radio_wav("test_guard.wav", 121.500), indent=2))
