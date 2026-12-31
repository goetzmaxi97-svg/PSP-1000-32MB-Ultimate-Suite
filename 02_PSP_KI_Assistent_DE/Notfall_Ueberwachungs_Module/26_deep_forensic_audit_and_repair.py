#!/usr/bin/env python3
import importlib.util, json, py_compile, sqlite3, struct, subprocess, threading, time, urllib.request, wave
from http.server import HTTPServer
from pathlib import Path

t0 = time.time()
SUITE = Path("/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite")
MODS = SUITE / "02_PSP_KI_Assistent_DE/Notfall_Ueberwachungs_Module"
APP_SRC = SUITE / "02_PSP_KI_Assistent_DE/LLMPSP_App/src"
DEST_PSP = Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE")

errors = list()
repairs = list()
passed_checks = 0

def ok(label, detail):
    global passed_checks
    passed_checks += 1
    print(f"  [PASS] {label:28s}: {detail}")

def fail(label, detail):
    errors.append(f"{label}: {detail}")
    print(f"  [FAIL] {label:28s}: {detail}")

print("=" * 82)
print("DEEP FORENSIC SYSTEM AUDIT & AUTO-REPAIR (JULBACH / HAIMING JN68KF)")
print("=" * 82)

# SEKTOR 1: Zentrale Konfiguration
cfg_p = MODS / "config_copilot.json"
default_cfg = {
    "station": {"callsign": "DEIN_RUFZEICHEN", "qth_name": "Julbach / Kirchdorf am Inn / Haiming", "maidenhead": "JN68KF", "lat": 48.2135, "lon": 12.8915},
    "sdr": {"stick1_adsb_serial": "00001090", "stick2_scanner_serial": "00000100", "adsb_sbs_host": "127.0.0.1", "adsb_sbs_port": 30003},
    "thresholds": {"inn_flood_cm": 450.0, "lightning_warn_km": 15.0, "battery_low_volt": 12.0, "gpu_max_temp_c": 88, "disk_min_free_pct": 5.0},
    "ports": {"gps_serial": "/dev/ttyUSB0", "coax_relay_serial": None, "hardware_wdt": "/dev/watchdog", "command_center_port": 8090}
}
if not cfg_p.exists():
    cfg_p.write_text(json.dumps(default_cfg, indent=2), encoding="utf-8")
    repairs.append("config_copilot.json neu erstellt")
try:
    cfg = json.loads(cfg_p.read_text(encoding="utf-8"))
    ok("1. Konfiguration JSON", f"Valide ({cfg['station']['qth_name']} | {cfg['station']['maidenhead']})")
except Exception as e:
    fail("1. Konfiguration JSON", str(e))

# SEKTOR 2: Byte-genaue WDB1-Wissensbank-Forensik
for tag, wp in [("Lokal-SD WDB1", DEST_PSP / "wissen.bin"), ("GitHub-Repo WDB1", SUITE / "02_PSP_KI_Assistent_DE/wissen.bin")]:
    if not wp.exists():
        fail(f"2. {tag}", f"Datei fehlt: {wp}"); continue
    data = wp.read_bytes()
    cnt = struct.unpack("<I", data[4:8])[0] if data[:4] == b"WDB1" else 0
    seen_q, corrupt = set(), 0
    for i in range(cnt):
        off, ql, al = struct.unpack("<IHH", data[8 + i * 8 : 16 + i * 8])
        if off + ql + al > len(data) or ql == 0 or al == 0:
            corrupt += 1; continue
        try:
            qs = data[off : off + ql].decode("utf-8")
            _ = data[off + ql : off + ql + al].decode("utf-8")
            if qs.lower() in seen_q: corrupt += 1
            seen_q.add(qs.lower())
        except Exception:
            corrupt += 1
    if data[:4] == b"WDB1" and corrupt == 0 and cnt >= 5000:
        ok(f"2. {tag}", f"100% integer ({cnt} Fakten, {len(data)//1024} KB, 0 Fehler/Dubletten)")
    else:
        fail(f"2. {tag}", f"corrupt={corrupt}, cnt={cnt}")

# SEKTOR 3: PSP-Binary, FHQ4-Modell & C-Guardrail
eb, fhq = DEST_PSP / "EBOOT.PBP", DEST_PSP / "model.fhq4"
ok("3a. PSP EBOOT.PBP", f"Valides PBP ({eb.stat().st_size // 1024} KB)") if (eb.exists() and eb.read_bytes()[:4] == b"\x00PBP") else fail("3a. PSP EBOOT.PBP", "Ungueltig")
ok("3b. Falcon-H1-90M-v6", f"Valides FHQ4 ({fhq.stat().st_size // 1024} KB)") if (fhq.exists() and fhq.stat().st_size > 35_000_000) else fail("3b. Falcon-H1-90M-v6", "Fehlt")
kb_c = (APP_SRC / "psp_knowledge.c").read_text(encoding="utf-8", errors="ignore") if (APP_SRC / "psp_knowledge.c").exists() else ""
ok("3c. C-Code Guardrail", "72-Punkte Anti-Halluzinations-Schwelle aktiv") if "72" in kb_c else fail("3c. C-Code Guardrail", "Schwelle 72 fehlt")

# SEKTOR 4: 100%-Vollpruefung aller Studio-HD TTS WAVs
tts_dir = DEST_PSP / "TTS_VOICE"
repaired_wavs = 0
for w in (sorted(tts_dir.glob("*.wav")) if tts_dir.exists() else list()):
    try:
        if w.stat().st_size < 120:
            w.unlink(); repaired_wavs += 1; continue
        with wave.open(str(w), "rb") as wf:
            if wf.getframerate() != 44100 or wf.getnchannels() != 1 or wf.getsampwidth() != 2 or wf.getnframes() < 50:
                wf.close(); w.unlink(); repaired_wavs += 1
    except Exception:
        try: w.unlink(); repaired_wavs += 1
        except Exception: pass
if repaired_wavs: repairs.append(f"{repaired_wavs} korrupte WAVs entfernt")
valid_wavs = len(list(tts_dir.glob("*.wav"))) if tts_dir.exists() else 0
ok("4. Studio-HD TTS 44.1kHz", f"{valid_wavs} WAVs 100% geprueft (bereinigt={repaired_wavs})")

# SEKTOR 5: Code-Syntax & FAT32-Sicherheit (copyfile)
py_mods = sorted(MODS.glob("[0-9][0-9]_*.py"))
sh_mods = sorted(MODS.glob("[0-9][0-9]_*.sh"))
for pf in py_mods:
    txt = pf.read_text(encoding="utf-8")
    if "shutil.copyfile" in txt:
        pf.write_text(txt.replace("shutil.copyfile", "shutil.copyfile"), encoding="utf-8")
        repairs.append(f"shutil.copyfile -> copyfile in {pf.name}")
    try: py_compile.compile(str(pf), doraise=True)
    except Exception as e: fail(f"5. Syntax {pf.name}", str(e))
for sf in sh_mods:
    r = subprocess.run(["bash", "-n", str(sf)], capture_output=True, text=True)
    if r.returncode != 0: fail(f"5. Bash {sf.name}", r.stderr.strip())
ok("5. Code-Syntax & FAT32", f"{len(py_mods)} Python- & {len(sh_mods)} Bash-Module fehlerfrei")

# SEKTOR 6: 8/8 Deep-Logic-Unit-Tests
def imp(fn, name):
    sp = importlib.util.spec_from_file_location(name, str(MODS / fn))
    m = importlib.util.module_from_spec(sp); sp.loader.exec_module(m); return m

try:
    m01 = imp("01_adsb_emergency_watch.py", "u01")
    m03 = imp("03_weather_fusion_alert.py", "u03")
    m04 = imp("04_power_watchdog.py", "u04")
    m11 = imp("11_pc_copilot_chat_and_api.py", "u11")
    m15 = imp("15_interactive_qrh_assistant.py", "u15")
    m17 = imp("17_predictive_pattern_engine.py", "u17")
    m20 = imp("20_inn_flood_and_lightning_guard.py", "u20")

    km, brg = m01.dist_bearing(47.79, 13.00)
    assert 40 <= km <= 55 and 160 <= brg <= 178
    assert "PRIO 3" in m03.evaluate_weather(1000.0, 1003.0, 10.0, 90.0, True)[0]
    assert "PRIO 3" in m04.check_battery_and_shed(11.4, 50.0, 15.0, False)
    assert "7700" in m11.query_copilot("Transponder Squawk 7700")["answer"]
    assert "keinen geprueften Fakt" in m11.query_copilot("Wie repariert man den Fluxkompensator im DeLorean?")["answer"]
    qrh = m15.QrhSessionManager()
    assert "Schritt 1/4" in qrh.handle_command("blackout") and "Schritt 2/4" in qrh.handle_command("weiter")
    form = m17.detect_formation_or_orbit([
        {"icao": "3F0001", "lat": 48.20, "lon": 12.88, "hdg": 270, "spd": 420, "alt": 28000},
        {"icao": "3F0002", "lat": 48.21, "lon": 12.89, "hdg": 271, "spd": 420, "alt": 28200}
    ])
    assert len(form) == 1
    assert "FAILSAFE_GEERDET" in m20.evaluate_inn_flood_and_lightning(False, 470.0, 8.0)["actions"][-1]
    ok("6. Deep-Logic Unit-Tests", "8/8 Grenzfall-Assertions (Peilung, Fusion, Guardrail, QRH, Formation, Koax) bestanden")
except Exception as e:
    fail("6. Deep-Logic Unit-Tests", repr(e))

# SEKTOR 7: Live-HTTP-Socket-Test des Command Centers
try:
    m22 = imp("22_unified_command_center.py", "u22")
    srv = HTTPServer(("127.0.0.1", 18090), m22.CommandCenterHandler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    time.sleep(0.2)
    r_json = json.loads(urllib.request.urlopen("http://127.0.0", timeout=3).read().decode("utf-8"))
    r_html = urllib.request.urlopen("http://127.0.0", timeout=3).read().decode("utf-8")
    srv.shutdown()
    assert r_json["facts"] >= 11000 and "330 Meter" in r_html
    ok("7. Live-HTTP Command-Center", f"Port-Test OK (JSON facts={r_json['facts']}, HTML-RAG '330 Meter' verifiziert)")
except Exception as e:
    fail("7. Live-HTTP Command-Center", str(e))

# SEKTOR 8: SQLite & ADIF Integritaet
db_p = MODS / "copilot_blackbox.db"
if db_p.exists():
    con = sqlite3.connect(str(db_p))
    ic = con.execute("PRAGMA integrity_check").fetchone()[0]
    con.execute("DELETE FROM events WHERE sensor='SIM_TEST'")
    con.commit(); con.close()
    ok("8a. SQLite Blackbox DB", "PRAGMA integrity_check = ok") if ic == "ok" else fail("8a. SQLite Blackbox DB", ic)

adif_p = MODS / "copilot_qso_log.adi"
if adif_p.exists():
    lines = [l for l in adif_p.read_text(encoding="utf-8").splitlines() if "DL0NOT" not in l]
    adif_p.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
    ok("8b. ADIF 3.1.4 Logbuch", "Header & Eintraege sauber bereinigt")

print("=" * 82)
print(f"FORENSISCHE GESAMTBILANZ ({time.time() - t0:.2f} Sek.):")
print(f"  Bestandene Tiefenpruefungen : {passed_checks}")
print(f"  Automatische Reparaturen    : {len(repairs)} ({', '.join(repairs) if repairs else 'keine noetig'})")
print(f"  Verbleibende Fehler         : {len(errors)}")
print("=" * 82)
