import json, os, random, time, torch
from pathlib import Path
from datasets import Dataset
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer
from peft import LoraConfig, get_peft_model

t0 = time.time()
BASE_DIR = "/home/maxi/falcon_90m_v4_merged" if os.path.exists("/home/maxi/falcon_90m_v4_merged") else "/home/maxi/falcon_90m_v3_merged"
OUT_MERGED = "/home/maxi/falcon_90m_v5_merged"
SH_JSONL = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_selfhealed_v22.jsonl")
HEAL_JSONL = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_100k_healed.jsonl")

print(f"Lade Basismodell aus {BASE_DIR} ...")
tok = AutoTokenizer.from_pretrained(BASE_DIR)
if tok.pad_token is None:
    tok.pad_token = tok.eos_token

def load_pairs(path):
    res = list()
    if not path.exists():
        return res
    for line in open(path, encoding="utf-8"):
        try:
            msgs = json.loads(line).get("messages", list())
            if len(msgs) >= 2:
                q = msgs[-2]["content"].strip()
                a = msgs[-1]["content"].strip()
                if 4 <= len(q) <= 150 and 12 <= len(a) <= 250:
                    res.append((q, a))
        except Exception:
            pass
    return res

core_pairs = load_pairs(SH_JSONL)
heal_pairs = load_pairs(HEAL_JSONL)

random.seed(100000)
sample_core = random.sample(core_pairs, min(2200, len(core_pairs)))
sample_heal = random.sample(heal_pairs, min(1800, len(heal_pairs)))
train_pairs = sample_core + sample_heal
random.shuffle(train_pairs)

texts = list()
for idx, (q, a) in enumerate(train_pairs):
    prompt_user = f"Info: {a} — {q}" if (idx % 2 == 0) else q
    chat = tok.apply_chat_template(
        [{"role": "user", "content": prompt_user}, {"role": "assistant", "content": a}],
        tokenize=False
    )
    texts.append({"text": chat})

print(f"Starte v5-Training mit {len(texts)} Beispielen (Core + 100k-Healed) ...")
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
    output_dir="/home/maxi/falcon_v5_lora_ckpt",
    num_train_epochs=2,
    per_device_train_batch_size=16,
    gradient_accumulation_steps=2,
    learning_rate=1.2e-4,
    lr_scheduler_type="cosine",
    warmup_steps=10,
    bf16=True,
    logging_steps=25,
    save_strategy="no",
    report_to="none"
)

trainer = Trainer(model=mdl, args=args, train_dataset=tok_ds)
trainer.train()

merged = mdl.merge_and_unload()
merged.save_pretrained(OUT_MERGED)
tok.save_pretrained(OUT_MERGED)
print(f"FERTIG! Falcon-H1-90M-v5 gespeichert in {OUT_MERGED} ({time.time() - t0:.1f} Sek.)!")
