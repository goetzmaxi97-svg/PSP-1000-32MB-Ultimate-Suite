import glob, json, os, random, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

MODEL_ID = "tiiuae/Falcon-H1-Tiny-90M-Instruct"
TR_DIR = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training")
BASE_SRC = str(Path.home() / "falcon_90m_grounded_merged")
MERGED_DIR = Path.home() / "falcon_90m_v3_merged"
OUT_FHQ4 = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/model.fhq4"

tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

# 1. Alle sauberen deutschen Q&A-Paare sammeln und durch 4 natuerliche Umschreibungen vervielfachen
raw_pairs = []
for fp in sorted(TR_DIR.glob("psp_*.jsonl")):
    if any(skip in fp.name for skip in ["babylm", "master", "funk_wiki"]):
        continue
    for line in open(fp, encoding="utf-8"):
        try:
            msgs = json.loads(line).get("messages", [])
            if len(msgs) >= 2:
                q, a = msgs[-2]["content"].strip(), msgs[-1]["content"].strip()
                if 22 <= len(a) <= 140 and 5 <= len(q) <= 80 and "http" not in a:
                    if a[-1] not in ".!?":
                        a += "."
                    raw_pairs.append((q, a))
        except Exception:
            pass

random.seed(2026)
random.shuffle(raw_pairs)
selected = raw_pairs[:220]

PARAPHRASE_TEMPLATES = [
    "{q}",
    "Erklaer mir mal kurz: {q}",
    "Kannst du mir sagen, {q_low}",
    "Was weisst du darueber? {q}"
]

rows = []
for q, a in selected:
    q_low = q[0].lower() + q[1:] if len(q) > 1 else q.lower()
    for tpl in PARAPHRASE_TEMPLATES:
        phrased_q = tpl.format(q=q, q_low=q_low)
        rows.append({
            "messages": [
                {"role": "user", "content": f"Info: {a} — {phrased_q}"},
                {"role": "assistant", "content": a}
            ]
        })

random.shuffle(rows)
print(f"Trainiere Paraphrasen- & Umschreibungs-Stufe v3 auf {len(rows)} Dialogen...")

enc_rows = []
for r in rows:
    txt = tokenizer.apply_chat_template(r["messages"], tokenize=False, add_generation_prompt=False)
    enc = tokenizer(txt, truncation=True, max_length=152)
    enc["labels"] = enc["input_ids"].copy()
    enc_rows.append(enc)

model = AutoModelForCausalLM.from_pretrained(BASE_SRC, dtype=torch.bfloat16, device_map="auto")
model = get_peft_model(model, LoraConfig(
    r=16, lora_alpha=32,
    target_modules=["q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj", "in_proj"],
    lora_dropout=0.05, bias="none", task_type="CAUSAL_LM"
))

trainer = Trainer(
    model=model,
    args=TrainingArguments(
        output_dir=str(Path.home() / "falcon_v3_out"),
        num_train_epochs=2,
        per_device_train_batch_size=16,
        learning_rate=4e-5,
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

cfg_p = MERGED_DIR / "config.json"
cfg = json.loads(cfg_p.read_text(encoding="utf-8"))
if "rope_theta" not in cfg:
    cfg["rope_theta"] = float((cfg.get("rope_parameters") or {}).get("rope_theta", 100000.0))
cfg_p.write_text(json.dumps(cfg, indent=2), encoding="utf-8")

os.makedirs(os.path.dirname(OUT_FHQ4), exist_ok=True)
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py", "--model-dir", str(MERGED_DIR), "--output", OUT_FHQ4], check=True)
shutil.copyfile(OUT_FHQ4, "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/model.fhq4")
print(f"FERTIG! Paraphrasen-Modell v3 exportiert ({os.path.getsize(OUT_FHQ4)/(1024*1024):.1f} MB)!")
