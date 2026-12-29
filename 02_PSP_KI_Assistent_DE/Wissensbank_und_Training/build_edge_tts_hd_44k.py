import asyncio, math, os, re, struct, subprocess

KI_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
os.makedirs(GAME_DIR, exist_ok=True)

from auto_train_ki_de import norm_de, load_wdb

BASE_WORDS = {
    "null","ein","eins","eine","einer","zwei","drei","vier","fuenf","sechs","sieben","acht","neun",
    "zehn","elf","zwoelf","dreizehn","vierzehn","fuenfzehn","sechzehn","siebzehn","achtzehn","neunzehn",
    "zwanzig","dreissig","vierzig","fuenfzig","sechzig","siebzig","achtzig","neunzig","hundert","tausend",
    "und","uhr","grad","celsius","fahrenheit","volt","millivolt","ampere","milliampere","watt","milliwatt",
    "kilowatt","ohm","hertz","kilohertz","megahertz","gigahertz","meter","kilometer","millimeter","zentimeter",
    "kilogramm","gramm","sekunde","sekunden","minute","minuten","stunde","stunden","prozent","komma","bis",
    "gleich","mal","geteilt","durch","plus","minus","byte","kilobyte","megabyte","gigabyte","terabyte",
    "dezibel","bilder","pro","prozessor","arbeitsspeicher","circa","beziehungsweise","inklusive"
}

entries = load_wdb(os.path.join(KI_DIR, "wissen.bin"))
words_needed = set(BASE_WORDS)
for _, ans in entries[:380]:
    for tok in re.findall(r"[a-z]+", norm_de(ans)):
        if 2 <= len(tok) <= 22:
            words_needed.add(tok)

def normalize_rms_44k(pcm_bytes, target_rms=4600.0):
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
    out = [max(-32000, min(32000, int(x * gain))) for x in smp]
    return struct.pack(f"<{len(out)}h", *out)

async def synth_hd_word(sem, voice, word):
    import edge_tts
    async with sem:
        sp = word.replace("ae", "ä").replace("oe", "ö").replace("ue", "ü")
        try:
            comm = edge_tts.Communicate(sp, voice, rate="+0%", pitch="+0Hz")
            mp3 = bytearray()
            async for ch in comm.stream():
                if ch["type"] == "audio": mp3.extend(ch["data"])
            if not mp3: return word, None
            p = subprocess.run(
                ["ffmpeg", "-loglevel", "error", "-i", "pipe:0",
                 "-af", "highpass=f=90,equalizer=f=3200:t=q:w=1.4:g=2.5",
                 "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "44100", "-ac", "1", "pipe:1"],
                input=bytes(mp3), stdout=subprocess.PIPE, stderr=subprocess.PIPE
            )
            pcm = normalize_rms_44k(p.stdout)
            return word, pcm if len(pcm) > 800 else None
        except Exception:
            return word, None

async def main():
    import edge_tts
    for vfile, vname in [("voice_edge.bin", "de-DE-KatjaNeural"), ("voice_edge_m.bin", "de-DE-ConradNeural")]:
        print(f"=== Synthetisiere 44.100 Hz HD-Stimme: {vname} -> {vfile} ===")
        sem = asyncio.Semaphore(14)
        clips = {}
        done, total = 0, len(words_needed)
        for coro in asyncio.as_completed([synth_hd_word(sem, vname, w) for w in sorted(words_needed)]):
            w, pcm = await coro
            done += 1
            if pcm: clips[w] = pcm
            if done % 250 == 0 or done == total:
                print(f"  Fortschritt [{vname}]: {done}/{total} Woerter fertig...")

        sw = sorted(clips.keys())
        off = 8 + len(sw) * 32
        out_p = os.path.join(GAME_DIR, vfile)
        with open(out_p, "wb") as f:
            f.write(struct.pack("<4sI", b"EDG2", len(sw)))
            for w in sw:
                f.write(struct.pack("<24sII", w.encode("ascii")[:23].ljust(24, b"\x00"), off, len(clips[w])))
                off += len(clips[w])
            for w in sw: f.write(clips[w])
        print(f"FERTIG: {out_p} ({len(sw)} HD-Woerter @ 44.100 Hz, {os.path.getsize(out_p)/(1024*1024):.2f} MB)")

asyncio.run(main())
