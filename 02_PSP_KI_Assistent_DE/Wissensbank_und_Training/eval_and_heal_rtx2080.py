import json, os, re, shutil, subprocess, torch
from pathlib import Path
from datasets import Dataset
from huggingface_hub import hf_hub_download
from transformers import AutoTokenizer, AutoModelForCausalLM, TrainingArguments, Trainer, DataCollatorForSeq2Seq
from peft import LoraConfig, get_peft_model

MODEL_ID = "tiiuae/Falcon-H1-Tiny-90M-Instruct"
TR_DIR = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training")
MERGED_DIR = Path.home() / "falcon_90m_de_merged"
BASE_SRC = str(MERGED_DIR) if (MERGED_DIR / "config.json").exists() else MODEL_ID

print(f"=== SCHRITT A: Schwachstellen-Audit auf {torch.cuda.get_device_name(0)} ===")
tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
if tokenizer.pad_token is None:
    tokenizer.pad_token = tokenizer.eos_token

eval_model = AutoModelForCausalLM.from_pretrained(BASE_SRC, torch_dtype=torch.bfloat16, device_map="auto")
eval_model.eval()

TEST_PROBES = [
    ("Alltag", "Was kannst du?", "Ich bin dein lokaler deutscher KI-Assistent auf der Sony PSP-1000. Ich beantworte Fragen, rechne Technik- und Funkwerte, generiere Code und lese alles auf Deutsch vor."),
    ("Alltag", "Wer bist du?", "Ich bin dein Offline-Sprachmodell auf der PSP-1000 und arbeite komplett ohne Internet."),
    ("Alltag", "Wie geht es dir?", "Mir geht es prima, danke! Meine 333-MHz-CPU und die Sprachausgabe sind einsatzbereit."),
    ("Alltag", "Erklaere mir kurz was eine KI ist.", "Eine Kuenstliche Intelligenz ist ein Programm, das aus Beispielen Muster lernt und dadurch Fragen beantworten oder Texte formulieren kann."),
    ("Logik", "Warum faellt ein Apfel nach unten?", "Ein Apfel faellt nach unten, weil die Erdanziehungskraft alle Massen zum Erdmittelpunkt zieht."),
    ("Logik", "Warum ist es nachts dunkel?", "Nachts ist es dunkel, weil sich unsere Seite der Erde von der Sonne wegdreht und kein direktes Sonnenlicht mehr ankommt."),
    ("Logik", "Was passiert wenn Wasser 100 Grad erreicht?", "Bei 100 Grad Celsius unter Normaldruck beginnt Wasser zu kochen und wird zu gasfoermigem Wasserdampf."),
    ("Logik", "Warum schwimmt Eis auf Wasser?", "Eis hat eine geringere Dichte als fluessiges Wasser, weil sich die Wassermolekuele beim Gefrieren ausdehnen."),
    ("Technik", "Was macht ein Kondensator?", "Ein Kondensator speichert elektrische Ladung kurzzeitig in einem elektrischen Feld und glaettet Spannungen."),
    ("Technik", "Was ist der Unterschied zwischen Gleichstrom und Wechselstrom?", "Bei Gleichstrom fliesst der Strom immer in eine Richtung, waehrend Wechselstrom seine Richtung regelmaessig aendert."),
    ("Technik", "Wozu dient ein Widerstand in einer Schaltung?", "Ein elektrischer Widerstand begrenzt den Stromfluss und teilt elektrische Spannungen auf."),
    ("Technik", "Was ist ein Transistor?", "Ein Transistor ist ein Halbleiterbauteil, das schwache elektrische Signale verstaerkt oder als schneller elektronischer Schalter arbeitet."),
    ("Funk", "Was bedeutet QTH im Amateurfunk?", "QTH ist der internationale Q-Code im Amateurfunk und steht fuer den eigenen geografischen Standort."),
    ("Funk", "Was ist die Ionosphaere?", "Die Ionosphaere ist eine elektrisch geladene Schicht der oberen Atmosphaere, die Kurzwellen zurueck zur Erde reflektiert und weltweite Funkverbindungen ermoeglicht."),
    ("Funk", "Was bedeutet SWR bei einer Antenne?", "Das Stehwellenverhaeltnis SWR zeigt an, wie gut Antenne und Funkgeraet aneinander angepasst sind; ideal ist ein Wert nahe 1,0."),
    ("PSP", "Wie viel Arbeitsspeicher hat die PSP-1000?", "Die Sony PSP-1000 besitzt 32 Megabyte Hauptspeicher sowie 2 Megabyte schnelles EDRAM fuer die Grafik."),
    ("PSP", "Welcher Prozessor steckt in der PSP-1000?", "In der PSP-1000 arbeitet ein MIPS R4000 Prozessor mit bis zu 333 Megahertz und einer Vektor-Einheit VFPU."),
    ("PSP", "Warum hat die PSP kein natives WPA3?", "Der WLAN-Chip der PSP-1000 unterstuetzt hardwareseitig nur 802.11b mit WEP, WPA und WPA2, weshalb Router im Kompatibilitaetsmodus WPA2 plus WPA3 laufen sollten.")
]

weak_examples, cat_stats = [], {}
for cat, q, ideal_a in TEST_PROBES:
    cat_stats.setdefault(cat, [0, 0])[1] += 1
    pt = tokenizer.apply_chat_template([{"role": "user", "content": q}], tokenize=False, add_generation_prompt=True)
    inp = tokenizer(pt, return_tensors="pt").to(eval_model.device)
    with torch.no_grad():
        out = eval_model.generate(**inp, max_new_tokens=48, do_sample=True, temperature=0.28, top_p=0.85, repetition_penalty=1.28, pad_token_id=tokenizer.eos_token_id)
    ans = tokenizer.decode(out[0][inp["input_ids"].shape[1]:], skip_special_tokens=True).strip()
    words = re.findall(r"[A-Za-z0-9]+", ans.lower())
    has_loop = any(words[i] == words[i+1] for i in range(len(words)-1)) if len(words) > 2 else False
    has_junk = any(bad in ans.lower() for bad in ["printf", "void", "#include", "http", "def ", "return"])
    if not (has_loop or has_junk or len(ans) < 18):
        cat_stats[cat][0] += 1
    else:
        print(f"  [SCHWACHSTELLE | {cat}] '{q}' -> '{ans[:70]}'")
        for _ in range(6):
            weak_examples.append({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": ideal_a}]})

print("\n=== SCHWACHSTELLEN-REPORT ===")
for cat, (ok_c, tot_c) in cat_stats.items():
    print(f"  - {cat:10s}: {ok_c}/{tot_c} ({int(100*ok_c/tot_c)}%)")

del eval_model
torch.cuda.empty_cache()

print(f"\n=== SCHRITT B: RTX 2080 Nach-Training ({len(weak_examples)} Korrektur-Paare + Master-Daten) ===")
train_rows = list(weak_examples)
for _, q, a in TEST_PROBES:
    for _ in range(3):
        train_rows.append({"messages": [{"role": "user", "content": q}, {"role": "assistant", "content": a}]})

for jf in ["psp_all_v2_to_v25_master.jsonl", "psp_selfhealed_v22.jsonl", "psp_basis_weltverstaendnis.jsonl"]:
    jp = TR_DIR / jf
    if jp.exists():
        for line in open(jp, "r", encoding="utf-8"):
            try:
                obj = json.loads(line)
                if "messages" in obj and len(obj["messages"]) >= 2:
                    train_rows.append(obj)
            except Exception:
                pass

enc_rows = []
for r in train_rows:
    txt = tokenizer.apply_chat_template(r["messages"], tokenize=False, add_generation_prompt=False)
    enc = tokenizer(txt, truncation=True, max_length=160)
    enc["labels"] = enc["input_ids"].copy()
    enc_rows.append(enc)

model = AutoModelForCausalLM.from_pretrained(BASE_SRC, torch_dtype=torch.bfloat16, device_map="auto")
model = get_peft_model(model, LoraConfig(r=16, lora_alpha=32, target_modules=["q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj", "in_proj"], lora_dropout=0.05, bias="none", task_type="CAUSAL_LM"))

trainer = Trainer(
    model=model,
    args=TrainingArguments(output_dir=str(Path.home() / "falcon_90m_heal_out"), num_train_epochs=2, per_device_train_batch_size=16, gradient_accumulation_steps=2, learning_rate=1.5e-4, lr_scheduler_type="cosine", warmup_steps=10, logging_steps=40, save_strategy="no", bf16=True, report_to="none"),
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

out_fhq4 = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/model.fhq4"
os.makedirs(os.path.dirname(out_fhq4), exist_ok=True)
subprocess.run([os.path.expanduser("~/psp_train_venv/bin/python"), "/mnt/c/PSP_AI/LLMPSP/tools/convert_falcon_h1.py", "--model-dir", str(MERGED_DIR), "--output", out_fhq4], check=True)
shutil.copyfile(out_fhq4, "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/model.fhq4")
print(f"\nFERTIG! Geheiltes model.fhq4 exportiert ({os.path.getsize(out_fhq4)/(1024*1024):.1f} MB)!")
