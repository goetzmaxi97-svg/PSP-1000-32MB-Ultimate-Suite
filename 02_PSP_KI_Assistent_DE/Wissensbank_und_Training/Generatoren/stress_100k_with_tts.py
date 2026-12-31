import asyncio, os, random, re, struct, subprocess, time, torch, wave
from pathlib import Path
from transformers import AutoTokenizer, AutoModelForCausalLM

t0 = time.time()
WDB_PATH = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
MODEL_DIR = "/home/maxi/falcon_90m_v5_merged" if os.path.exists("/home/maxi/falcon_90m_v5_merged") else "/home/maxi/falcon_90m_v4_merged"
DEST_BASE = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig")

voice_dirs = [
    DEST_BASE / "PSP/GAME/02_PSP_KI_Assistent_DE/TTS_VOICE",
    DEST_BASE / "TTS_VOICE",
    Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/TTS_VOICE"),
    Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App/TTS_VOICE"),
]
tts_dir = next((d for d in voice_dirs if d.exists()), voice_dirs[0])
tts_dir.mkdir(parents=True, exist_ok=True)
avail_wavs = {p.stem.lower() for p in tts_dir.glob("*.wav")}

STOPWORDS = {
    "wie", "was", "wer", "wo", "wann", "warum", "wozu", "ist", "sind", "wird", "ein", "eine",
    "einen", "einem", "einer", "der", "die", "das", "den", "dem", "des", "und", "oder", "mit",
    "auf", "in", "im", "fuer", "ueber", "durch", "beim", "man", "erklaer", "erklaere", "erklaert",
    "funktioniert", "funktionieren", "braucht", "macht", "bedeutet", "nutzt", "schreibe", "dient",
    "programmieren", "wichtig", "unterschied", "zwischen", "entstehen", "eigentlich", "mal", "kurz",
    "mir", "fliesst", "genau", "immer", "nehmen", "passiert", "locker", "ganz", "uns", "hier",
    "soll", "wenn", "einfach", "extrem", "so", "oft", "draussen", "darf", "keinen", "fall",
    "zusammenhang", "genauer", "technisch", "betrachtet", "alltag", "praxis", "detail", "werkbank",
    "copilot", "bitte", "sag", "nenne", "welche", "welcher", "welches", "hat", "haben", "gilt"
}

with open(WDB_PATH, "rb") as f:
    assert f.read(4) == b"WDB1"
    cnt = struct.unpack("<I", f.read(4))[0]
    idx = [struct.unpack("<IHH", f.read(8)) for _ in range(cnt)]
    entries = list()
    for off, ql, al in idx:
        f.seek(off)
        q = f.read(ql).decode("utf-8", errors="ignore")
        a = f.read(al).decode("utf-8", errors="ignore")
        entries.append((q, a))

def tok_words(txt):
    return [w for w in re.findall(r"[a-z0-9]+", txt.lower()) if len(w) >= 3 and w not in STOPWORDS]

inv_q, inv_a = dict(), dict()
entry_q_low, entry_a_low = list(), list()
for i, (q, a) in enumerate(entries):
    ql, al = q.lower(), a.lower()
    entry_q_low.append(ql)
    entry_a_low.append(al)
    for w in set(tok_words(ql)):
        inv_q.setdefault(w, set()).add(i)
        if len(w) >= 6:
            inv_q.setdefault(w[:5], set()).add(i)
    for w in set(tok_words(al)):
        inv_a.setdefault(w, set()).add(i)

def fast_psp_search(query, min_score=55):
    words = tok_words(query)
    if not words:
        return -1, 0
    cands = set()
    for w in words:
        cands |= inv_q.get(w, set())
        if len(w) >= 6:
            cands |= inv_q.get(w[:5], set())
        if len(cands) < 400:
            cands |= inv_a.get(w, set())
    best_score, best_idx = 0, -1
    for i in cands:
        ql, al = entry_q_low[i], entry_a_low[i]
        score, matched = 0, 0
        for w in words:
            if w in ql:
                score += len(w) * 3 + 18
                matched += 1
            elif len(w) >= 6 and w[:5] in ql:
                score += len(w) + 8
                matched += 1
            elif w in al:
                score += len(w) * 2
                matched += 1
        if matched == 0:
            continue
        if matched >= 2:
            score += matched * 18
        if ql.startswith(("was ", "wie ", "wo ", "welche ", "warum ", "auf ", "unterschied", "qrh")):
            score += 25
        if score > best_score:
            best_score, best_idx = score, i
    return (best_idx if best_score >= min_score else -1), best_score

TEMPLATES = [
    "{q}",
    "Kurz gefragt: {q}",
    "Co-Pilot Status bitte: {q}",
    "Sag mir schnell: {q}",
    "Fuer das Logbuch und den Einsatz: {q}",
    "Im Funk- und Radarbetrieb gefragt: {q}",
    "Auf der Werkbank benoetige ich jetzt: {q}",
    "Pruefe bitte in der Datenbank: {q}",
    "Technisch exakt auf den Punkt gebracht: {q}",
    "Im Notfall oder Alltag wichtig zu wissen: {q}"
]

random.seed(202699)
TOTAL = 100000
hits = 0
sample_256 = list()
tts_word_hits, tts_word_total = 0, 0
missing_freq = dict()

for k in range(TOTAL):
    orig_idx = (k * 7919) % len(entries)
    orig_q, orig_a = entries[orig_idx]
    test_q = TEMPLATES[k % len(TEMPLATES)].format(q=orig_q)
    hit_idx, sc = fast_psp_search(test_q, min_score=55)
    if hit_idx >= 0 and (hit_idx == orig_idx or entries[hit_idx][1] == orig_a):
        hits += 1
        if k % 380 == 0 and len(sample_256) < 256:
            sample_256.append((test_q, entries[hit_idx][1]))
        if k % 20 == 0:
            for w in re.findall(r"[a-z]+", entries[hit_idx][1].lower()):
                if len(w) >= 3:
                    tts_word_total += 1
                    if w in avail_wavs:
                        tts_word_hits += 1
                    else:
                        missing_freq[w] = missing_freq.get(w, 0) + 1

# End-to-End Test auf RTX 2080 mit Falcon-H1-90M-v5
tok = AutoTokenizer.from_pretrained(MODEL_DIR, padding_side="left")
if tok.pad_token is None:
    tok.pad_token = tok.eos_token
mdl = AutoModelForCausalLM.from_pretrained(MODEL_DIR, dtype=torch.bfloat16, device_map="auto")
mdl.eval()

gen_ok = 0
for b in range(0, len(sample_256), 32):
    chunk = sample_256[b:b+32]
    pts = [tok.apply_chat_template([{"role": "user", "content": f"Info: {a[:145]} — {q}"}], tokenize=False, add_generation_prompt=True) for q, a in chunk]
    inp = tok(pts, return_tensors="pt", padding=True).to(mdl.device)
    with torch.no_grad():
        out = mdl.generate(**inp, max_new_tokens=50, do_sample=False, repetition_penalty=1.02, pad_token_id=tok.eos_token_id)
    in_len = inp["input_ids"].shape[1]
    for j in range(len(chunk)):
        ans = tok.decode(out[j][in_len:], skip_special_tokens=True).split("—")[0].strip()
        if len(ans) >= 16 and "http" not in ans.lower():
            gen_ok += 1

# Top-120 noch fehlende Woerter direkt per Edge-TTS HD nachvertonen
top_missing = [w for w, _ in sorted(missing_freq.items(), key=lambda x: -x[1])[:120]]
added_wavs = 0
if top_missing:
    sr, ch = 16000, 1
    ex_w = list(tts_dir.glob("*.wav"))
    if ex_w:
        try:
            with wave.open(str(ex_w[0]), "rb") as wf:
                sr, ch = wf.getframerate(), wf.getnchannels()
        except Exception:
            pass
    async def synth_missing():
        global added_wavs
        try:
            import edge_tts
        except ImportError:
            return
        sem = asyncio.Semaphore(6)
        async def one(word):
            global added_wavs
            async with sem:
                tmp_mp3 = f"/tmp/tts_100k_{word}.mp3"
                out_wav = tts_dir / f"{word}.wav"
                try:
                    await edge_tts.Communicate(word, "de-DE-KatjaNeural", rate="+5%").save(tmp_mp3)
                    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp_mp3, "-ar", str(sr), "-ac", str(ch), "-acodec", "pcm_s16le", str(out_wav)], check=True)
                    added_wavs += 1
                except Exception:
                    pass
                finally:
                    if os.path.exists(tmp_mp3):
                        os.remove(tmp_mp3)
        await asyncio.gather(*(one(w) for w in top_missing))
    asyncio.run(synth_missing())

dt = time.time() - t0
print("\n" + "=" * 74)
print(f"100.000-FRAGEN + RTX-2080-V5 + EDGE-TTS-HD GESAMTTEST ({dt:.1f} Sek.):")
print(f"  1. Wissensbank-Basis        : {len(entries)} gepruefte Fakten")
print(f"  2. 100.000-Fragen-Treffer   : {hits} / {TOTAL} ({100.0 * hits / TOTAL:.2f}%)")
print(f"  3. Falcon-H1-90M-v5 (256x)  : {gen_ok} / {len(sample_256)} ({100.0 * gen_ok / max(1, len(sample_256)):.2f}%)")
print(f"  4. Edge-TTS Wort-Abdeckung  : {tts_word_hits} / {max(1, tts_word_total)} ({100.0 * tts_word_hits / max(1, tts_word_total):.2f}%)")
print(f"  5. Edge-TTS HD Bestand      : {len(list(tts_dir.glob('*.wav')))} WAVs (+{added_wavs} neu generiert)")
print("=" * 74)
