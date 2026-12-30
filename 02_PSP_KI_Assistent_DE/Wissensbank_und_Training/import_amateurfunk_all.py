import os, re, subprocess, zipfile

ROOT_DIR   = "/mnt/z/Amateurfunk"
OUT_JSONL  = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training/psp_amateurfunk_full_v30.jsonl"
SDR_CSVS   = [
    "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/11_SDRPlusPlus_PSP1000/freq_lists.csv",
    "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/SDR/freq_lists.csv"
]
AUDIO_DEST = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/MUSIC/Amateurfunk_Archiv"
SYS_MSG    = "Du bist ein praeziser deutscher Offline-Assistent auf der Sony PSP-1001. Antworte in klaren, vollstaendigen deutschen Saetzen."

AUDIO_EXTS = {".wav", ".mp3", ".ogg", ".flac", ".m4a", ".aac", ".wma"}
DOC_EXTS   = {".txt", ".md", ".csv", ".tsv", ".json", ".ini", ".cfg", ".log", ".htm", ".html", ".xml", ".docx", ".pdf"}

KNOWN_STATIONS = {
    "uvb": ("UVB-76 (The Buzzer)", "4625 kHz USB", "Russischer Kurzwellen-Militaer- und Zahlensender mit charakteristischem Summton und gelegentlichen russischen Sprachdurchsagen."),
    "buzzer": ("UVB-76 (The Buzzer)", "4625 kHz USB", "Bekannter russischer Kurzwellensender auf 4625 kHz USB mit dauerhaftem Summton."),
    "e07": ("Zahlensender E07 (English Man)", "Kurzwelle USB", "Mutmasslich russischer Zahlensender in englischer Sprache mit fuenfstelligen Zahlengruppen."),
    "e11": ("Zahlensender E11 (Oblique)", "Kurzwelle USB", "Polnischer Zahlensender mit weiblicher englischer Stimme und markantem Einleitungston."),
    "g06": ("Zahlensender G06 (German Lady)", "Kurzwelle USB", "Deutschsprachiger Zahlensender mit weiblicher Stimme und fuenfstelligen Zahlengruppen."),
    "s06": ("Zahlensender S06 (Russian Man)", "Kurzwelle USB", "Russischsprachiger Zahlensender mit maennlicher Stimme und Zahlengruppen."),
    "hm01": ("Zahlensender HM01", "Kurzwelle AM/USB", "Kubanischer Zahlensender mit weiblicher spanischer Stimme und digitalen RDFT-Toenen."),
    "pip": ("The Pip (S30)", "5448 / 3756 kHz USB", "Russischer Kurzwellen-Militaersender mit schnellem Piepton im Takt von etwa 50 Impulsen pro Minute."),
    "wheel": ("Squeaky Wheel (S32)", "5473 / 3828 kHz USB", "Russischer Kurzwellen-Militaersender mit zweitonigem Quietsch-Signal."),
    "dcf77": ("Zeitzeichensender DCF77", "77.5 kHz", "Deutscher Langwellen-Zeitzeichensender in Mainflingen bei Frankfurt zur Funkuhr-Synchronisation."),
    "volmet": ("VOLMET Flugwetter", "Kurzwelle USB", "Kontinuierliche Wetterberichte fuer Luftfahrzeuge auf Kurzwellen-Frequenzen."),
    "hfdl": ("HFDL Kurzwellen-Datenfunk", "Kurzwelle USB", "High Frequency Data Link fuer weltweite Flugzeug-Positions- und Textmeldungen ueber Ozeanen."),
    "navtex": ("NAVTEX Seewetter & Warnungen", "518 / 490 kHz", "Internationales digitales System zur Verbreitung von nautischen Warnungen und Seewetterberichten.")
}

def read_doc(path):
    ext = os.path.splitext(path)[1].lower()
    try:
        if ext in {".txt", ".md", ".csv", ".tsv", ".json", ".ini", ".cfg", ".log", ".htm", ".html", ".xml"}:
            raw = open(path, "r", encoding="utf-8", errors="ignore").read()
            return re.sub(r"<[^>]+>", " ", raw) if ext in {".htm", ".html", ".xml"} else raw
        if ext == ".docx":
            with zipfile.ZipFile(path) as zf:
                return re.sub(r"<[^>]+>", " ", zf.read("word/document.xml").decode("utf-8", errors="ignore"))
        if ext == ".pdf":
            import pypdf
            r = pypdf.PdfReader(path)
            return "\n".join(pg.extract_text() or "" for pg in r.pages[:60])
    except Exception:
        return ""
    return ""

def main():
    if not os.path.exists(ROOT_DIR):
        print("Z:\\Amateurfunk nicht gefunden.")
        return
    os.makedirs(AUDIO_DEST, exist_ok=True)
    rows, seen_q, sdr_new, audio_files, doc_count = [], set(), {}, [], 0

    for root, _, files in os.walk(ROOT_DIR):
        rel = os.path.relpath(root, ROOT_DIR)
        is_fw = rel.startswith("Funk Wiki")
        for fn in sorted(files):
            fp = os.path.join(root, fn)
            ext = os.path.splitext(fn)[1].lower()
            bc = os.path.splitext(fn)[0].replace("_", " ").replace("-", " ").strip()

            if ext in AUDIO_EXTS:
                audio_files.append((rel, fn, fp, bc))
                low = f"{rel} {fn}".lower()
                fm = re.search(r"(\d{2,5}(?:[.,]\d{1,3})?)\s*(khz|mhz)", low)
                fstr = f"{fm.group(1).replace(',', '.')} {fm.group(2).upper()}" if fm else ""
                st = next((v for k, v in KNOWN_STATIONS.items() if k in low), None)
                if st:
                    q = f"Was ist der Sender {st[0]} ({bc})?"
                    a = f"{st[0]} sendet auf {fstr or st[1]}: {st[2]} Eine Audio-Aufnahme ({fn}) liegt im Archiv unter {rel}."
                else:
                    q = f"Was enthaelt die Funk-Audioaufnahme {bc} ({rel})?"
                    a = f"Die Funk-Mitschnitt-Datei {fn} aus dem Ordner {rel}" + (f" auf {fstr}" if fstr else "") + " dokumentiert ein reales Kurzwellen- oder Funksignal."
                if q.lower() not in seen_q:
                    seen_q.add(q.lower())
                    rows.append({"messages": [{"role": "system", "content": SYS_MSG}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]})
                if fm:
                    fh = int(round(float(fm.group(1).replace(",", ".")) * (1000 if fm.group(2) == "khz" else 1_000_000)))
                    if 100_000 <= fh <= 3_500_000_000:
                        sdr_new[fh] = (fh, "USB" if fh < 30_000_000 else "NFM", f"Mitschnitt: {bc}"[:44])

            elif ext in DOC_EXTS and not is_fw:
                txt = read_doc(fp)
                if not txt or len(txt.strip()) < 25: continue
                doc_count += 1
                for ls in txt.splitlines():
                    ls = re.sub(r"\s+", " ", ls).strip()
                    if 10 <= len(ls) <= 220:
                        mf = re.search(r"(\d{1,5}[.,]\d{1,4})\s*(khz|mhz|ghz)", ls, re.I)
                        if mf:
                            fv, fu = mf.group(1).replace(",", "."), mf.group(2).upper()
                            desc = re.sub(r"^\d{1,5}[.,]\d{1,4}\s*(khz|mhz|ghz)\s*[-:;|]?\s*", "", ls, flags=re.I).strip()
                            if len(desc) >= 6:
                                q = f"Welche Funkstation nutzt {fv} {fu} ({bc})?"
                                a = f"Auf {fv} {fu} arbeitet laut {bc} ({rel}): {desc}."
                                if q.lower() not in seen_q and len(a) <= 320:
                                    seen_q.add(q.lower())
                                    rows.append({"messages": [{"role": "system", "content": SYS_MSG}, {"role": "user", "content": q}, {"role": "assistant", "content": a}]})
                                fh = int(round(float(fv) * (1000 if fu=="KHZ" else (1_000_000 if fu=="MHZ" else 1_000_000_000))))
                                if 100_000 <= fh <= 3_500_000_000:
                                    sdr_new[fh] = (fh, "USB" if fh < 30_000_000 else "NFM", f"{rel}: {desc}"[:44])

    copied = 0
    for rel, fn, fp, bc in audio_files[:25]:
        out_mp3 = os.path.join(AUDIO_DEST, re.sub(r"[^A-Za-z0-9._-]", "_", os.path.splitext(fn)[0]) + ".mp3")
        if not os.path.exists(out_mp3):
            subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", fp, "-t", "45", "-ar", "44100", "-ac", "1", "-b:a", "128k", out_mp3], check=False)
        if os.path.exists(out_mp3): copied += 1

    if len(rows) > 350:
        rows = rows[::max(1, len(rows)//350)][:350]
    with open(OUT_JSONL, "w", encoding="utf-8") as f:
        for r in rows: f.write(json.dumps(r, ensure_ascii=False) + "\n")

    for csv_p in SDR_CSVS:
        if os.path.exists(csv_p) and sdr_new:
            ex = open(csv_p, encoding="utf-8").read()
            add = [f"{fh},{md},{lb.replace(',', ' ')}" for fh, md, lb in sorted(sdr_new.values()) if str(fh) not in ex]
            if add:
                with open(csv_p, "a", encoding="utf-8") as cf: cf.write("\n".join(add) + "\n")

    print(f"FERTIG! {doc_count} Dokumente & {len(audio_files)} Audioaufnahmen -> {len(rows)} Wissensbank-Eintraege, {len(sdr_new)} SDR-Frequenzen & {copied} WaveOS-MP3s!")

if __name__ == "__main__":
    main()
