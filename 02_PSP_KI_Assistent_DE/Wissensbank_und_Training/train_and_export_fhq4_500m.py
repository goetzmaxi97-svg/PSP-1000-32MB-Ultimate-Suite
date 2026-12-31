import glob, json, os, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

TRAIN_DIR = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
MASTER_JSON = os.path.join(TRAIN_DIR, "psp_all_v2_to_v25_master.jsonl")
OUT_FHQ4 = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/model_500m.fhq4"
MODEL_ID = "tiiuae/Falcon-H1-0.5B-Instruct"
MERGED_DIR = Path.home() / "falcon_500m_de_merged"

# 1. Alle v2..v25 Datensaetze zusammenfuehren
seen, raw_lines = set(), []
for fp in sorted(glob.glob(os.path.join(TRAIN_DIR, "psp_*.jsonl"))):
    if "babylm" in fp or "master" in fp or "funk_wiki" in fp: continue
    for line in open(fp, encoding="utf-8"):
        obj = json.loads(line)
        msgs = obj.get("messages", [])
        if len(msgs) < 3: continue
        q, a = msgs[1].get("content", ""), msgs[2].get("content", "")
        if any(b in a for b in ["Marieke", "Max weiß", "Leo, das ist", "einsperren"]): continue
        if q not in seen:
            seen.add(q)
            raw_lines.append(obj)

with open(MASTER_JSON, "w", encoding="utf-8") as f:
    for obj in raw_lines:
        f.write(json.dumps(obj, ensure_ascii=False) + "\n")
print(f"Master-Datensatz v2..v25 bereit: {len(raw_lines)} Dialoge!")

# 2. Falcon-H1-0.5B-Instruct laden & LoRA konfigurieren
print(f"Lade {MODEL_ID} auf {torch.cuda.get_device_name(0) if torch.cuda.is_available() else 'CPU'}...")
tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

model = AutoModelForCausalLM.from_pretrained(
    MODEL_ID,
    torch_dtype=torch.bfloat16 if torch.cuda.is_available() else torch.float32,
    device_map="auto"
)
model.enable_input_require_grads()

lora_cfg = LoraConfig(
    r=16,
    lora_alpha=32,
    target_modules=["q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj", "in_proj"],
    lora_dropout=0.05,
    bias="none",
    task_type="CAUSAL_LM"
)
model = get_peft_model(model, lora_cfg)

rows = []
for obj in raw_lines:
    text = tokenizer.apply_chat_template(obj["messages"], tokenize=False, add_generation_prompt=False)
    enc = tokenizer(text, truncation=True, max_length=160)
    enc["labels"] = enc["input_ids"].copy()
    rows.append(enc)

ds = Dataset.from_list(rows)
args = TrainingArguments(
    output_dir=str(Path.home() / "falcon_500m_lora_out"),
    num_train_epochs=2,
    per_device_train_batch_size=4,
    gradient_accumulation_steps=8,
    gradient_checkpointing=True,
    learning_rate=6e-5,
    lr_scheduler_type="cosine",
    warmup_steps=10,
    logging_steps=15,
    save_strategy="no",
    bf16=torch.cuda.is_available(),
    report_to="none"
)

trainer = Trainer(
    model=model,
    args=args,
    train_dataset=ds,
    data_collator=DataCollatorForSeq2Seq(tokenizer, pad_to_multiple_of=8)
)

print("Starte GPU-Finetuning fuer Falcon-H1-0.5B-Instruct (500M)...")
trainer.train()

print("Verschmelze 500M-Gewichte & stelle Tokenizer wieder her...")
merged = model.merge_and_unload()
if MERGED_DIR.exists():
    shutil.rmtree(MERGED_DIR)
merged.save_pretrained(MERGED_DIR, safe_serialization=True)
tokenizer.save_pretrained(MERGED_DIR)

orig_tok = hf_hub_download(repo_id=MODEL_ID, filename="tokenizer.json")
shutil.copyfile(orig_tok, MERGED_DIR / "tokenizer.json")

# rope_theta fuer convert_falcon_h1.py absichern
cfg_p = MERGED_DIR / "config.json"
cfg = json.loads(cfg_p.read_text(encoding="utf-8"))
if "rope_theta" not in cfg:
    rp = cfg.get("rope_parameters") or cfg.get("rope_scaling") or {}
    cfg["rope_theta"] = rp.get("rope_theta", 100000.0)
cfg_p.write_text(json.dumps(cfg, indent=2), encoding="utf-8")


print("\n=== LIVE-VERIFIKATION FALCON-H1-0.5B (500M) ===")
merged.eval()
for q in ["Was kannst du?", "Was ist ein Transistor?", "Warum faellt ein Apfel nach unten?", "Warum ist der Himmel tagsueber blau?", "Was bedeutet QTH im Amateurfunk?", "Wie viel Arbeitsspeicher hat die PSP-1000?"]:
    pt = tokenizer.apply_chat_template([{"role": "user", "content": q}], tokenize=False, add_generation_prompt=True)
    inp = tokenizer(pt, return_tensors="pt").to(merged.device)
    with torch.no_grad():
        out = merged.generate(**inp, max_new_tokens=48, do_sample=False, repetition_penalty=1.15, pad_token_id=tokenizer.eos_token_id)
    ans = tokenizer.decode(out[0][inp["input_ids"].shape[1]:], skip_special_tokens=True).strip()
    print(f"F: {q}\nA: {ans}\n" + "-"*55)

os.makedirs(os.path.dirname(OUT_FHQ4), exist_ok=True)
conv_script = "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py"
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), conv_script, "--model-dir", str(MERGED_DIR), "--output", OUT_FHQ4], check=True)
print(f"FERTIG! Neues 500M-Modell exportiert: {OUT_FHQ4} ({os.path.getsize(OUT_FHQ4)/(1024*1024):.1f} MB)")
