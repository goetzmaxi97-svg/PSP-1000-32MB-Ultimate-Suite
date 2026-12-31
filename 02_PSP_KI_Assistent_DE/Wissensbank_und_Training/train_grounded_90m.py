import json, os, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

MODEL_ID = "tiiuae/Falcon-H1-Tiny-90M-Instruct"
MERGED_DIR = Path.home() / "falcon_90m_grounded_merged"
OUT_FHQ4 = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/model.fhq4"

tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

# Grounded Q&A Paare: Modell lernt, den mitgegebenen Fakt logisch & sauber auf Deutsch zu formulieren!
GROUNDED_QA = [
    ("Info: Ich bin dein lokaler deutscher KI-Assistent auf der PSP-1000 mit Wissensbank, Funkrechner, Morse-Generator und Sprachausgabe. — Was kannst du?",
     "Ich bin dein lokaler deutscher KI-Assistent auf der PSP-1000. Ich beantworte deine Fragen, rechne Funk- und Technikwerte aus, generiere Code und lese alles auf Deutsch vor."),
    ("Info: Ein Transistor ist ein elektronisches Halbleiterbauteil, das schwache Signale verstaerkt oder als schneller Schalter arbeitet. — Was ist ein Transistor?",
     "Ein Transistor ist ein Halbleiterbauteil in der Elektronik, das schwache elektrische Signale verstaerkt oder als schneller Schalter dient."),
    ("Info: Ein Kondensator speichert elektrische Ladung kurzzeitig in einem elektrischen Feld und glaettet Spannungen. — Was macht ein Kondensator?",
     "Ein Kondensator speichert elektrische Ladung in einem elektrischen Feld und glaettet dadurch Spannungsschwankungen."),
    ("Info: Eine Spule ist ein aufgewickelter Draht, der bei Stromfluss ein Magnetfeld erzeugt und Wechselstrom daempft. — Was ist eine Spule?",
     "Eine Spule besteht aus aufgewickeltem Draht, der bei Stromfluss ein Magnetfeld aufbaut und hochfrequenten Wechselstrom bremst."),
    ("Info: Die Erdanziehungskraft zieht alle Massen zum Erdmittelpunkt. — Warum faellt ein Apfel nach unten?",
     "Ein Apfel faellt nach unten, weil ihn die Erdanziehungskraft in Richtung Erdmittelpunkt zieht."),
    ("Info: Die Erdatmosphaere streut das kurzwellige blaue Sonnenlicht besonders stark. — Warum ist der Himmel tagsueber blau?",
     "Tagsueber erscheint der Himmel blau, weil die Luftmolekuele der Erdatmosphaere das kurzwellige blaue Sonnenlicht stark streuen."),
    ("Info: QTH ist der internationale Q-Code im Amateurfunk fuer den eigenen geografischen Standort. — Was bedeutet QTH im Amateurfunk?",
     "Im Amateurfunk steht der Q-Code QTH fuer den eigenen geografischen Standort einer Funkstation."),
    ("Info: Die Sony PSP-1000 besitzt 32 MB Hauptspeicher und 2 MB EDRAM. — Wie viel Arbeitsspeicher hat die PSP-1000?",
     "Die Sony PSP-1000 verfuegt ueber 32 Megabyte Hauptspeicher sowie 2 Megabyte schnelles EDRAM fuer die Grafik."),
    ("Info: Bei 100 Grad Celsius unter Normaldruck siedet Wasser und wird zu Wasserdampf. — Was passiert wenn Wasser 100 Grad erreicht?",
     "Unter Normaldruck beginnt Wasser bei 100 Grad Celsius zu kochen und geht in gasfoermigen Wasserdampf ueber."),
    ("Info: Die Ionosphaere reflektiert Kurzwellen zurueck zur Erde und ermoeglicht weltweite Funkverbindungen. — Was ist die Ionosphaere?",
     "Die Ionosphaere ist eine elektrisch geladene Schicht der oberen Atmosphaere, die Kurzwellen zur Erde zurueckwirft und weltweiten Funk ermoeglicht.")
]

rows = []
for u, a in GROUNDED_QA:
    for _ in range(18):
        rows.append({"messages": [{"role": "user", "content": u}, {"role": "assistant", "content": a}]})

enc_rows = []
for r in rows:
    txt = tokenizer.apply_chat_template(r["messages"], tokenize=False, add_generation_prompt=False)
    enc = tokenizer(txt, truncation=True, max_length=144)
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
        output_dir=str(Path.home() / "falcon_grounded_out"),
        num_train_epochs=4,
        per_device_train_batch_size=16,
        learning_rate=8e-5,
        lr_scheduler_type="cosine",
        warmup_steps=5,
        logging_steps=10,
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

print("\n=== LIVE-TEST GROUNDED 90M ===")
merged.eval()
for u, _ in GROUNDED_QA[:6]:
    pt = tokenizer.apply_chat_template([{"role": "user", "content": u}], tokenize=False, add_generation_prompt=True)
    inp = tokenizer(pt, return_tensors="pt").to(merged.device)
    with torch.no_grad():
        out = merged.generate(**inp, max_new_tokens=48, do_sample=False, repetition_penalty=1.15, pad_token_id=tokenizer.eos_token_id)
    ans = tokenizer.decode(out[0][inp["input_ids"].shape[1]:], skip_special_tokens=True).strip()
    print(f"F: {u.split('—')[-1].strip()}\nA: {ans}\n" + "-"*55)

os.makedirs(os.path.dirname(OUT_FHQ4), exist_ok=True)
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py", "--model-dir", str(MERGED_DIR), "--output", OUT_FHQ4], check=True)
shutil.copyfile(OUT_FHQ4, "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/model.fhq4")
print(f"FERTIG! Fakten-gebundenes 90M model.fhq4 exportiert ({os.path.getsize(OUT_FHQ4)/(1024*1024):.1f} MB)!")
