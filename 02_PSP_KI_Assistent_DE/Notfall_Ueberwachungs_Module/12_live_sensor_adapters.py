#!/usr/bin/env python3
import json, shutil, subprocess

def read_pc_health():
    total, used, free = shutil.disk_usage("/")
    free_pct = round(free * 100.0 / total, 1)
    gpu_temp = None
    try:
        out = subprocess.check_output(["nvidia-smi", "--query-gpu=temperature.gpu", "--format=csv,noheader,nounits"], timeout=3).decode().strip()
        gpu_temp = int(out.splitlines()[0])
    except Exception:
        pass
    alerts = list()
    if free_pct < 5.0:
        alerts.append(f"PRIO 3 SPEICHERKRITISCH: Nur noch {free_pct}% frei!")
    if gpu_temp is not None and gpu_temp >= 88:
        alerts.append(f"PRIO 3 THERMISCHER ALARM: GPU-Temperatur {gpu_temp} Grad!")
    return {"disk_free_pct": free_pct, "gpu_temp_c": gpu_temp, "alerts": alerts}

if __name__ == "__main__":
    print(json.dumps(read_pc_health(), indent=2))
