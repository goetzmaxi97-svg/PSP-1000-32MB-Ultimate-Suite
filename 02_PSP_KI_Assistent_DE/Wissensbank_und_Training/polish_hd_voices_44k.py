import asyncio, os, struct, subprocess
import edge_tts
from train_v3_part2_voice import load_edg, norm_rms

GAME_DIR = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
ZAHL_EINHEITEN = [
    "null","eins","zwei","drei","vier","fuenf","sechs","sieben","acht","neun","zehn",
    "elf","zwoelf","dreizehn","vierzehn","fuenfzehn","sechzehn","siebzehn","achtzehn","neunzehn",
    "zwanzig","dreissig","vierzig","fuenfzig","sechzig","siebzig","achtzig","neunzig",
    "hundert","tausend","komma","punkt","plus","minus","prozent","grad","volt","ampere",
    "milliampere","watt","ohm","kiloohm","megaohm","hertz","kilohertz","megahertz","gigahertz",
    "meter","zentimeter","millimeter","kilometer","sekunden","minuten","stunden","megabyte","gigabyte"
]

def trim_and_fade_pcm(pcm_bytes):
    n = len(pcm_bytes) // 2
    if n < 400: return pcm_bytes
    vals = list(struct.unpack(f"<{n}h", pcm_bytes[:n*2]))
    thresh = 280
    start = 0
    while start < n - 800 and abs(vals[start]) < thresh: start += 1
    end = n - 1
    while end > start + 800 and abs(vals[end]) < thresh: end -= 1
    start = max(0, start - 700)
    end = min(n, end + 700)
    trimmed = vals[start:end]
    m = len(trimmed)
    fade = min(176, m // 4)
    for i in range(fade):
        g = i / float(fade)
        trimmed[i] = int(trimmed[i] * g)
        trimmed[m - 1 - i] = int(trimmed[m - 1 - i] * g)
    return norm_rms(struct.pack(f"<{m}h", *trimmed))

async def main():
    for vfile, vname in [("voice_edge.bin", "de-DE-KatjaNeural"), ("voice_edge_m.bin", "de-DE-ConradNeural")]:
        vp = os.path.join(GAME_DIR, vfile)
        clips = load_edg(vp)
        missing = [w for w in ZAHL_EINHEITEN if w not in clips]
        print(f"[{vname}] Poliere {len(clips)} Clips + {len(missing)} Zahlwoerter...")
        for w in missing:
            comm = edge_tts.Communicate(w, vname, rate="+0%")
            mp3 = bytearray()
            async for ch in comm.stream():
                if ch["type"] == "audio": mp3.extend(ch["data"])
            if mp3:
                pr = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", "pipe:0",
                                     "-af", "highpass=f=110,equalizer=f=3200:t=q:w=1.4:g=2.5,alimiter=limit=0.92",
                                     "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "44100", "-ac", "1", "pipe:1"],
                                    input=bytes(mp3), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                if len(pr.stdout) > 800: clips[w] = pr.stdout
        polished = {w: trim_and_fade_pcm(pcm) for w, pcm in clips.items()}
        sw = sorted(polished.keys())
        off = 8 + len(sw) * 32
        with open(vp, "wb") as f:
            f.write(struct.pack("<4sI", b"EDG2", len(sw)))
            for w in sw:
                f.write(struct.pack("<24sII", w.encode("ascii")[:23].ljust(24, b"\x00"), off, len(polished[w])))
                off += len(polished[w])
            for w in sw: f.write(polished[w])
        print(f"FERTIG: {vfile} ({len(sw)} nahtlose 44.100 Hz HD-Clips @ {os.path.getsize(vp)/(1024*1024):.1f} MB)")

asyncio.run(main())
