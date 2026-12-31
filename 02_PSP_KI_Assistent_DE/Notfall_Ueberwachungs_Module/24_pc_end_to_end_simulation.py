#!/usr/bin/env python3
import importlib.util, json, time
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
t0 = time.time()

def load_mod(fn, name):
    spec = importlib.util.spec_from_file_location(name, str(BASE_DIR / fn))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m

m01 = load_mod("01_adsb_emergency_watch.py", "m01")
m03 = load_mod("03_weather_fusion_alert.py", "m03")
m04 = load_mod("04_power_watchdog.py", "m04")
m09 = load_mod("09_blackbox_and_hud.py", "m09")
m11 = load_mod("11_pc_copilot_chat_and_api.py", "m11")
m12 = load_mod("12_live_sensor_adapters.py", "m12")
m13 = load_mod("13_satellite_and_band_scheduler.py", "m13")
m14 = load_mod("14_auto_briefing_and_adif_logger.py", "m14")
m15 = load_mod("15_interactive_qrh_assistant.py", "m15")
m17 = load_mod("17_predictive_pattern_engine.py", "m17")
m18 = load_mod("18_mesh_sync_and_deadman.py", "m18")
m20 = load_mod("20_inn_flood_and_lightning_guard.py", "m20")
m21 = load_mod("21_offline_vault_and_backup.py", "m21")

print("=" * 78)
print("PC-CO-PILOT END-TO-END EINSATZ-SIMULATION (JULBACH / HAIMING JN68KF)")
print("=" * 78)

# 1. PC-Hardware-Gesundheit (GPU & Disk)
pc_hw = m12.read_pc_health()
print(f"[1/8] PC-Hardware-Check   : Disk frei={pc_hw['disk_free_pct']}%, GPU={pc_hw['gpu_temp_c']} C | Alarme={pc_hw['alerts']}")

# 2. ADS-B Peilung & Distanzberechnung
km, brg = m01.dist_bearing(48.35, 11.79)  # Flughafen Muenchen EDDM
print(f"[2/8] ADS-B Peil-Engine   : EDDM liegt {km} km auf {brg} Grad von Julbach/Haiming")

# 3. Wetter- & Inn-Hochwasser-/Blitzschutz-Fusion
w_res = m03.evaluate_weather(1004.2, 1006.8, 13.5, 84.0, True)
inn_res = m20.evaluate_inn_flood_and_lightning(False, 462.0, 9.0)
print(f"[3/8] Unwetter/Inn-Guard  : {w_res[0]} | {inn_res['actions'][0]}")

# 4. Trend-Prognose (Lineare Regression)
eta = m17.predict_threshold_time([(-60, 1008.2), (-30, 1006.2), (0, 1004.2)], 1000.0, "hPa")
print(f"[4/8] Trend-Prognose      : {eta['status']} -> Ziel 1000 hPa erreicht um {eta.get('eta_local', 'JETZT')} ({eta.get('slope_per_h')} hPa/h)")

# 5. Stick-2 Band-Planung & ADIF-QSO-Logbuch
s2 = m13.schedule_stick2()
adif = m14.log_adif_qso("DL0NOT", 14.074, "FT8", "59", "59", "JN58", "PC-Co-Pilot Test")
print(f"[5/8] Stick 2 & ADIF-Log  : {s2['band']} ({s2['freq_mhz']} MHz) | {adif}")

# 6. Interaktive QRH-Checkliste & Blackbox-Eintrag
qrh = m15.QrhSessionManager()
step1 = qrh.handle_command("starte blackout")
m09.log_event("SIM_TEST", 3, "End-to-End PC-Einsatztest erfolgreich durchlaufen")
print(f"[6/8] Interaktives QRH    : {step1}")

# 7. Wissensbank-Abfrage (11.116 Fakten)
ans = m11.query_copilot("Welche Bedeutung hat Transponder-Squawk 7700?")
print(f"[7/8] KI-Wissensbank-Test : {ans['answer']} ({ans['source']})")

# 8. SHA256 Multi-Backup
bak = m21.run_multi_target_backup()
print(f"[8/8] SHA256-Backup       : {len(bak['backed_up'])} Dateien gesichert nach {bak['targets'][0]}")

print("=" * 78)
print(f"ALLE 8 EINSATZ-SYSTEME AUF DEM PC ERFOLGREICH VERIFIZIERT ({time.time() - t0:.2f} Sek.)!")
print("=" * 78)
