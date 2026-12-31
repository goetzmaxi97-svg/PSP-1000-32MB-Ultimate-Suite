import json, os, random, time, torch
from pathlib import Path
from datasets import Dataset
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer
from peft import LoraConfig, get_peft_model

t0 = time.time()
BASE_DIR = "/home/maxi/falcon_90m_v3_merged" if os.path.exists("/home/maxi/falcon_90m_v3_merged") else "/home/maxi/falcon_90m_grounded_merged"
OUT_MERGED = "/home/maxi/falcon_90m_v4_merged"
SH_JSONL = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")

print(f"Lade Basismodell aus {BASE_DIR} ...")
tok = AutoTokenizer.from_pretrained(BASE_DIR)
if tok.pad_token is None:
    tok.pad_token = tok.eos_token

raw_pairs = list()
for line in open(SH_JSONL, encoding="utf-8"):
    try:
        msgs = json.loads(line).get("messages", list())
        if len(msgs) >= 2:
            q = msgs[-2]["content"].strip()
            a = msgs[-1]["content"].strip()
            if 4 <= len(q) <= 140 and 12 <= len(a) <= 250:
                raw_pairs.append((q, a))
    except Exception:
        pass

random.seed(42)
random.shuffle(raw_pairs)
# Maximal 3.500 balancierte Beispiele (neueste Co-Pilot/Funk/ATC-Regeln + Stichprobe der Tabellen)
latest_rules = raw_pairs[-1800:] if len(raw_pairs) > 1800 else raw_pairs
older_sample = random.sample(raw_pairs[:-1800], min(1700, max(0, len(raw_pairs) - 1800)))
train_pairs = latest_rules + older_sample
random.shuffle(train_pairs)

texts = list()
for idx, (q, a) in enumerate(train_pairs):
    if idx % 2 == 0:
        # Grounded RAG-Format (so wie auf der PSP & im PC-Co-Piloten mit Info-Kontext)
        prompt_user = f"Info: {a} — {q}"
    else:
        # Direktes Wissen ohne Info-Prefix (fuer freie Antworten aus dem Modellgedaechtnis)
        prompt_user = q
    chat = tok.apply_chat_template(
        [{"role": "user", "content": prompt_user}, {"role": "assistant", "content": a}],
        tokenize=False
    )
    texts.append({"text": chat})

print(f"Trainingsdatensatz bereit: {len(texts)} Beispiele (Grounded + Direkt-Wissen) ...")
ds = Dataset.from_list(texts)

def tok_fn(batch):
    enc = tok(batch["text"], truncation=True, max_length=160, padding="max_length")
    enc["labels"] = [ids[:] for ids in enc["input_ids"]]
    return enc

tok_ds = ds.map(tok_fn, batched=True, remove_columns=["text"])

mdl = AutoModelForCausalLM.from_pretrained(BASE_DIR, dtype=torch.bfloat16, device_map="auto")
lora_cfg = LoraConfig(
    r=16,
    lora_alpha=32,
    target_modules=["q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj", "in_proj"],
    lora_dropout=0.05,
    bias="none",
    task_type="CAUSAL_LM"
)
mdl = get_peft_model(mdl, lora_cfg)
mdl.print_trainable_parameters()

args = TrainingArguments(
    output_dir="/home/maxi/falcon_v4_lora_ckpt",
    num_train_epochs=2,
    per_device_train_batch_size=16,
    gradient_accumulation_steps=2,
    learning_rate=1.5e-4,
    lr_scheduler_type="cosine",
    warmup_steps=10,
    bf16=True,
    logging_steps=25,
    save_strategy="no",
    report_to="none"
)

trainer = Trainer(model=mdl, args=args, train_dataset=tok_ds)
trainer.train()

print("Merge LoRA-Gewichte in Basismodell ...")
merged = mdl.merge_and_unload()
merged.save_pretrained(OUT_MERGED)
tok.save_pretrained(OUT_MERGED)
print(f"FERTIG! Falcon-H1-90M-v4 gespeichert in {OUT_MERGED} ({time.time() - t0:.1f} Sek.)!")
