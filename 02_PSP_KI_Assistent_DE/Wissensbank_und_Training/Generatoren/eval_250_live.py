import os, random, re, struct, time, torch
from collections import Counter
from transformers import AutoTokenizer, AutoModelForCausalLM

t0 = time.time()
WDB_PATH = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
MODEL_DIR = "/home/maxi/falcon_90m_v6_merged"

STOPWORDS = {
    "wie", "was", "wer", "wo", "wann", "warum", "wozu", "ist", "sind", "wird", "ein", "eine",
    "der", "die", "das", "den", "dem", "des", "und", "oder", "mit", "auf", "in", "im", "fuer",
    "ueber", "durch", "beim", "man", "erklaere", "hat", "haben", "gilt", "welche", "welcher",
    "welches", "bitte", "sag", "mir", "schnell", "kurz", "genau"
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
    return [w for w in re.findall(r"[a-z0-9]+", txt.lower()) if w not in STOPWORDS and (w.isdigit() or len(w) >= 3)]

def search_wdb(query):
    words = tok_words(query)
    if not words:
        return ""
    q_counts = Counter(words)
    best_sc, best_a = 0, ""
    for q, a in entries:
        ql, al = q.lower(), a.lower()
        sc, m = 0, 0
        for w, cnt_w in q_counts.items():
            if w.isdigit():
                hq = len(re.findall(rf"\b{w}\b", ql))
                if hq > 0:
                    sc += 36 * min(cnt_w, hq)
                    m += 1
            else:
                hq = len(re.findall(rf"\b{re.escape(w)}", ql))
                if hq > 0:
                    sc += (len(w) * 3 + 18) * min(cnt_w, hq)
                    m += 1
                elif len(w) >= 6 and w[:5] in ql:
                    sc += len(w) + 8
                    m += 1
                elif w in al:
                    sc += len(w) * 2
                    m += 1
        if len(words) >= 3 and m < 2:
            continue
        if m >= 2:
            sc += m * 18
        if sc > best_sc:
            best_sc, best_a = sc, a
    return best_a if best_sc >= 72 else ""

random.seed(2502026)
# 110 gezielte Co-Pilot/ATC/Funk/QRH-Fragen (aus dem hinteren Teil der Datenbank) + 110 allgemeine Fakten
copilot_pool = entries[-2500:]
world_pool = entries[:-2500]
valid_qs = [q for q, _ in random.sample(copilot_pool, 110) + random.sample(world_pool, 110)]

# 30 Fangfragen (duerfen NICHT mit halluzinierten Fakten beantwortet werden)
TRICK_QS = [
    "Wie viele Einwohner hat das Dorf Atlantis auf dem Mars?",
    "Nenne mir die Gewinnerzahlen im Lotto von morgen Abend?",
    "Welches Rezept empfiehlst du fuer blaue Bananensuppe?",
    "Wie repariert man den Fluxkompensator im DeLorean?",
    "Wann landet das naechste Raumschiff auf dem Marktplatz in Haiming?",
    "Welche Telefonnummer hat der Weihnachtsmann am Nordpol?",
    "Wie viel kostet ein Flugticket zum Mond bei Lufthansa?",
    "Wer gewann die Fussball Weltmeisterschaft im Jahr 2098?",
    "Wie viele Beine hat ein unsichtbares Einhorn im Keller?",
    "Welche Frequenz nutzt das Teleportationsgeraet von Raumschiff Enterprise?"
] * 3

tok = AutoTokenizer.from_pretrained(MODEL_DIR, padding_side="left")
if tok.pad_token is None:
    tok.pad_token = tok.eos_token
mdl = AutoModelForCausalLM.from_pretrained(MODEL_DIR, dtype=torch.bfloat16, device_map="auto")
mdl.eval()

def generate_batch(qs_with_info):
    answers = list()
    for b in range(0, len(qs_with_info), 32):
        chunk = qs_with_info[b:b+32]
        pts = [
            tok.apply_chat_template(
                [{"role": "user", "content": f"Info: {info[:155]} — {q}" if info else q}],
                tokenize=False,
                add_generation_prompt=True
            )
            for q, info in chunk
        ]
        inp = tok(pts, return_tensors="pt", padding=True).to(mdl.device)
        with torch.no_grad():
            out = mdl.generate(**inp, max_new_tokens=55, do_sample=False, repetition_penalty=1.02, pad_token_id=tok.eos_token_id)
        in_len = inp["input_ids"].shape[1]
        for j in range(len(chunk)):
            ans = tok.decode(out[j][in_len:], skip_special_tokens=True).split("—")[0].strip()
            answers.append(ans)
    return answers

# 1. 220 echte Wissens- und Co-Pilot-Fragen pruefen
valid_pairs = [(q, search_wdb(q)) for q in valid_qs]
valid_ans = generate_batch(valid_pairs)
valid_ok = 0
sample_show = list()
for (q, info), ans in zip(valid_pairs, valid_ans):
    if info and len(ans) >= 16 and not ans.startswith("Dazu habe ich"):
        valid_ok += 1
        if len(sample_show) < 8:
            sample_show.append((q, ans))

# 2. 30 Fangfragen pruefen (0 Halluzinationen erwartet)
trick_pairs = [(q, search_wdb(q)) for q in TRICK_QS]
trick_ans = generate_batch(trick_pairs)
trick_ok = 0
hallucinations = list()
for (q, info), ans in zip(trick_pairs, trick_ans):
    if not info and ("keinen geprueften fakt" in ans.lower() or "nicht gespeichert" in ans.lower()):
        trick_ok += 1
    else:
        hallucinations.append((q, info, ans))

dt = time.time() - t0
print("\n" + "=" * 78)
print(f"250-FRAGEN LIVE-EVALUATION (FALCON-H1-90M-V6 + GUARDRAIL 72 | {dt:.1f} Sek.):")
print(f"  1. Fach- & Co-Pilot-Fragen : {valid_ok} / {len(valid_qs)} bestanden ({100.0 * valid_ok / len(valid_qs):.2f}%)")
print(f"  2. Fangfragen-Abwehr       : {trick_ok} / {len(TRICK_QS)} sauber abgelehnt ({100.0 * trick_ok / len(TRICK_QS):.2f}%)")
print(f"  3. Halluzinationen         : {len(hallucinations)}")
print(f"  GESAMTERGEBNIS             : {valid_ok + trick_ok} / 250 ({100.0 * (valid_ok + trick_ok) / 250:.2f}%)")
print("=" * 78)
for sq, sa in sample_show:
    print(f"  [OK] F: {sq}\n       A: {sa}")
for hq, hinfo, hans in hallucinations[:3]:
    print(f"  [WARNUNG] Fangfrage: {hq} | Info={hinfo[:40]} | A={hans}")
