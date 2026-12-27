import json, os, random, re, subprocess
from datasets import load_dataset

desk = subprocess.check_output(["powershell.exe", "-NoProfile", "-Command", "[Environment]::GetFolderPath('Desktop')"]).decode().strip()
DESKTOP = subprocess.check_output(["wslpath", desk]).decode().strip()

SYS_PROMPT = "Du bist ein intelligenter, logisch denkender deutscher Offline-Assistent auf der Sony PSP. Antworte kurz, sachlich und fehlerfrei auf Deutsch."

samples = []

# 1. Bestehende Trainingsdaten aus Desktop oder PSP_MemoryStick_Fertig laden
for cand in [
    os.path.join(DESKTOP, "psp_master_finetune.jsonl"),
    os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "Trainingsdaten_PC", "psp_master_finetune.jsonl"),
    os.path.join(DESKTOP, "psp_weltwissen_105_qa.jsonl"),
    os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "Trainingsdaten_PC", "psp_weltwissen_105_qa.jsonl")
]:
    if os.path.exists(cand):
        with open(cand, "r", encoding="utf-8") as f:
            for line in f:
                samples.append(json.loads(line))
        print(f"Geladen: {cand} ({len(samples)} Beispiele)")
        break

# 2. bbunzeck/babylm-german streamen & saubere Klexikon/Wissens-Saetze herausfiltern
print("Lade und filtere bbunzeck/babylm-german (nur saubere Wissens-Saetze)...")
ds = load_dataset("bbunzeck/babylm-german", split="train", streaming=True)

bad_tokens = ("xxx", "mhm", "äh", "nö", "ne?", "gell", "haha", "http", "@", "  ")
babylm_added = 0

for row in ds:
    txt = row.get("text", "").strip()
    if len(txt) < 65 or len(txt) > 210:
        continue
    if not txt[0].isupper() or txt[-1] != ".":
        continue
    low = txt.lower()
    if any(b in low for b in bad_tokens):
        continue
    words = txt.split()
    if len(words) < 9 or len(words) > 32:
        continue

    topic_hint = re.sub(r"[^A-Za-zÄÖÜäöüß0-9 ]", "", " ".join(words[:3]))
    samples.append({
        "messages": [
            {"role": "system", "content": SYS_PROMPT},
            {"role": "user", "content": f"Erklaere mir kurz etwas ueber {topic_hint}."},
            {"role": "assistant", "content": txt}
        ]
    })
    babylm_added += 1
    if babylm_added >= 1500:
        break

print(f"Saubere Wissens-Saetze aus babylm-german hinzugefuegt: {babylm_added}")

random.seed(42)
random.shuffle(samples)

out_jsonl = os.path.join(DESKTOP, "psp_master_babylm_finetune.jsonl")
with open(out_jsonl, "w", encoding="utf-8") as out_f:
    for s in samples:
        out_f.write(json.dumps(s, ensure_ascii=False) + "\n")

if os.path.isdir(os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "Trainingsdaten_PC")):
    with open(os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "Trainingsdaten_PC", "psp_master_babylm_finetune.jsonl"), "w", encoding="utf-8") as out_f2:
        for s in samples:
            out_f2.write(json.dumps(s, ensure_ascii=False) + "\n")

print(f"Neuer Gesamt-Datensatz gespeichert: {out_jsonl} ({len(samples)} Beispiele)")
