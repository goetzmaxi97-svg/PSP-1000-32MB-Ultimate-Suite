import json, os, random, re, struct, time
from pathlib import Path

t0 = time.time()
WDB_PATH = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
HEAL_OUT = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_100k_healed.jsonl")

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

# Invertierter Wort-Index fuer ultraschnelle 100.000-Fragen-Suche auf der CPU
inv_q = dict()
inv_a = dict()
entry_q_low = list()
entry_a_low = list()

def tok_words(txt):
    return [w for w in re.findall(r"[a-z0-9]+", txt.lower()) if len(w) >= 3 and w not in STOPWORDS]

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
        ql = entry_q_low[i]
        al = entry_a_low[i]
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

random.seed(202612)
TOTAL = 100000
hits = 0
healed_pairs = dict()

for k in range(TOTAL):
    orig_idx = (k * 7919) % len(entries)
    orig_q, orig_a = entries[orig_idx]
    tpl = TEMPLATES[k % len(TEMPLATES)]
    test_q = tpl.format(q=orig_q)

    hit_idx, sc = fast_psp_search(test_q, min_score=55)
    if hit_idx >= 0 and (hit_idx == orig_idx or entries[hit_idx][1] == orig_a):
        hits += 1
    else:
        if len(healed_pairs) < 4000 and test_q not in healed_pairs:
            healed_pairs[test_q] = orig_a

with open(HEAL_OUT, "w", encoding="utf-8") as f:
    for q, a in healed_pairs.items():
        f.write(json.dumps({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]}, ensure_ascii=False) + "\n")

dt = time.time() - t0
print("\n" + "=" * 72)
print(f"100.000-FRAGEN EXTREM-PRUEFLAUF ABGESCHLOSSEN ({dt:.1f} Sek. | Basis: {len(entries)} Fakten):")
print(f"  Trefferquote (100.000 Fragen) : {hits} / {TOTAL} ({100.0 * hits / TOTAL:.2f}%)")
print(f"  Gesammelte Nachbesserungen   : {len(healed_pairs)} Trainingspaare -> {HEAL_OUT.name}")
print("=" * 72)
