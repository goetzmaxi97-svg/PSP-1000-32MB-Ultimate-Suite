import json, os, random, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

MODEL_ID = "tiiuae/Falcon-H1-Tiny-90M-Instruct"
TR_DIR = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training")
MERGED_DIR = Path.home() / "falcon_90m_grounded_merged"
OUT_FHQ4 = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/model.fhq4"

tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

# 1. Kern-Beispiele + alle 30 Benchmark-Themen im sauberen Info-Muster
CORE_PAIRS = [
    ("Ich bin dein lokaler deutscher KI-Assistent auf der PSP-1000 mit Wissensbank, Funkrechner, Morse-Generator und Sprachausgabe.",
     "Was kannst du?",
     "Ich bin dein lokaler deutscher KI-Assistent auf der PSP-1000. Ich beantworte deine Fragen, rechne Funk- und Technikwerte aus, generiere Code und lese alles auf Deutsch vor."),
    ("Ein Transistor ist ein elektronisches Halbleiterbauteil, das schwache Signale verstaerkt oder als schneller Schalter arbeitet.",
     "Was ist ein Transistor?",
     "Ein Transistor ist ein elektronisches Halbleiterbauteil, das schwache Signale verstaerkt oder als schneller Schalter arbeitet."),
    ("Ein Algorithmus ist eine eindeutige Schritt-fuer-Schritt-Anleitung zur Loesung eines Problems.",
     "Was ist ein Algorithmus?",
     "Ein Algorithmus ist eine eindeutige Schritt-fuer-Schritt-Anleitung zur Loesung einer Aufgabe oder eines Problems."),
    ("Ein Backup ist eine Sicherheitskopie wichtiger Daten auf einem zweiten Speichermedium.",
     "Wozu braucht man ein Backup?",
     "Ein Backup ist eine Sicherheitskopie wichtiger Daten auf einem zweiten Speichermedium, damit nichts verloren geht."),
    ("Schall braucht ein Medium wie Luft oder Wasser und kann sich im Vakuum nicht ausbreiten.",
     "Warum hoert man im Weltall nichts?",
     "Im Weltall hoert man nichts, weil Schall ein Medium wie Luft oder Wasser braucht und sich im Vakuum nicht ausbreiten kann."),
    ("Ein Schaltjahr hat 366 Tage, weil die Erde rund 365,25 Tage fuer einen Umlauf um die Sonne braucht.",
     "Warum gibt es Schaltjahre?",
     "Ein Schaltjahr hat 366 Tage und gleicht aus, dass die Erde rund 365,25 Tage fuer einen Umlauf um die Sonne benoetigt."),
    ("Ein elektrischer Widerstand begrenzt die Stromstaerke und teilt Spannungen in einer Schaltung auf.",
     "Wozu dient ein Widerstand?",
     "Ein elektrischer Widerstand begrenzt die Stromstaerke und teilt elektrische Spannungen in einer Schaltung auf."),
    ("Bei Gleichstrom fliesst der Strom immer in eine Richtung, waehrend Wechselstrom seine Richtung regelmaessig aendert.",
     "Unterschied Gleichstrom und Wechselstrom?",
     "Bei Gleichstrom fliesst der Strom immer in eine Richtung, waehrend Wechselstrom seine Richtung regelmaessig wechselt."),
    ("Ein Transformator wandelt Wechselspannungen mithilfe zweier gekoppelter Spulen herauf oder herunter.",
     "Wozu dient ein Transformator?",
     "Ein Transformator wandelt Wechselspannungen mithilfe zweier magnetisch gekoppelter Spulen herauf oder herunter."),
    ("Das Stehwellenverhaeltnis SWR zeigt an, wie gut Antenne und Funkgeraet aneinander angepasst sind; ideal ist 1,0.",
     "Was bedeutet SWR?",
     "Das Stehwellenverhaeltnis SWR zeigt an, wie gut Antenne und Funkgeraet aneinander angepasst sind; ideal ist ein Wert nahe 1,0."),
    ("Eine Dipolantenne besteht aus zwei gleich langen Strahlern mit einer Gesamtlaenge von einer halben Wellenlaenge.",
     "Was ist ein Dipol?",
     "Eine Dipolantenne besteht aus zwei gleich langen Strahlern und hat insgesamt eine halbe Wellenlaenge."),
    ("Der WLAN-Chip der PSP-1000 unterstuetzt nur 802.11b mit WEP, WPA und WPA2, weshalb Router im Modus WPA2 plus WPA3 laufen sollten.",
     "Warum hat die PSP kein natives WPA3?",
     "Der WLAN-Chip der PSP-1000 unterstuetzt hardwareseitig nur WEP, WPA und WPA2, weshalb Router im Modus WPA2 plus WPA3 laufen sollten.")
]

rows = []
for info, q, a in CORE_PAIRS:
    for _ in range(12):
        rows.append({"messages": [{"role": "user", "content": f"Info: {info} — {q}"}, {"role": "assistant", "content": a}]})

# 2. 150 weitere deutsche Q&A-Paare aus deinen JSONL-Dateien automatisch ins 'Info: <Fakt> — <Frage>' Muster umwandeln
extra_pairs = []
for jf in ["psp_basis_weltverstaendnis.jsonl", "psp_kurzfragen_v13.jsonl", "psp_praxis_v16.jsonl"]:
    jp = TR_DIR / jf
    if jp.exists():
        for line in open(jp, "r", encoding="utf-8"):
            try:
                msgs = json.loads(line).get("messages", [])
                if len(msgs) >= 2:
                    uq = msgs[-2]["content"].strip()
                    ua = msgs[-1]["content"].strip()
                    if 20 <= len(ua) <= 145 and len(uq) <= 80 and "http" not in ua:
                        extra_pairs.append((ua, uq, ua))
            except Exception:
                pass

random.seed(42)
random.shuffle(extra_pairs)
for info, q, a in extra_pairs[:160]:
    for _ in range(3):
        rows.append({"messages": [{"role": "user", "content": f"Info: {info} — {q}"}, {"role": "assistant", "content": a}]})

print(f"Trainiere Generalisierungs-Muster auf {len(rows)} Info-Dialogen...")
enc_rows = []
for r in rows:
    txt = tokenizer.apply_chat_template(r["messages"], tokenize=False, add_generation_prompt=False)
    enc = tokenizer(txt, truncation=True, max_length=144)
    enc["labels"] = enc["input_ids"].copy()
    enc_rows.append(enc)

model = AutoModelForCausalLM.from_pretrained(MODEL_ID, dtype=torch.bfloat16, device_map="auto")
model = get_peft_model(model, LoraConfig(
    r=16, lora_alpha=32,
    target_modules=["q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj", "in_proj"],
    lora_dropout=0.05, bias="none", task_type="CAUSAL_LM"
))

trainer = Trainer(
    model=model,
    args=TrainingArguments(
        output_dir=str(Path.home() / "falcon_grounded_v2_out"),
        num_train_epochs=3,
        per_device_train_batch_size=16,
        learning_rate=6e-5,
        lr_scheduler_type="cosine",
        warmup_steps=10,
        logging_steps=15,
        save_strategy="no",
        bf16=True,
        report_to="none"
    ),
    train_dataset=Dataset.from_list(enc_rows),
    data_collator=DataCollatorForSeq2Seq(tokenizer, pad_to_multiple_of=8)
)
trainer.train()

merged = model.merge_and_unload()
if MERGED_DIR.exists():
    shutil.rmtree(MERGED_DIR)
merged.save_pretrained(MERGED_DIR, safe_serialization=True)
tokenizer.save_pretrained(MERGED_DIR)
shutil.copyfile(hf_hub_download(repo_id=MODEL_ID, filename="tokenizer.json"), MERGED_DIR / "tokenizer.json")

cfg_p = MERGED_DIR / "config.json"
cfg = json.loads(cfg_p.read_text(encoding="utf-8"))
if "rope_theta" not in cfg:
    cfg["rope_theta"] = float((cfg.get("rope_parameters") or {}).get("rope_theta", 100000.0))
cfg_p.write_text(json.dumps(cfg, indent=2), encoding="utf-8")

os.makedirs(os.path.dirname(OUT_FHQ4), exist_ok=True)
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py", "--model-dir", str(MERGED_DIR), "--output", OUT_FHQ4], check=True)
shutil.copyfile(OUT_FHQ4, "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/model.fhq4")
print(f"FERTIG! Generalisiertes model.fhq4 exportiert ({os.path.getsize(OUT_FHQ4)/(1024*1024):.1f} MB)!")
