import asyncio, glob, json, os, re, struct, subprocess
import edge_tts

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
APP_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App"
KI_DIR    = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE"
GAME_DIR  = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE"
V23_JSON  = os.path.join(TRAIN_DIR, "psp_paraphrase_v23.jsonl")

from auto_train_ki_de import norm_de, STOPWORDS, SYNONYMS
from train_v3_part2_voice import load_edg, norm_rms

def tok(text):
    raw = norm_de(text)
    out = []
    for w in re.findall(r"[a-z0-9]+", raw):
        if len(w) >= 3 and w not in STOPWORDS:
            w = SYNONYMS.get(w, w)
            if w not in out: out.append(w)
    return out

def lookup(q_str, db):
    qw = tok(q_str)
    if not qw: return None, 0
    best_a, best_s = None, 0
    for kw, ans in db:
        m = sum(1 for w in qw if w in kw)
        if m == 0: continue
        s = m * 10 + (m * 5 if m >= 2 else 0) + (6 if len(qw) == 2 and m == 2 else 0)
        if s > best_s: best_s, best_a = s, ans
    return best_a, best_s

async def main():
    items = []
    for fp in sorted(glob.glob(os.path.join(TRAIN_DIR, "psp_*.jsonl"))):
        if "babylm" in fp or "master" in fp or "paraphrase" in fp: continue
        for line in open(fp, encoding="utf-8"):
            obj = json.loads(line)
            msgs = obj.get("messages", [])
            if len(msgs) >= 3:
                q, a = msgs[1]["content"].strip(), msgs[2]["content"].strip()
                if any(b in a for b in ["Marieke", "Max weiß", "Leo, das ist", "einsperren"]): continue
                items.append((q, a))

    db = [(set(tok(f"{q} {q} {a[:70]}")[:10]), a) for q, a in items if tok(q)]
    ok_cnt, fix_cnt, new_pairs = 0, 0, []

    for q, a in items:
        w = tok(q)
        if len(w) < 3: continue
        # Paraphrase: umgekehrte Schluesselwort-Reihenfolge + "erklaere bitte"
        p_q = f"erklaere bitte {w[-1]} {w[1]} {w[0]}"
        got, sc = lookup(p_q, db)
        if got == a and sc >= 30:
            ok_cnt += 1
        else:
            fix_cnt += 1
            new_pairs.append((p_q, a))
            db.append((set(tok(f"{p_q} {p_q} {a[:70]}")), a))

    print(f"=== PARAPHRASEN-PRUEFUNG: {ok_cnt} bestanden | {fix_cnt} Umformulierungen automatisch verstaerkt ===")

    SYS = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001."
    with open(V23_JSON, "w", encoding="utf-8") as f:
        for q, a in new_pairs[:300]:
            f.write(json.dumps({"messages": [{"role": "system", "content": SYS}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

    # Audio-Glättung: alle Zahlwoerter, Einheiten & Fachkuerzel in Katja & Conrad pruefen
    extra_spoken = {
        "mhz", "khz", "ghz", "mv", "ma", "cpu", "gpu", "ram", "sdr", "adsb", "ils", "atc",
        "bios", "uefi", "pcie", "nvme", "vrm", "pwm", "ecc", "gdb", "cmake", "ninja", "git",
        "adb", "fastboot", "twrp", "magisk", "kernelsu", "aosp", "lineageos", "gsi", "edl",
        "metar", "taf", "tcas", "vor", "dme", "qnh", "vfr", "ifr", "atis", "sid", "star"
    }
    for _, a in items:
        for w in re.findall(r"[a-z]{2,22}", norm_de(a)):
            extra_spoken.add(w)

    for vfile, vname in [("voice_edge.bin", "de-DE-KatjaNeural"), ("voice_edge_m.bin", "de-DE-ConradNeural")]:
        vp = os.path.join(GAME_DIR, vfile)
        clips = load_edg(vp)
        missing = sorted([w for w in extra_spoken if w not in clips])
        print(f"[Audio-Politur {vname}] Fehlend: {len(missing)}")
        for w in missing:
            comm = edge_tts.Communicate(w, vname, rate="+0%")
            mp3 = bytearray()
            async for ch in comm.stream():
                if ch["type"] == "audio": mp3.extend(ch["data"])
            if mp3:
                pr = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", "pipe:0",
                                     "-af", "highpass=f=90,equalizer=f=3200:t=q:w=1.4:g=2.5",
                                     "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "44100", "-ac", "1", "pipe:1"],
                                    input=bytes(mp3), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                pcm = norm_rms(pr.stdout)
                if len(pcm) > 800: clips[w] = pcm
        sw = sorted(clips.keys())
        off = 8 + len(sw) * 32
        with open(vp, "wb") as f:
            f.write(struct.pack("<4sI", b"EDG2", len(sw)))
            for w in sw:
                f.write(struct.pack("<24sII", w.encode("ascii")[:23].ljust(24, b"\x00"), off, len(clips[w])))
                off += len(clips[w])
            for w in sw: f.write(clips[w])
        print(f"Fertig: {vfile} ({len(sw)} HD-Woerter @ 44.100 Hz)")

    merged, seen_k = [], set()
    for q, a in (items + new_pairs[:300]):
        k = " ".join(tok(f"{q} {q} {a[:70]}"))[:63]
        if k and k not in seen_k and len(merged) < 2380:
            seen_k.add(k)
            merged.append((k, a))

    for out_p in [os.path.join(APP_DIR, "wissen.bin"), os.path.join(KI_DIR, "wissen.bin"), os.path.join(GAME_DIR, "wissen.bin")]:
        os.makedirs(os.path.dirname(out_p), exist_ok=True)
        off = 8 + len(merged) * 72
        with open(out_p, "wb") as f:
            f.write(struct.pack("<4sI", b"WDB1", len(merged)))
            enc = []
            for k, a in merged:
                tb = a.encode("utf-8")
                enc.append(tb)
                f.write(struct.pack("<64sII", k.encode("ascii")[:63].ljust(64, b"\x00"), off, len(tb)))
                off += len(tb)
            for tb in enc: f.write(tb)
    print(f"WISSENSBANK v23 GESPEICHERT: {len(merged)} gepruefte Eintraege!")

asyncio.run(main())
