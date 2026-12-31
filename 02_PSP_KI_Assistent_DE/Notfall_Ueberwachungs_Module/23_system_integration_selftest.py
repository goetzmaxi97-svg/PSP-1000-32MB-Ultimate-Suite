#!/usr/bin/env python3
import importlib.util, py_compile, subprocess, time
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
t0 = time.time()

py_files = sorted(p for p in BASE_DIR.glob("[0-9][0-9]_*.py") if p.name != "23_system_integration_selftest.py")
sh_files = sorted(BASE_DIR.glob("[0-9][0-9]_*.sh"))

ok_cnt = 0
print("=" * 74)
print("AUTONOMER CO-PILOT — GESAMTSYSTEM-SELBSTTEST (ALLE MODULE)")
print("=" * 74)

for pf in py_files:
    try:
        py_compile.compile(str(pf), doraise=True)
        spec = importlib.util.spec_from_file_location(pf.stem, str(pf))
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        ok_cnt += 1
        print(f"  [OK] {pf.name}")
    except Exception as e:
        print(f"  [FEHLER] {pf.name}: {e}")

for sf in sh_files:
    res = subprocess.run(["bash", "-n", str(sf)], capture_output=True, text=True)
    if res.returncode == 0:
        ok_cnt += 1
        print(f"  [OK] {sf.name}")
    else:
        print(f"  [FEHLER] {sf.name}: {res.stderr.strip()}")

total_mods = len(py_files) + len(sh_files)
print("=" * 74)
print(f"ERGEBNIS: {ok_cnt} / {total_mods} Co-Pilot-Module fehlerfrei geprueft ({time.time() - t0:.2f} Sek.)!")
print("=" * 74)
