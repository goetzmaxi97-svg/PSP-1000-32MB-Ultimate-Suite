import asyncio, json, math, os, re, struct, subprocess
import edge_tts

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V3_JSONL  = os.path.join(TRAIN_DIR, "psp_spezial_v20_programming.jsonl")

from auto_train_ki_de import norm_de

words_v3 = set()
for line in open(V3_JSONL, encoding="utf-8"):
    obj = json.loads(line)
    for tok in re.findall(r"[a-z]+", norm_de(obj["messages"][2]["content"])):
        if 2 <= len(tok) <= 22:
            words_v3.add(tok)

def load_edg(path):
    clips = {}
    if not os.path.exists(path): return clips
    with open(path, "rb") as f:
        hdr = f.read(8)
        if len(hdr) < 8 or hdr[:4] not in (b"EDG1", b"EDG2"): return clips
        cnt = struct.unpack("<I", hdr[4:8])[0]
        ents = [struct.unpack("<24sII", f.read(32)) for _ in range(cnt)]
        for wb, off, ln in ents:
            w = wb.split(b"\x00", 1)[0].decode("ascii", errors="ignore")
            f.seek(off)
            clips[w] = f.read(ln)
    return clips

def norm_rms(pcm_bytes, target_rms=4600.0):
    n = len(pcm_bytes) // 2
    if n < 800: return pcm_bytes
    smp = list(struct.unpack(f"<{n}h", pcm_bytes[:n*2]))
    s_i, e_i = 0, n
    while s_i < e_i and abs(smp[s_i]) < 220: s_i += 1
    while e_i > s_i and abs(smp[e_i - 1]) < 220: e_i -= 1
    smp = smp[max(0, s_i - 320) : min(n, e_i + 320)]
    if len(smp) < 400: return pcm_bytes
    sq = sum(x * x for x in smp) / float(len(smp))
    rms = math.sqrt(sq) if sq > 1.0 else 1.0
    gain = max(0.45, min(2.6, target_rms / rms))
    return struct.pack(f"<{len(smp)}h", *[max(-32000, min(32000, int(x * gain))) for x in smp])

async def update_hd_voices():
    for vfile, vname in [("voice_edge.bin", "de-DE-KatjaNeural"), ("voice_edge_m.bin", "de-DE-ConradNeural")]:
        p = os.path.join(GAME_DIR, vfile)
        clips = load_edg(p)
        missing = sorted([w for w in words_v3 if w not in clips])
        print(f"[{vname}] Vorhanden: {len(clips)} | Neue v3-Woerter in 44.1 kHz HD: {len(missing)}")
        if missing:
            sem = asyncio.Semaphore(12)
            async def synth(w):
                async with sem:
                    sp = w.replace("ae", "ä").replace("oe", "ö").replace("ue", "ü")
                    try:
                        comm = edge_tts.Communicate(sp, vname, rate="+0%")
                        mp3 = bytearray()
                        async for ch in comm.stream():
                            if ch["type"] == "audio": mp3.extend(ch["data"])
                        if not mp3: return w, None
                        pr = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", "pipe:0",
                                             "-af", "highpass=f=90,equalizer=f=3200:t=q:w=1.4:g=2.5",
                                             "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "44100", "-ac", "1", "pipe:1"],
                                            input=bytes(mp3), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                        pcm = norm_rms(pr.stdout)
                        return w, pcm if len(pcm) > 800 else None
                    except Exception:
                        return w, None
            for coro in asyncio.as_completed([synth(w) for w in missing]):
                w, pcm = await coro
                if pcm: clips[w] = pcm
        sw = sorted(clips.keys())
        off = 8 + len(sw) * 32
        with open(p, "wb") as f:
            f.write(struct.pack("<4sI", b"EDG2", len(sw)))
            for w in sw:
                f.write(struct.pack("<24sII", w.encode("ascii")[:23].ljust(24, b"\x00"), off, len(clips[w])))
                off += len(clips[w])
            for w in sw: f.write(clips[w])
        print(f"Gespeichert: {vfile} ({len(sw)} HD-Woerter @ 44.100 Hz)")

asyncio.run(update_hd_voices())
