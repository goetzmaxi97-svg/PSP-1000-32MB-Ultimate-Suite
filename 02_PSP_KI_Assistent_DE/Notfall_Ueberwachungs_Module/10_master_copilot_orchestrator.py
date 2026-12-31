#!/usr/bin/env python3
import importlib.util, os, platform, sqlite3, subprocess, threading, time
from http.server import HTTPServer
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
DB_PATH = str(BASE_DIR / "copilot_blackbox.db")

def load_mod(filename, mod_name):
    spec = importlib.util.spec_from_file_location(mod_name, str(BASE_DIR / filename))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod

m_weather = load_mod("03_weather_fusion_alert.py", "m_weather")
m_power = load_mod("04_power_watchdog.py", "m_power")
m_hud = load_mod("09_blackbox_and_hud.py", "m_hud")

def speak_offline(text):
    print(f"[TTS-ALARM] {text}")
    try:
        if platform.system() == "Windows":
            ps = f"Add-Type -AssemblyName System.Speech; (New-Object System.Speech.Synthesis.SpeechSynthesizer).Speak('{text}')"
            subprocess.Popen(["powershell", "-NoProfile", "-Command", ps])
        else:
            subprocess.Popen(["espeak-ng", "-v", "de", text])
    except Exception:
        pass

def watchdog_loop():
    m_hud.log_event("ORCHESTRATOR", 1, "Master-Co-Pilot gestartet (Standort: Haiming JN68KF)", DB_PATH)
    while True:
        # 1. Selbstheilungs-Skript (Speicher & Decoder) ausfuehren
        heal_sh = BASE_DIR / "05_sdr_self_heal.sh"
        if heal_sh.exists() and platform.system() != "Windows":
            subprocess.run(["bash", str(heal_sh)], check=False)

        # 2. Beispiel-Zyklus fuer Energie- & Wetter-Check (hier an echte Sensoren/USV koppeln)
        pwr_msg = m_power.check_battery_and_shed(volt=12.8, ah_total=100.0, load_w=15.0, ac_ok=True)
        if "PRIO 3" in pwr_msg:
            m_hud.log_event("POWER", 3, pwr_msg, DB_PATH)
            speak_offline(pwr_msg)

        time.sleep(15)

if __name__ == "__main__":
    t = threading.Thread(target=watchdog_loop, daemon=True)
    t.start()
    print("Master-Co-Pilot aktiv -> Notfall-Web-HUD laeuft auf http://127.0.0.1:8090")
    HTTPServer(("0.0.0.0", 8090), m_hud.HudHandler).serve_forever()
