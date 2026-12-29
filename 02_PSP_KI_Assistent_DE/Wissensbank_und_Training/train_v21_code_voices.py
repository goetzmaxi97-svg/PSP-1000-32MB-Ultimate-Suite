import asyncio, os, struct
import edge_tts
from train_v3_part2_voice import load_edg, norm_rms

GAME_DIR = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
CODE_WORDS = [
    "python", "rust", "golang", "kotlin", "swift", "csharp", "java", "lua", "perl", "ruby", "php",
    "javascript", "typescript", "html", "css", "sql", "sqlite", "json", "yaml", "toml", "nginx",
    "cmake", "dockerfile", "makefile", "bash", "powershell", "fastboot", "arduino", "micropython",
    "stm32", "avr", "atmega", "esp32", "mips", "assembler", "vfpu", "kernel", "prx", "vorlage",
    "vorlagen", "projekt", "web", "android", "script", "skript", "code", "gespeichert", "ordner"
]

async def main():
    for vfile, vname in [("voice_edge.bin", "de-DE-KatjaNeural"), ("voice_edge_m.bin", "de-DE-ConradNeural")]:
        p = os.path.join(GAME_DIR, vfile)
        clips = load_edg(p)
        missing = [w for w in CODE_WORDS if w not in clips]
        print(f"[{vname}] Vorhanden: {len(clips)} | Neue Code-Begriffe: {len(missing)}")
        for w in missing:
            comm = edge_tts.Communicate(w, vname, rate="+0%")
            mp3 = bytearray()
            async for ch in comm.stream():
                if ch["type"] == "audio": mp3.extend(ch["data"])
            if mp3:
                import subprocess
                pr = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", "pipe:0",
                                     "-af", "highpass=f=90,equalizer=f=3200:t=q:w=1.4:g=2.5",
                                     "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "44100", "-ac", "1", "pipe:1"],
                                    input=bytes(mp3), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                pcm = norm_rms(pr.stdout)
                if len(pcm) > 800: clips[w] = pcm
        sw = sorted(clips.keys())
        off = 8 + len(sw) * 32
        with open(p, "wb") as f:
            f.write(struct.pack("<4sI", b"EDG2", len(sw)))
            for w in sw:
                f.write(struct.pack("<24sII", w.encode("ascii")[:23].ljust(24, b"\x00"), off, len(clips[w])))
                off += len(clips[w])
            for w in sw: f.write(clips[w])
        print(f"Gespeichert: {vfile} ({len(sw)} HD-Woerter @ 44.100 Hz)")

asyncio.run(main())
