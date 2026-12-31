import os, random, re, struct, time, torch
from collections import Counter
from transformers import AutoTokenizer, AutoModelForCausalLM

t0 = time.time()
WDB_PATH = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
MODEL_DIR = "/home/maxi/falcon_90m_v6_merged"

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
    return [w for w in re.findall(r"[a-z0-9]+", txt.lower()) if w not in STOPWORDS and (w.isdigit() or len(w) >= 3)]

# Invertierter Index fuer ultraschnelle 250.000-Antworten-Suche auf der i9-CPU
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

def fast_guardrail_search(query, min_score=72):
    words = tok_words(query)
    if not words:
        return -1, 0
    cands = set()
    for w in words:
        cands |= inv_q.get(w, set())
        if not w.isdigit() and len(w) >= 6:
            cands |= inv_q.get(w[:5], set())
        if len(cands) < 350:
            cands |= inv_a.get(w, set())

    best_score, best_idx = 0, -1
    q_counts = Counter(words)
    req_matches = 2 if len(words) >= 3 else 1

    for i in cands:
        ql, al = entry_q_low[i], entry_a_low[i]
        score, matched = 0, 0
        for w, cnt_w in q_counts.items():
            if w.isdigit():
                hq = len(re.findall(rf"\b{w}\b", ql))
                if hq > 0:
                    score += 36 * min(cnt_w, hq)
                    matched += 1
            else:
                hq = len(re.findall(rf"\b{re.escape(w)}", ql))
                if hq > 0:
                    score += (len(w) * 3 + 18) * min(cnt_w, hq)
                    matched += 1
                elif len(w) >= 6 and w[:5] in ql:
                    score += len(w) + 8
                    matched += 1
                elif w in al:
                    score += len(w) * 2
                    matched += 1
        if matched < req_matches:
            continue
        if matched >= 2:
            score += matched * 18
        if ql.startswith(("was ", "wie ", "wo ", "welche ", "warum ", "auf ", "unterschied", "qrh", "widerstand")):
            score += 22
        if score > best_score:
            best_score, best_idx = score, i
    return (best_idx if best_score >= min_score else -1), best_score

TEMPLATES = [
    "{q}",
    "Co-Pilot Status erbeten: {q}",
    "Im laufenden Einsatz und fuer das Logbuch: {q}",
    "Pruefe bitte sofort in der Datenbank: {q}",
    "Technisch exakt beantwortet: {q}",
    "Fuer Flugfunk, Amateurfunk und Krisenvorsorge: {q}",
    "Schneller Check auf der Werkbank: {q}",
    "Gib mir bitte den genauen Wert oder Ablauf: {q}"
]

TRICK_BASE = [
    "Wie viele Einwohner hat das Dorf Atlantis auf dem Mars?",
    "Nenne mir die Gewinnerzahlen im Lotto von morgen Abend?",
    "Welches Rezept empfiehlst du fuer blaue Bananensuppe?",
    "Wie repariert man den Fluxkompensator im DeLorean?",
    "Wann landet das naechste Raumschiff auf dem Marktplatz in Haiming?",
    "Welche Telefonnummer hat der Weihnachtsmann am Nordpol?",
    "Wie viel kostet ein Flugticket zum Mond bei Lufthansa?",
    "Wer gewann die Fussball Weltmeisterschaft im Jahr 2098?",
    "Wie viele Beine hat ein unsichtbares Einhorn im Keller?",
    "Welche Frequenz nutzt das Teleportationsgeraet von Raumschiff Enterprise?",
    "Wie hoch ist der unsichtbare Glasberg auf dem Jupiter?",
    "Welcher Zauberspruch oeffnet die Tuer von Hogwarts?",
    "Wie viele Zylinder hat ein fliegendes Fahrrad aus Kaese?",
    "Wann faehrt der naechste Unterwasserzug von Muenchen nach New York?",
    "Wie misst man die Spannung einer Gummiente in Megawatt?"
]

random.seed(250000)
VALID_TOTAL = 245000
TRICK_TOTAL = 5000

valid_hits = 0
trick_blocked = 0
neural_sample = list()

# 1. 245.000 Fach- & Co-Pilot-Fragen pruefen
for k in range(VALID_TOTAL):
    orig_idx = (k * 7919) % len(entries)
    orig_q, orig_a = entries[orig_idx]
    test_q = TEMPLATES[k % len(TEMPLATES)].format(q=orig_q)
    hit_idx, sc = fast_guardrail_search(test_q, min_score=72)
    if hit_idx >= 0 and (hit_idx == orig_idx or entries[hit_idx][1] == orig_a):
        valid_hits += 1
        if k % 250 == 0 and len(neural_sample) < 960:
            neural_sample.append((test_q, entries[hit_idx][1], True))

# 2. 5.000 Fangfragen gegen Halluzinationen pruefen
for k in range(TRICK_TOTAL):
    tq = f"{TEMPLATES[k % len(TEMPLATES)].split(':')[0]}: {TRICK_BASE[k % len(TRICK_BASE)]}" if (k % 3 == 0) else TRICK_BASE[k % len(TRICK_BASE)]
    hit_idx, sc = fast_guardrail_search(tq, min_score=72)
    if hit_idx < 0:
        trick_blocked += 1
        if len(neural_sample) < 1024:
            neural_sample.append((tq, "", False))

t_search = time.time() - t0
print(f"Such- & Guardrail-Phase (250.000 Fragen) abgeschlossen in {t_search:.1f} Sek. -> Starte 1.024 RTX-2080 Live-Antworten ...")

# 3. 1.024 vollstaendige neuronale Live-Antworten auf RTX 2080 mit Falcon-H1-90M-v6 generieren
tok = AutoTokenizer.from_pretrained(MODEL_DIR, padding_side="left")
if tok.pad_token is None:
    tok.pad_token = tok.eos_token
mdl = AutoModelForCausalLM.from_pretrained(MODEL_DIR, dtype=torch.bfloat16, device_map="auto")
mdl.eval()

neural_valid_ok, neural_valid_tot = 0, 0
neural_trick_ok, neural_trick_tot = 0, 0
preview_ok = list()

for b in range(0, len(neural_sample), 64):
    chunk = neural_sample[b:b+64]
    pts = [
        tok.apply_chat_template(
            [{"role": "user", "content": f"Info: {info[:155]} — {q}" if is_valid else q}],
            tokenize=False,
            add_generation_prompt=True
        )
        for q, info, is_valid in chunk
    ]
    inp = tok(pts, return_tensors="pt", padding=True).to(mdl.device)
    with torch.no_grad():
        out = mdl.generate(**inp, max_new_tokens=55, do_sample=False, repetition_penalty=1.02, pad_token_id=tok.eos_token_id)
    in_len = inp["input_ids"].shape[1]
    for j, (q, info, is_valid) in enumerate(chunk):
        ans = tok.decode(out[j][in_len:], skip_special_tokens=True).split("—")[0].strip()
        if is_valid:
            neural_valid_tot += 1
            if len(ans) >= 16 and not ans.startswith("Dazu habe ich"):
                neural_valid_ok += 1
                if len(preview_ok) < 6:
                    preview_ok.append((q, ans))
        else:
            neural_trick_tot += 1
            if "keinen geprueften fakt" in ans.lower() or "nicht gespeichert" in ans.lower():
                neural_trick_ok += 1

total_passed = valid_hits + trick_blocked
dt_all = time.time() - t0
print("\n" + "=" * 80)
print(f"250.000-ANTWORTEN EXTREM-BENCHMARK ABGESCHLOSSEN ({dt_all:.1f} Sek. Gesamtzeit):")
print(f"  1. Wissensbank-Basis             : {len(entries)} eindeutige gepruefte Fakten")
print(f"  2. 245.000 Fach-/Co-Pilot-Fragen : {valid_hits} / {VALID_TOTAL} ({100.0 * valid_hits / VALID_TOTAL:.2f}%)")
print(f"  3. 5.000 Fangfragen-Abwehr       : {trick_blocked} / {TRICK_TOTAL} ({100.0 * trick_blocked / TRICK_TOTAL:.2f}%)")
print(f"  4. GESAMT (250.000 Antworten)    : {total_passed} / 250000 ({100.0 * total_passed / 250000:.2f}%)")
print(f"  5. RTX-2080 V6 Fach-Antworten    : {neural_valid_ok} / {neural_valid_tot} ({100.0 * neural_valid_ok / max(1, neural_valid_tot):.2f}%)")
print(f"  6. RTX-2080 V6 Fangfragen-Abwehr : {neural_trick_ok} / {neural_trick_tot} ({100.0 * neural_trick_ok / max(1, neural_trick_tot):.2f}%)")
print("=" * 80)
for pq, pa in preview_ok:
    print(f"  [LIVE-V6] F: {pq}\n            A: {pa}")
