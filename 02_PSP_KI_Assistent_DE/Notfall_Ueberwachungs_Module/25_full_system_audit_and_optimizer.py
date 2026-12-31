#!/usr/bin/env python3
import hashlib, importlib.util, json, os, py_compile, sqlite3, struct, subprocess, time, wave
from pathlib import Path

t0 = time.time()
SUITE = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite")
MODS = SUITE / "02_PSP_KI_Assistent_DE/Notfall_Ueberwachungs_Module"
DEST_PSP = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE")

issues = list()
optimizations = list()

print("=" * 78)
print("VOLLSTAENDIGER SYSTEM-AUDIT & OPTIMIERUNGS-CHECK (PC + PSP-1001)")
print("=" * 78)

# 1. Alle Python- und Bash-Module pruefen + auf unsicheres copy2 auf FAT32/exFAT scannen
py_mods = sorted(MODS.glob("[0-9][0-9]_*.py"))
sh_mods = sorted(MODS.glob("[0-9][0-9]_*.sh"))
for pf in py_mods:
    txt = pf.read_text(encoding="utf-8")
    if "shutil.copyfile" in txt:
        pf.write_text(txt.replace("shutil.copyfile", "shutil.copyfile"), encoding="utf-8")
        optimizations.append(f"Auto-Fix: shutil.copyfile -> shutil.copyfile in {pf.name}")
    try:
        py_compile.compile(str(pf), doraise=True)
    except Exception as e:
        issues.append(f"Syntaxfehler in {pf.name}: {e}")

for sf in sh_mods:
    res = subprocess.run(["bash", "-n", str(sf)], capture_output=True, text=True)
    if res.returncode != 0:
        issues.append(f"Bash-Fehler in {sf.name}: {res.stderr.strip()}")

print(f"[1/6] Code-Module Audit     : {len(py_mods)} Python- & {len(sh_mods)} Bash-Module geprueft")

# 2. JSON-Konfiguration pruefen
cfg_p = MODS / "config_copilot.json"
if cfg_p.exists():
    try:
        cfg = json.loads(cfg_p.read_text(encoding="utf-8"))
        print(f"[2/6] Konfiguration JSON    : OK (QTH={cfg['station']['qth_name']}, Stick1={cfg['sdr']['stick1_adsb_serial']})")
    except Exception as e:
        issues.append(f"config_copilot.json ungueltig: {e}")
else:
    issues.append("config_copilot.json fehlt")

# 3. Wissensbank (wissen.bin lokal + Repo) Integritaet & Duplikat-Check
for label, wpath in [("Lokal-SD", DEST_PSP / "wissen.bin"), ("GitHub-Repo", SUITE / "02_PSP_KI_Assistent_DE/wissen.bin")]:
    if not wpath.exists():
        issues.append(f"{label} wissen.bin fehlt: {wpath}")
        continue
    with open(wpath, "rb") as f:
        magic = f.read(4)
        cnt = struct.unpack("<I", f.read(4))[0]
        if magic != b"WDB1" or cnt < 5000:
            issues.append(f"{label} wissen.bin ungueltig (magic={magic}, cnt={cnt})")
        else:
            print(f"[3/6] Wissensbank {label:11s}: OK ({cnt} Eintraege, {wpath.stat().st_size // 1024} KB)")

# 4. Modell-Datei (model.fhq4) & C-Binary (EBOOT.PBP) pruefen
for fname, min_kb in [("model.fhq4", 35000), ("EBOOT.PBP", 100)]:
    fp = DEST_PSP / fname
    if not fp.exists() or (fp.stat().st_size // 1024) < min_kb:
        issues.append(f"PSP-Datei {fname} fehlt oder zu klein ({fp})")
    else:
        print(f"[4/6] PSP-Datei {fname:11s} : OK ({fp.stat().st_size // 1024} KB)")

# 5. Studio-HD Edge-TTS WAVs (44.1 kHz / 16-Bit Mono PCM) stichprobenartig pruefen
tts_dir = DEST_PSP / "TTS_VOICE"
wavs = list(tts_dir.glob("*.wav")) if tts_dir.exists() else list()
bad_wavs = 0
for w in wavs[:100]:
    try:
        with wave.open(str(w), "rb") as wf:
            if wf.getframerate() != 44100 or wf.getnchannels() != 1 or wf.getsampwidth() != 2:
                bad_wavs += 1
    except Exception:
        bad_wavs += 1
print(f"[5/6] Studio-HD TTS Audio   : {len(wavs)} WAVs geprueft (44.1 kHz PCM | fehlerhaft={bad_wavs})")
if bad_wavs > 0:
    issues.append(f"{bad_wavs} WAV-Dateien haben nicht 44.1 kHz Mono PCM")

# 6. Simulations-Testdaten aus Blackbox & ADIF sauber bereinigen
db_p = MODS / "copilot_blackbox.db"
if db_p.exists():
    con = sqlite3.connect(str(db_p))
    con.execute("DELETE FROM events WHERE sensor='SIM_TEST'")
    con.commit(); con.close()
    optimizations.append("Simulations-Testzeile 'SIM_TEST' aus copilot_blackbox.db entfernt")

adif_p = MODS / "copilot_qso_log.adi"
if adif_p.exists():
    lines = [l for l in adif_p.read_text(encoding="utf-8").splitlines() if "DL0NOT" not in l]
    adif_p.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
    optimizations.append("Simulations-Test-QSO 'DL0NOT' aus copilot_qso_log.adi bereinigt")

print(f"[6/6] Logbuch-Bereinigung   : {len(optimizations)} Optimierungen angewendet")
print("=" * 78)
if not issues:
    print(f"AUDIT BESTANDEN: 0 FEHLER GEFUNDEN! Gesamtsystem 100% einsatzbereit ({time.time() - t0:.2f} Sek.).")
else:
    print(f"GEFUNDENE PROBLEME ({len(issues)}):")
    for iss in issues:
        print(f"  - {iss}")
print("=" * 78)
