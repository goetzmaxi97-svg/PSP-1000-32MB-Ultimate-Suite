import csv, json, os, re, zipfile
import xml.etree.ElementTree as ET

SRC_DIR   = "/mnt/z/Amateurfunk/Funk Wiki"
OUT_JSONL = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_funk_wiki_z_v29.jsonl"
SYS_MSG   = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen."

def read_any_file(path):
    ext = os.path.splitext(path)[1].lower()
    try:
        if ext in {".txt", ".md", ".csv", ".tsv", ".json", ".ini", ".cfg", ".log", ".htm", ".html", ".xml"}:
            raw = open(path, "r", encoding="utf-8", errors="ignore").read()
            if ext in {".htm", ".html", ".xml"}:
                raw = re.sub(r"<[^>]+>", " ", raw)
            return raw
        elif ext == ".docx":
            with zipfile.ZipFile(path) as zf:
                xml_data = zf.read("word/document.xml").decode("utf-8", errors="ignore")
                return re.sub(r"<[^>]+>", " ", xml_data)
        elif ext == ".pdf":
            try:
                import pypdf
                reader = pypdf.PdfReader(path)
                return "\n".join(page.extract_text() or "" for page in reader.pages[:40])
            except Exception:
                return ""
    except Exception:
        return ""
    return ""

def clean_sentence(s):
    s = re.sub(r"\s+", " ", s).strip(" -:;|\t\r\n")
    return s

def main():
    if not os.path.exists(SRC_DIR):
        print(f"FEHLER: {SRC_DIR} nicht gefunden. Bitte pruefen ob Z: verbunden ist.")
        return

    rows, seen = [], set()
    file_count = 0

    for root, _, files in os.walk(SRC_DIR):
        for fn in sorted(files):
            fp = os.path.join(root, fn)
            rel_cat = os.path.relpath(root, SRC_DIR).replace(".", "Funk-Wiki")
            title_clean = os.path.splitext(fn)[0].replace("_", " ").replace("-", " ").strip()
            text = read_any_file(fp)
            if not text or len(text.strip()) < 20:
                continue
            file_count += 1

            # 1. Frequenz- & Kanal-Tabellen erkennen (z.B. "145.500 MHz ... Anruffrequenz" oder CSV-Zeilen)
            for line in text.splitlines():
                line_s = clean_sentence(line)
                if len(line_s) < 12 or len(line_s) > 260:
                    continue
                m_freq = re.search(r"(\d{1,5}[.,]\d{1,4})\s*(mhz|khz|ghz)", line_s, re.I)
                if m_freq:
                    freq_val = m_freq.group(1).replace(",", ".")
                    unit = m_freq.group(2).upper()
                    desc = re.sub(r"^\d{1,5}[.,]\d{1,4}\s*(mhz|khz|ghz)\s*[-:;|]?\s*", "", line_s, flags=re.I).strip()
                    if len(desc) >= 6:
                        q = f"Was sendet auf der Frequenz {freq_val} {unit} ({title_clean})?"
                        a = f"Auf {freq_val} {unit} liegt laut {title_clean} ({rel_cat}): {desc}."
                        if q.lower() not in seen and len(a) <= 320:
                            seen.add(q.lower())
                            rows.append({"messages": [{"role": "system", "content": SYS_MSG}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]})

            # 2. Ueberschriften + Erklaerungsabsaetze aus Wiki-Texten extrahieren
            chunks = re.split(r"\n\s*\n", text)
            for ch in chunks:
                ch_clean = clean_sentence(ch)
                if 45 <= len(ch_clean) <= 280 and not ch_clean.startswith("http"):
                    first_words = " ".join(ch_clean.split()[:5])
                    q = f"Erklaere {title_clean} ({first_words}) aus dem Funk-Wiki?"
                    a = f"Aus dem Bereich {rel_cat} ({title_clean}): {ch_clean}"
                    if not a.endswith("."):
                        a += "."
                    if q.lower() not in seen:
                        seen.add(q.lower())
                        rows.append({"messages": [{"role": "system", "content": SYS_MSG}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]})

    # Begrenzen auf die besten 450 diversen Eintraege, damit wissen.bin optimal balanciert bleibt
    if len(rows) > 450:
        step = max(1, len(rows) // 450)
        rows = rows[::step][:450]

    with open(OUT_JSONL, "w", encoding="utf-8") as f:
        for r in rows:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")

    print(f"FERTIG! {file_count} Dateien aus Z:\\Amateurfunk\\Funk Wiki analysiert -> {len(rows)} Funk-, Satelliten-, Airport- & Kurzwellen-Eintraege in {OUT_JSONL}!")

if __name__ == "__main__":
    main()
