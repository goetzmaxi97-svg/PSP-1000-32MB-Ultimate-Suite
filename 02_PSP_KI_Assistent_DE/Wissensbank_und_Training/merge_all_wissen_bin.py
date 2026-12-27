import json, os, re, struct, subprocess

desk = subprocess.check_output(["powershell.exe", "-NoProfile", "-Command", "[Environment]::GetFolderPath('Desktop')"]).decode().strip()
DESKTOP = subprocess.check_output(["wslpath", desk]).decode().strip()
GAME_DIR = os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "PSP", "GAME", "PSP-KI-Assistent-DE")
os.makedirs(GAME_DIR, exist_ok=True)

search_dirs = [
    DESKTOP,
    os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "Trainingsdaten_PC"),
    "/mnt/c/PSP_AI/LLMPSP/datasets"
]

seen_answers = set()
merged_entries = []

def make_keywords(q_text, a_text):
    raw = f"{q_text} {a_text[:45]}".lower()
    raw = (raw.replace("ä","ae").replace("ö","oe").replace("ü","ue")
              .replace("Ä","ae").replace("Ö","oe").replace("Ü","ue").replace("ß","ss"))
    words = [w for w in re.findall(r"[a-z0-9]+", raw) if len(w) >= 3]
    uniq = []
    for w in words:
        if w not in uniq:
            uniq.append(w)
    return " ".join(uniq)[:63]

target_files = [
    "psp_weltwissen_16_module.jsonl",
    "psp_weltwissen_finetune.jsonl",
    "psp_basis_weltverstaendnis.jsonl",
    "psp_weltwissen_105_qa.jsonl"
]

for d in search_dirs:
    if not os.path.isdir(d):
        continue
    for fn in target_files:
        fp = os.path.join(d, fn)
        if not os.path.exists(fp):
            continue
        before = len(merged_entries)
        with open(fp, "r", encoding="utf-8") as f:
            for line in f:
                try:
                    msgs = json.loads(line)["messages"]
                    q = msgs[-2]["content"].strip()
                    a = msgs[-1]["content"].strip()
                    if q.startswith("Fakt:"):
                        continue
                    norm_a = a.lower()
                    if norm_a not in seen_answers and 12 <= len(a) <= 320:
                        seen_answers.add(norm_a)
                        keys = make_keywords(q, a)
                        merged_entries.append((keys, a))
                except Exception:
                    pass
        if len(merged_entries) > before:
            print(f"Eingelesen aus {fn}: +{len(merged_entries) - before} Eintraege")

wdb_path = os.path.join(GAME_DIR, "wissen.bin")
hdr_size = 8 + len(merged_entries) * 72
cur_off = hdr_size

with open(wdb_path, "wb") as out:
    out.write(struct.pack("<4sI", b"WDB1", len(merged_entries)))
    encoded = []
    for keys, ans in merged_entries:
        tb = ans.encode("utf-8")
        encoded.append(tb)
        kb = keys.encode("ascii", errors="ignore")[:63].ljust(64, b"\x00")
        out.write(struct.pack("<64sII", kb, cur_off, len(tb)))
        cur_off += len(tb)
    for tb in encoded:
        out.write(tb)

with open(os.path.join(DESKTOP, "wissen.bin"), "wb") as out2:
    with open(wdb_path, "rb") as src:
        out2.write(src.read())

print(f"FERTIG! Vereinte Gesamt-wissen.bin erstellt: {len(merged_entries)} eindeutige Wissens-Eintraege ({os.path.getsize(wdb_path)//1024} KB)")
