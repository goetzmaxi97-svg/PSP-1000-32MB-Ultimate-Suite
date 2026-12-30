import json, os, torch
from transformers import AutoTokenizer, AutoModelForCausalLM

OUT_JSONL = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_teacher_14b_v28_alltag.jsonl"
TEACHER_ID = "Qwen/Qwen2.5-14B-Instruct"

THEMEN = [
    "Outdoor, Camping, Autarkie und Blackout-Vorsorge: Trinkwasser filtern, Solar-Powerstation Wh, Notfunk und Kaelteschutz",
    "Werkstatt, Mechanik und Metallbau: Metrische Gewinde M3 bis M12, Kernlochbohrer, Anzugsdrehmomente und Schraubensicherung",
    "Elektroinstallation im Haushalt: Sicherungsautomat B16, FI-Schutzschalter 30 mA, Stromverbrauch kWh und Leitungsquerschnitte",
    "Erste Hilfe und Notfallwissen: Stabile Seitenlage, Herzdruckmassage, Verbrennungen kuehlen, Unterkuehlung und Notruf 112",
    "Geografie Bayern, Oesterreich und Alpen: Hoechste Berge, Alpenpaesse, Inn, Salzach, Donau und wichtige Nachbarstaedte",
    "Astronomie und Navigation: Planeten des Sonnensystems, Polarstern finden, Mondphasen, Seemeile, Knoten und UTC-Zeitzone"
]

def main():
    print(f"=== Starte 14B-Alltags- & Praxis-Distillation ({TEACHER_ID}) ===")
    torch.set_num_threads(24)
    tok = AutoTokenizer.from_pretrained(TEACHER_ID)
    mod = AutoModelForCausalLM.from_pretrained(
        TEACHER_ID,
        torch_dtype=torch.bfloat16,
        device_map="cpu",
        low_cpu_mem_usage=True
    )

    sys_psp = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen."
    rows, seen = [], set()

    for idx, thema in enumerate(THEMEN, 1):
        print(f"[{idx}/{len(THEMEN)}] Generiere Alltags- & Praxis-Fakten zu: {thema}...")
        prompt = (
            f"Erstelle 12 konkrete, faktisch 100% exakte deutsche Frage-Antwort-Paare zu: {thema}. "
            "Jede Antwort muss ein klarer, verstaendlicher deutscher Satz mit 15 bis 28 Woertern sein. "
            "Format pro Zeile exakt:\nFRAGE: <Frage> | ANTWORT: <Antwort>"
        )
        inp = tok.apply_chat_template([{"role": "user", "content": prompt}], tokenize=False, add_generation_prompt=True)
        ids = tok(inp, return_tensors="pt").to("cpu")
        out = mod.generate(**ids, max_new_tokens=1400, temperature=0.35, do_sample=True)
        txt = tok.decode(out[0][ids["input_ids"].shape[1]:], skip_special_tokens=True)

        added = 0
        for line in txt.splitlines():
            if "FRAGE:" in line and "| ANTWORT:" in line:
                q_p, a_p = line.split("| ANTWORT:", 1)
                q = q_p.replace("FRAGE:", "").strip()
                a = a_p.strip()
                if len(q) > 8 and len(a) > 15 and q.lower() not in seen:
                    seen.add(q.lower())
                    rows.append({"messages": [{"role": "system", "content": sys_psp}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]})
                    added += 1
        print(f"   -> {added} neue Q&As erzeugt (Gesamt: {len(rows)})")

    with open(OUT_JSONL, "w", encoding="utf-8") as f:
        for r in rows:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    print(f"FERTIG! {len(rows)} neue Alltags- & Praxis-Dialoge gespeichert in: {OUT_JSONL}")

if __name__ == "__main__":
    main()
