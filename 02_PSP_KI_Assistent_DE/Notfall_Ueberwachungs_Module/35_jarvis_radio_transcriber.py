#!/usr/bin/env python3
import json, subprocess, time, urllib.parse, urllib.request
from pathlib import Path

IP100 = "192.168.178." + "100"
H = "http" + "://"
API_REC  = f"{H}{IP100}:8095/api/recordings"
BASE_AUD = f"{H}{IP100}:8095/audio/"
NTFY_RAD = f"{H}{IP100}:8092/jarvis_radar"
NTFY_NOT = f"{H}{IP100}:8092/jarvis_notfall"

WORK_DIR = Path("/opt/jarvis_copilot/radio_transcripts")
WORK_DIR.mkdir(parents=True, exist_ok=True)
DONE_FILE = WORK_DIR / "processed.txt"

def load_done() -> set:
    return set(DONE_FILE.read_text(encoding="utf-8").splitlines()) if DONE_FILE.exists() else set()

def save_done(fn: str):
    with open(DONE_FILE, "a", encoding="utf-8") as f:
        f.write(fn + "\n")

def transcribe_ogg(ogg_path: Path) -> str:
    txt_out = WORK_DIR / (ogg_path.stem + ".txt")
    for cmd in (
        ["whisper", str(ogg_path), "--model", "small", "--output_format", "txt", "--output_dir", str(WORK_DIR)],
        ["faster-whisper-cli", str(ogg_path)]
    ):
        try:
            res = subprocess.run(cmd, capture_output=True, text=True, timeout=45)
            if txt_out.exists():
                return txt_out.read_text(encoding="utf-8").strip()
            if res.returncode == 0 and res.stdout.strip():
                txt_out.write_text(res.stdout.strip(), encoding="utf-8")
                return res.stdout.strip()
        except Exception:
            continue
    return ""

def push_transcript(fname: str, text: str):
    is_emerg = "121.500" in fname or "FLUGNOT" in fname
    url = NTFY_NOT if is_emerg else NTFY_RAD
    prio = "urgent" if is_emerg else "default"
    body = f"[{fname}]\nTranskript: {text}"
    try:
        req = urllib.request.Request(
            url,
            data=body.encode("utf-8"),
            headers={"Title": "FUNK-TRANSKRIPT (KI .101)", "Priority": prio, "Tags": "speech_balloon,radio"}
        )
        urllib.request.urlopen(req, timeout=4)
    except Exception:
        pass

def poll_loop():
    done = load_done()
    while True:
        try:
            data = json.loads(urllib.request.urlopen(API_REC, timeout=4).read().decode("utf-8"))
            for fn in reversed(data.get("recordings", [])):
                if fn in done:
                    continue
                ogg_local = WORK_DIR / fn
                urllib.request.urlretrieve(BASE_AUD + urllib.parse.quote(fn), ogg_local)
                text = transcribe_ogg(ogg_local)
                if text:
                    push_transcript(fn, text)
                ogg_local.unlink(missing_ok=True)
                done.add(fn)
                save_done(fn)
        except Exception:
            pass
        time.sleep(10)

if __name__ == "__main__":
    print("JARVIS Radio-Transcriber (.100 -> .101 Whisper) gestartet.")
    poll_loop()
