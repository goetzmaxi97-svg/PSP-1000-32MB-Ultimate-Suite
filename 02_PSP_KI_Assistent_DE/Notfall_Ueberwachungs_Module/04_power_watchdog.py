#!/usr/bin/env python3
import subprocess

def check_battery_and_shed(volt, ah_total=100.0, load_w=15.0, ac_ok=True):
    soc = max(0.0, min(100.0, (volt - 11.2) / (13.4 - 11.2) * 100.0))
    hours_left = round((volt * ah_total * (soc / 100.0) * 0.9) / max(1.0, load_w), 1)
    if not ac_ok and soc <= 20.0:
        subprocess.run(["pkill", "-f", "gpu_heavy_worker"], check=False)
        return f"PRIO 3 LASTABWURF AKTIV: {volt:.2f}V ({soc:.0f}%), Restlaufzeit {hours_left}h -> QRP 5W & Funkwache!"
    return f"STROM STATUS: AC={'OK' if ac_ok else 'AKKU'}, {volt:.2f}V ({soc:.0f}%), Restlaufzeit {hours_left}h."

if __name__ == "__main__":
    print(check_battery_and_shed(11.6, 50.0, 12.0, False))
