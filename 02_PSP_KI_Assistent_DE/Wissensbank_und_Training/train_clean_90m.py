import json, os, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

MODEL_ID = "tiiuae/Falcon-H1-Tiny-90M-Instruct"
TR_DIR = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training")
MERGED_DIR = Path.home() / "falcon_90m_clean_merged"

print(f"Lade frisches Basismodell {MODEL_ID} auf {torch.cuda.get_device_name(0)}...")
tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

CORE_QA = [
    ("Was kannst du?", "Ich bin dein lokaler deutscher KI-Assistent auf der Sony PSP-1000. Ich beantworte Fragen, rechne Technik- und Funkwerte, generiere Code und lese alles auf Deutsch vor."),
    ("Wer bist du?", "Ich bin dein Offline-Sprachmodell auf der Sony PSP-1000 und arbeite komplett ohne Internetverbindung."),
    ("Wie geht es dir?", "Mir geht es prima, danke! Meine PSP-Hardware und die deutsche Sprachausgabe sind einsatzbereit."),
    ("Was ist ein Transistor?", "Ein Transistor ist ein elektronisches Halbleiterbauteil, das elektrische Signale verstaerkt oder als schneller Schalter arbeitet."),
    ("Was macht ein Kondensator?", "Ein Kondensator speichert elektrische Ladung kurzzeitig in einem elektrischen Feld und glaettet Spannungen."),
    ("Erklaere mir kurz was eine Spule ist.", "Eine Spule ist ein aufgewickelter Draht, der bei Stromfluss ein Magnetfeld erzeugt und Wechselstrom daempft."),
    ("Wozu dient ein Widerstand?", "Ein elektrischer Widerstand begrenzt die Stromstaerke und teilt elektrische Spannungen in einer Schaltung auf."),
    ("Was ist der Unterschied zwischen Gleichstrom und Wechselstrom?", "Bei Gleichstrom fliesst der Strom immer in eine Richtung, waehrend Wechselstrom seine Richtung regelmaessig aendert."),
    ("Warum faellt ein Apfel nach unten?", "Ein Apfel faellt nach unten, weil die Erdanziehungskraft alle Massen zum Mittelpunkt der Erde zieht."),
    ("Warum ist der Himmel tagsueber blau?", "Der Himmel erscheint tagsueber blau, weil die Erdatmosphaere das kurzwellige blaue Sonnenlicht besonders stark streut."),
    ("Warum ist es nachts dunkel?", "Nachts ist es dunkel, weil sich unsere Seite der Erde von der Sonne wegdreht und kein direktes Sonnenlicht ankommt."),
    ("Was passiert wenn Wasser 100 Grad erreicht?", "Bei 100 Grad Celsius unter Normaldruck beginnt Wasser zu kochen und verdampft zu Wasserdampf."),
    ("Warum schwimmt Eis auf Wasser?", "Eis hat eine geringere Dichte als fluessiges Wasser, weil sich Wasser beim Gefrieren ausdehnt."),
    ("Was bedeutet QTH im Amateurfunk?", "QTH ist der internationale Q-Code im Amateurfunk und bezeichnet den eigenen geografischen Standort."),
    ("Was ist die Ionosphaere?", "Die Ionosphaere ist eine elektrisch geladene Schicht der oberen Atmosphaere, die Kurzwellen zur Erde reflektiert und weltweiten Funk ermoeglicht."),
    ("Was bedeutet SWR bei einer Antenne?", "Das Stehwellenverhaeltnis SWR zeigt an, wie gut Antenne und Funkgeraet aneinander angepasst sind; ideal ist ein Wert nahe 1,0."),
    ("Wie viel Arbeitsspeicher hat die PSP-1000?", "Die Sony PSP-1000 besitzt 32 Megabyte Hauptspeicher sowie 2 Megabyte schnelles EDRAM fuer die Grafik."),
    ("Welcher Prozessor steckt in der PSP-1000?", "In der PSP-1000 arbeitet ein MIPS R4000 Prozessor mit bis zu 333 Megahertz und einer Vektor-Einheit VFPU."),
    ("Warum hat die PSP kein natives WPA3?", "Der WLAN-Chip der PSP-1000 unterstuetzt hardwareseitig nur 802.11b mit WEP, WPA und WPA2, weshalb Router im Modus WPA2 plus WPA3 laufen sollten."),
    ("Erklaere mir kurz was eine KI ist.", "Eine Kuenstliche Intelligenz ist ein Computerprogramm, das aus Beispielen Muster lernt und dadurch Fragen beantworten kann.")
]

rows = []
# Kernwissen 10x gewichten fuer glasklare deutsche Grammatik & Fakten
for q, a in CORE_QA:
    for _ in range(10):
        rows.append({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]})

# Nur kurze, saubere deutsche Dialoge aus den Basis-Datensaetzen dazunehmen (ohne verrauschte Tabellen)
for jf in ["psp_basis_weltverstaendnis.jsonl", "psp_kurzfragen_v13.jsonl", "psp_dialog_v15.jsonl", "psp_praxis_v16.jsonl"]:
    jp = TR_DIR / jf
    if jp.exists():
        for line in open(jp, "r", encoding="utf-8"):
            try:
                msgs = json.loads(line).get("messages", [])
                if len(msgs) >= 2 and len(msgs[1]["content"]) <= 170 and "http" not in msgs[1]["content"]:
                    rows.append({"messages": msgs[:2]})
            except Exception:
                pass

print(f"Trainiere auf {len(rows)} handgeprueften deutschen Dialog-Paaren...")
enc_rows = []
for r in rows:
    txt = tokenizer.apply_chat_template(r["messages"], tokenize=False, add_generation_prompt=False)
    enc = tokenizer(txt, truncation=True, max_length=128)
    enc["labels"] = enc["input_ids"].copy()
    enc_rows.append(enc)

model = AutoModelForCausalLM.from_pretrained(MODEL_ID, torch_dtype=torch.bfloat16, device_map="auto")
model = get_peft_model(model, LoraConfig(
    r=16, lora_alpha=32,
    target_modules=["q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj", "in_proj"],
    lora_dropout=0.05, bias="none", task_type="CAUSAL_LM"
))

trainer = Trainer(
    model=model,
    args=TrainingArguments(
        output_dir=str(Path.home() / "falcon_clean_out"),
        num_train_epochs=3,
        per_device_train_batch_size=16,
        gradient_accumulation_steps=1,
        learning_rate=6e-5,
        lr_scheduler_type="cosine",
        warmup_steps=10,
        logging_steps=20,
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

print("\n=== LIVE-VERIFIKATION NACH SAUBEREM TRAINING ===")
merged.eval()
for q, _ in CORE_QA[:8]:
    pt = tokenizer.apply_chat_template([{"role": "user", "content": q}], tokenize=False, add_generation_prompt=True)
    inp = tokenizer(pt, return_tensors="pt").to(merged.device)
    with torch.no_grad():
        out = merged.generate(**inp, max_new_tokens=48, do_sample=False, repetition_penalty=1.15, pad_token_id=tokenizer.eos_token_id)
    ans = tokenizer.decode(out[0][inp["input_ids"].shape[1]:], skip_special_tokens=True).strip()
    print(f"F: {q}\nA: {ans}\n" + "-"*55)

out_fhq4 = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/model.fhq4"
os.makedirs(os.path.dirname(out_fhq4), exist_ok=True)
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py", "--model-dir", str(MERGED_DIR), "--output", out_fhq4], check=True)
shutil.copyfile(out_fhq4, "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/model.fhq4")
print(f"\nFERTIG! Sauberes model.fhq4 exportiert ({os.path.getsize(out_fhq4)/(1024*1024):.1f} MB)!")
