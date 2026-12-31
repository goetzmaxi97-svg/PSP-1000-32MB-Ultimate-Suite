#!/usr/bin/env python3
import hashlib, json, os, shutil, time
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
FILES_TO_BACKUP = ["copilot_blackbox.db", "copilot_qso_log.adi", "deadman_state.json"]

def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()[:16]

def run_multi_target_backup() -> dict:
    ts = time.strftime("%Y%m%d_%H%M%S")
    local_bak = BASE_DIR / "backups" / ts
    local_bak.mkdir(parents=True, exist_ok=True)
    targets = [local_bak]
    for extra in [Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/BACKUP_COPILOT"), Path("/mnt/f/BACKUP_COPILOT")]:
        if extra.parent.exists():
            extra.mkdir(parents=True, exist_ok=True)
            targets.append(extra)

    copied = list()
    for fname in FILES_TO_BACKUP:
        src = BASE_DIR / fname
        if src.exists():
            digest = sha256_file(src)
            for tgt in targets:
                shutil.copyfile(src, tgt / fname)
            copied.append(f"{fname} (sha256:{digest})")
    return {"timestamp": ts, "targets": [str(t) for t in targets], "backed_up": copied}

if __name__ == "__main__":
    print(json.dumps(run_multi_target_backup(), indent=2))
