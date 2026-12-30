import json, os, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

TRAIN_DIR   = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
MASTER_JSON = os.path.join(TRAIN_DIR, "psp_all_v2_to_v25_master.jsonl")
OUT_FHQ4    = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/model_pro_90m.fhq4"
BASE_90M    = Path.home() / "falcon_90m_de_merged"
MODEL_ID    = "tiiuae/Falcon-H1-Tiny-90M-Instruct"
PRO_DIR     = Path.home() / "falcon_90m_pro_merged"

src_path = str(BASE_90M) if BASE_90M.exists() else MODEL_ID
print(f"Lade PSP-kompatibles 90M-Modell ({src_path}) fuer Stufe-2 Pro-Finetuning...")
tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

model = AutoModelForCausalLM.from_pretrained(
    src_path,
    torch_dtype=torch.bfloat16 if torch.cuda.is_available() else torch.float32,
    device_map="auto"
)

lora_cfg = LoraConfig(
    r=24,
    lora_alpha=48,
    target_modules=["q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj", "in_proj"],
    lora_dropout=0.03,
    bias="none",
    task_type="CAUSAL_LM"
)
model = get_peft_model(model, lora_cfg)

raw_lines = [json.loads(l) for l in open(MASTER_JSON, encoding="utf-8")]
rows = []
for obj in raw_lines:
    text = tokenizer.apply_chat_template(obj["messages"], tokenize=False, add_generation_prompt=False)
    enc = tokenizer(text, truncation=True, max_length=192)
    enc["labels"] = enc["input_ids"].copy()
    rows.append(enc)

ds = Dataset.from_list(rows)
args = TrainingArguments(
    output_dir=str(Path.home() / "falcon_90m_pro_out"),
    num_train_epochs=4,
    per_device_train_batch_size=16,
    gradient_accumulation_steps=2,
    learning_rate=1.2e-4,
    lr_scheduler_type="cosine",
    warmup_steps=15,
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

print("Starte Stufe-2 Pro-Finetuning (4 Epochen, r=24) auf gesamtem v2..v25 Master-Datensatz...")
trainer.train()

merged = model.merge_and_unload()
if PRO_DIR.exists():
    shutil.rmtree(PRO_DIR)
merged.save_pretrained(PRO_DIR, safe_serialization=True)
tokenizer.save_pretrained(PRO_DIR)

orig_tok = hf_hub_download(repo_id=MODEL_ID, filename="tokenizer.json")
shutil.copyfile(orig_tok, PRO_DIR / "tokenizer.json")

cfg_p = PRO_DIR / "config.json"
cfg = json.loads(cfg_p.read_text(encoding="utf-8"))
if "rope_theta" not in cfg:
    rp = cfg.get("rope_parameters") or cfg.get("rope_scaling") or {}
    cfg["rope_theta"] = rp.get("rope_theta", 100000.0)
cfg_p.write_text(json.dumps(cfg, indent=2), encoding="utf-8")

os.makedirs(os.path.dirname(OUT_FHQ4), exist_ok=True)
conv_script = "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py"
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), conv_script, "--model-dir", str(PRO_DIR), "--output", OUT_FHQ4], check=True)
print(f"FERTIG! PSP-kompatibles Pro-Modell exportiert: {OUT_FHQ4} ({os.path.getsize(OUT_FHQ4)/(1024*1024):.1f} MB)")
