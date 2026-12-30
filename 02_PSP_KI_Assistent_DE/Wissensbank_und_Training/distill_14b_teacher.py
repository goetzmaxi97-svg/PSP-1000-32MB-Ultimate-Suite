import json, os, torch
from transformers import AutoTokenizer, AutoModelForCausalLM, BitsAndBytesConfig

OUT_JSONL = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_teacher_14b_v26.jsonl"
TEACHER_ID = "Qwen/Qwen2.5-14B-Instruct"

THEMEN = [
    "Elektronik, Ohmsches Gesetz, Kondensatoren, Spulen, Transistoren, MOSFETs und SMD-Loeten",
    "Funktechnik, SDR-Empfaenger, Antennenbau, Stehwellenverhaeltnis SWR, Balun und Amateurfunk",
    "PC-Hardware, BIOS-Modding, SPI-Flasher CH341A, Overclocking, Undervolting und Linux-Kernel",
    "Programmieren in C, C++, Python, Rust, MIPS-R4000-Assembler und Shell-Skripten",
    "Smartphone-Reparatur, Lithium-Akkus, BMS, Android Bootloader, Fastboot, TWRP und Custom ROMs",
    "Luftfahrt, Flughaefen, Piloten, Fluglotsen ATC, ILS-Instrumentenanflug, METAR und Squawk-Codes",
    "Heimatkunde Oberbayern, Haiming am Inn, Inn-Salzach-Muendung, Burghausen und Altoetting",
    "KFZ-Technik, Verbrennungsmotoren, Turbolader, Steuergeraete OBD2, Bremsen und Wetterkunde"
]

def main():
    print(f"=== Lade 14B-Lehrer-Modell ({TEACHER_ID}) mit RTX-2080 + i9-RAM-Offload ===")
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
        print(f"[{idx}/{len(THEMEN)}] Generiere Experten-Dialoge zu: {thema}...")
        prompt = (
            f"Erstelle 12 anspruchsvolle, faktisch 100% korrekte deutsche Frage-Antwort-Paare zum Thema: {thema}. "
            "Wichtig: Jede Antwort muss ein klarer, verstaendlicher deutscher Satz mit 15 bis 28 Woertern sein, "
            "ohne Aufzaehlungszeichen und ohne Abkuerzungs-Kaengurus. "
            "Gib jede Zeile exakt in diesem Format aus:\nFRAGE: <Frage> | ANTWORT: <Antwort>"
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
    print(f"FERTIG! {len(rows)} hochpraezise 14B-Lehr-Dialoge gespeichert in: {OUT_JSONL}")

if __name__ == "__main__":
    main()
