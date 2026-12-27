import asyncio, io, json, os, re, struct, subprocess
import edge_tts

desk = subprocess.check_output(["powershell.exe", "-NoProfile", "-Command", "[Environment]::GetFolderPath('Desktop')"]).decode().strip()
DESKTOP = subprocess.check_output(["wslpath", desk]).decode().strip()
GAME_DIR = os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "PSP", "GAME", "PSP-KI-Assistent-DE")
os.makedirs(GAME_DIR, exist_ok=True)

# 1. Alle Woerter aus den neuen Trainings- & Wissensdateien sammeln
words_needed = set()
for fn in ["psp_weltwissen_105_qa.jsonl", "psp_master_babylm_finetune.jsonl"]:
    p = os.path.join(DESKTOP, fn)
    if os.path.exists(p):
        with open(p, "r", encoding="utf-8") as f:
            for line in f:
                obj = json.loads(line)
                ans = obj["messages"][-1]["content"]
                # Umlaute wie im PSP-TTS normalisieren
                ans = (ans.replace("ä","ae").replace("ö","oe").replace("ü","ue")
                          .replace("Ä","ae").replace("Ö","oe").replace("Ü","ue").replace("ß","ss").lower())
                for tok in re.findall(r"[a-z0-9]+", ans):
                    if len(tok) <= 22:
                        words_needed.add(tok)

print(f"Gesamtwortschatz aus neuen Wissensdaten: {len(words_needed)} eindeutige Woerter")

def load_existing_edg1(path):
    clips = {}
    if not os.path.exists(path):
        return clips
    with open(path, "rb") as f:
        hdr = f.read(8)
        if len(hdr) < 8 or hdr[:4] != b"EDG1":
            return clips
        cnt = struct.unpack("<I", hdr[4:8])[0]
        entries = []
        for _ in range(cnt):
            ent = f.read(32)
            w = ent[:24].split(b"\x00", 1)[0].decode("ascii", errors="ignore")
            off, ln = struct.unpack("<II", ent[24:32])
            entries.append((w, off, ln))
        for w, off, ln in entries:
            f.seek(off)
            clips[w] = f.read(ln)
    return clips

def restore_umlauts_for_tts(w):
    return (w.replace("ae", "ä").replace("oe", "ö").replace("ue", "ü"))

async def synth_word(sem, voice, word):
    async with sem:
        speak_w = restore_umlauts_for_tts(word)
        try:
            comm = edge_tts.Communicate(speak_w, voice, rate="+5%")
            mp3_buf = bytearray()
            async for chunk in comm.stream():
                if chunk["type"] == "audio":
                    mp3_buf.extend(chunk["data"])
            if not mp3_buf:
                return word, None
            proc = subprocess.run(
                ["ffmpeg", "-loglevel", "error", "-i", "pipe:0", "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "22050", "-ac", "1", "pipe:1"],
                input=bytes(mp3_buf), stdout=subprocess.PIPE, stderr=subprocess.PIPE
            )
            pcm = proc.stdout
            # Stille am Anfang/Ende trimmen fuer fluessige Wortuebergaenge
            samples = struct.unpack(f"<{len(pcm)//2}h", pcm)
            s_idx, e_idx = 0, len(samples)
            while s_idx < e_idx and abs(samples[s_idx]) < 280:
                s_idx += 1
            while e_idx > s_idx and abs(samples[e_idx - 1]) < 280:
                e_idx -= 1
            trimmed = pcm[max(0, (s_idx - 120) * 2) : min(len(pcm), (e_idx + 120) * 2)]
            return word, trimmed if len(trimmed) > 400 else pcm
        except Exception:
            return word, None

async def update_voice_bank(filename, voice_id):
    target_path = os.path.join(GAME_DIR, filename)
    fallback_path = os.path.join(DESKTOP, filename)
    src_path = target_path if os.path.exists(target_path) else fallback_path
    clips = load_existing_edg1(src_path)
    missing = sorted([w for w in words_needed if w not in clips])
    print(f"[{voice_id}] Vorhanden: {len(clips)} | Neu zu generieren: {len(missing)} Woerter...")

    if missing:
        sem = asyncio.Semaphore(14)
        tasks = [synth_word(sem, voice_id, w) for w in missing]
        for coro in asyncio.as_completed(tasks):
            w, pcm = await coro
            if pcm:
                clips[w] = pcm

    sorted_words = sorted(clips.keys())
    hdr_size = 8 + len(sorted_words) * 32
    cur_off = hdr_size
    with open(target_path, "wb") as out:
        out.write(struct.pack("<4sI", b"EDG1", len(sorted_words)))
        for w in sorted_words:
            wb = w.encode("ascii", errors="ignore")[:23].ljust(24, b"\x00")
            ln = len(clips[w])
            out.write(struct.pack("<24sII", wb, cur_off, ln))
            cur_off += ln
        for w in sorted_words:
            out.write(clips[w])

    with open(fallback_path, "wb") as out2:
        with open(target_path, "rb") as src_f:
            out2.write(src_f.read())

    print(f"Fertig: {target_path} ({len(sorted_words)} Woerter, {os.path.getsize(target_path)/(1024*1024):.2f} MB)")

async def main():
    await update_voice_bank("voice_edge.bin", "de-DE-KatjaNeural")
    await update_voice_bank("voice_edge_m.bin", "de-DE-ConradNeural")

asyncio.run(main())
