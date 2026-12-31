import glob, json, os, random, time, torch
from pathlib import Path
from datasets import Dataset
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer
from peft import LoraConfig, get_peft_model

t0 = time.time()
BASE_DIR = "/home/maxi/falcon_90m_v5_merged" if os.path.exists("/home/maxi/falcon_90m_v5_merged") else "/home/maxi/falcon_90m_v4_merged"
OUT_MERGED = "/home/maxi/falcon_90m_v6_merged"
TR_PATH = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training")

print(f"Lade Basismodell aus {BASE_DIR} ...")
tok = AutoTokenizer.from_pretrained(BASE_DIR)
if tok.pad_token is None:
    tok.pad_token = tok.eos_token

def load_jsonl(fp):
    out = list()
    if not os.path.exists(fp):
        return out
    for line in open(fp, encoding="utf-8"):
        try:
            msgs = json.loads(line).get("messages", list())
            if len(msgs) >= 2:
                q = msgs[-2]["content"].strip()
                a = msgs[-1]["content"].strip()
                if 4 <= len(q) <= 140 and 12 <= len(a) <= 240:
                    out.append((q, a))
        except Exception:
            pass
    return out

# 1. Allgemeines Weltwissen & Lexikon-Fakten laden (Anti-Catastrophic-Forgetting)
world_pairs = list()
for fp in sorted(glob.glob(str(TR_PATH / "psp_*.jsonl"))):
    bn = os.path.basename(fp)
    if any(k in bn for k in ("wiki", "selfhealed", "babylm")):
        world_pairs.extend(load_jsonl(fp))

# 2. Neue Co-Pilot-, ATC-, Funk- & QRH-Regeln laden
sh_pairs = load_jsonl(TR_PATH / "psp_selfhealed_v22.jsonl")
copilot_pairs = sh_pairs[-2500:] if len(sh_pairs) > 2500 else sh_pairs

# 3. Saubere Unbekannt-Ablehnungen gegen Halluzinationen bei fehlendem Info-Kontext
refusal_qs = [
    "Wie viele Einwohner hat das Dorf Atlantis auf dem Mars?",
    "Nenne mir die Gewinnerzahlen im Lotto von morgen Abend?",
    "Welches Rezept empfiehlst du fuer blaue Bananensuppe?",
    "Wie repariert man den Fluxkompensator im DeLorean?",
    "Wie hoch ist der Eiffelturm in Paris?",
    "Wer malte die Mona Lisa?",
    "Wie viele Knochen hat ein erwachsener Mensch?",
    "Welcher Fluss fliesst durch London?",
    "Wann wurde das Internet erfunden?",
    "Wie viele Planeten hat unser Sonnensystem?"
]
refusal_pairs = [(q, "Dazu habe ich aktuell keinen geprueften Fakt in meiner Offline-Wissensbank gespeichert.") for q in refusal_qs * 25]

random.seed(202606)
s_world = random.sample(world_pairs, min(2000, len(world_pairs)))
s_copilot = random.sample(copilot_pairs, min(1800, len(copilot_pairs)))
all_pairs = s_world + s_copilot + refusal_pairs
random.shuffle(all_pairs)

texts = list()
for idx, (q, a) in enumerate(all_pairs):
    if a.startswith("Dazu habe ich aktuell"):
        prompt_u = q
    else:
        prompt_u = f"Info: {a} — {q}" if (idx % 3 != 0) else q
    chat = tok.apply_chat_template(
        [{"role": "user", "content": prompt_u}, {"role": "assistant", "content": a}],
        tokenize=False
    )
    texts.append({"text": chat})

print(f"Starte ausgewogenes v6-Anti-Forgetting-Training mit {len(texts)} Beispielen ...")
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
    output_dir="/home/maxi/falcon_v6_lora_ckpt",
    num_train_epochs=2,
    per_device_train_batch_size=16,
    gradient_accumulation_steps=2,
    learning_rate=1.0e-4,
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
print(f"FERTIG! Falcon-H1-90M-v6 gespeichert in {OUT_MERGED} ({time.time() - t0:.1f} Sek.)!")
