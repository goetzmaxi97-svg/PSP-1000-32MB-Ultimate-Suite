import json, os, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

desk = subprocess.check_output(["powershell.exe", "-NoProfile", "-Command", "[Environment]::GetFolderPath('Desktop')"]).decode().strip()
DESKTOP = subprocess.check_output(["wslpath", desk]).decode().strip()

MODEL_ID = "tiiuae/Falcon-H1-Tiny-90M-Instruct"
DATA_PATH = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_all_v2_to_v20_master.jsonl"
MERGED_DIR = Path.home() / "falcon_90m_de_merged"

print(f"Lade {MODEL_ID} auf {torch.cuda.get_device_name(0) if torch.cuda.is_available() else 'CPU'}...")
tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

model = AutoModelForCausalLM.from_pretrained(
    MODEL_ID,
    torch_dtype=torch.bfloat16 if torch.cuda.is_available() else torch.float32,
    device_map="auto"
)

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
with open(DATA_PATH, "r", encoding="utf-8") as f:
    for line in f:
        msgs = json.loads(line)["messages"]
        text = tokenizer.apply_chat_template(msgs, tokenize=False, add_generation_prompt=False)
        enc = tokenizer(text, truncation=True, max_length=160)
        enc["labels"] = enc["input_ids"].copy()
        rows.append(enc)

ds = Dataset.from_list(rows)

args = TrainingArguments(
    output_dir=str(Path.home() / "falcon_90m_lora_out"),
    num_train_epochs=3,
    per_device_train_batch_size=16,
    gradient_accumulation_steps=2,
    learning_rate=2e-4,
    lr_scheduler_type="cosine",
    warmup_steps=10,
    logging_steps=25,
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

print("Starte RTX 2080 Finetuning mit BabyLM-Deutsch & Weltwissen...")
trainer.train()

print("Verschmelze Gewichte & stelle originalen BPE-Tokenizer wieder her...")
merged = model.merge_and_unload()
if MERGED_DIR.exists():
    shutil.rmtree(MERGED_DIR)
merged.save_pretrained(MERGED_DIR, safe_serialization=True)
tokenizer.save_pretrained(MERGED_DIR)

# Originalen BPE-Tokenizer sichern, damit convert_falcon_h1.py fehlerfrei konvertiert
orig_tok = hf_hub_download(repo_id=MODEL_ID, filename="tokenizer.json")
shutil.copyfile(orig_tok, MERGED_DIR / "tokenizer.json")

out_fhq4 = os.path.join(DESKTOP, "PSP_MemoryStick_Fertig", "PSP", "GAME", "02_PSP_KI_Assistent_DE", "model.fhq4")
os.makedirs(os.path.dirname(out_fhq4), exist_ok=True)
conv_script = "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py"
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), conv_script, "--source", str(MERGED_DIR), "--output", out_fhq4], check=True)
shutil.copyfile(out_fhq4, os.path.join(DESKTOP, "model.fhq4"))
print(f"FERTIG! Neue feingetunte PSP-KI liegt bereit: {out_fhq4} ({os.path.getsize(out_fhq4)/(1024*1024):.1f} MB)")
