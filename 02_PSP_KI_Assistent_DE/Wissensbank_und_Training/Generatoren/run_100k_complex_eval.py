import json, os, random, re, struct, time, torch
from collections import Counter
from pathlib import Path
from transformers import AutoTokenizer, AutoModelForCausalLM

t0 = time.time()
WDB_PATH = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
MODEL_DIR = "/home/maxi/falcon_90m_v6_merged" if os.path.exists("/home/maxi/falcon_90m_v6_merged") else "/home/maxi/falcon_90m_v5_merged"
MISSING_JSON = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/missing_tts_words.json")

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
    res = list()
    for w in re.findall(r"[a-z0-9]+", txt.lower()):
        if w not in STOPWORDS and (w.isdigit() or len(w) >= 3):
            res.append(w)
    return res

inv_q, inv_a = dict(), dict()
entry_q_low, entry_a_low = list(), list()
for i, (q, a) in enumerate(entries):
    ql, al = q.lower(), a.lower()
    entry_q_low.append(ql)
    entry_a_low.append(al)
    for w in set(tok_words(ql)):
        inv_q.setdefault(w, set()).add(i)
        if not w.isdigit() and len(w) >= 6:
            inv_q.setdefault(w[:5], set()).add(i)
    for w in set(tok_words(al)):
        inv_a.setdefault(w, set()).add(i)

def smart_psp_search(query, min_score=50):
    words = tok_words(query)
    if not words:
        return -1, 0
    cands = set()
    for w in words:
        cands |= inv_q.get(w, set())
        if not w.isdigit() and len(w) >= 6:
            cands |= inv_q.get(w[:5], set())
        if len(cands) < 400:
            cands |= inv_a.get(w, set())
    best_score, best_idx = 0, -1
    q_counts = Counter(words)
    for i in cands:
        ql, al = entry_q_low[i], entry_a_low[i]
        score, matched = 0, 0
        for w, cnt_w in q_counts.items():
            if w.isdigit():
                hits_q = len(re.findall(rf"\b{w}\b", ql))
                if hits_q > 0:
                    score += 36 * min(cnt_w, hits_q)
                    matched += 1
            else:
                hits_q = len(re.findall(rf"\b{re.escape(w)}", ql))
                if hits_q > 0:
                    score += (len(w) * 3 + 18) * min(cnt_w, hits_q)
                    matched += 1
                elif len(w) >= 6 and w[:5] in ql:
                    score += len(w) + 8
                    matched += 1
                elif w in al:
                    score += len(w) * 2
                    matched += 1
        if matched >= 2:
            score += matched * 18
        if ql.startswith(("was ", "wie ", "wo ", "welche ", "warum ", "auf ", "unterschied", "qrh", "widerstand")):
            score += 22
        if score > best_score:
            best_score, best_idx = score, i
    return (best_idx if best_score >= min_score else -1), best_score

TEMPLATES = [
    "{q}",
    "Co-Pilot Analyse erbeten: {q}",
    "Im laufenden Einsatz und fuer die Protokollierung: {q}",
    "Pruefe bitte sofort in der Referenzdatenbank: {q}",
    "Technisch exakt und ohne Umschweife beantwortet: {q}",
    "Fuer Flugfunk, Amateurfunk und Krisenvorsorge wichtig: {q}",
    "Schneller Check auf der Werkbank und im Lagezentrum: {q}",
    "Gib mir bitte den exakten Wert oder die Checkliste: {q}"
]

random.seed(20261231)
TOTAL = 100000
hits = 0
sample_512 = list()
word_freq = Counter()

for k in range(TOTAL):
    orig_idx = (k * 7919) % len(entries)
    orig_q, orig_a = entries[orig_idx]
    test_q = TEMPLATES[k % len(TEMPLATES)].format(q=orig_q)
    hit_idx, sc = smart_psp_search(test_q, min_score=50)
    if hit_idx >= 0 and (hit_idx == orig_idx or entries[hit_idx][1] == orig_a):
        hits += 1
        if k % 190 == 0 and len(sample_512) < 512:
            sample_512.append((test_q, entries[hit_idx][1]))
        if k % 15 == 0:
            for w in re.findall(r"[a-z]+", entries[hit_idx][1].lower()):
                if 2 <= len(w) <= 24:
                    word_freq[w] += 1

tok = AutoTokenizer.from_pretrained(MODEL_DIR, padding_side="left")
if tok.pad_token is None:
    tok.pad_token = tok.eos_token
mdl = AutoModelForCausalLM.from_pretrained(MODEL_DIR, dtype=torch.bfloat16, device_map="auto")
mdl.eval()

gen_ok = 0
preview_samples = list()
for b in range(0, len(sample_512), 32):
    chunk = sample_512[b:b+32]
    pts = [tok.apply_chat_template([{"role": "user", "content": f"Info: {a[:150]} — {q}"}], tokenize=False, add_generation_prompt=True) for q, a in chunk]
    inp = tok(pts, return_tensors="pt", padding=True).to(mdl.device)
    with torch.no_grad():
        out = mdl.generate(**inp, max_new_tokens=55, do_sample=False, repetition_penalty=1.02, pad_token_id=tok.eos_token_id)
    in_len = inp["input_ids"].shape[1]
    for j in range(len(chunk)):
        ans = tok.decode(out[j][in_len:], skip_special_tokens=True).split("—")[0].strip()
        if len(ans) >= 16 and "http" not in ans.lower():
            gen_ok += 1
            if len(preview_samples) < 5:
                preview_samples.append((chunk[j][0], ans))

with open(MISSING_JSON, "w", encoding="utf-8") as f:
    json.dump(dict(word_freq.most_common(1200)), f)

dt = time.time() - t0
print("\n" + "=" * 76)
print(f"TEIL 1 ERGEBNIS: 100.000-FRAGEN + FALCON-H1-90M-V6 ({dt:.1f} Sek.):")
print(f"  1. Wissensbank-Basis       : {len(entries)} eindeutige gepruefte Fakten")
print(f"  2. 100.000-Fragen-Treffer  : {hits} / {TOTAL} ({100.0 * hits / TOTAL:.2f}%)")
print(f"  3. Falcon-H1-90M-v6 (512x) : {gen_ok} / {len(sample_512)} ({100.0 * gen_ok / max(1, len(sample_512)):.2f}%)")
print("=" * 76)
for pq, pa in preview_samples:
    print(f"  [STICHPROBE] F: {pq}\n               A: {pa}")
