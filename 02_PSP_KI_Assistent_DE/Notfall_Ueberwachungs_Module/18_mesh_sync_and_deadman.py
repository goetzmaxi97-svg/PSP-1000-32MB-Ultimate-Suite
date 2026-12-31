#!/usr/bin/env python3
import json, sqlite3, time
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
DB_PATH = str(BASE_DIR / "copilot_blackbox.db")
STATE_FILE = BASE_DIR / "deadman_state.json"

def build_mesh_packet(callsign="OPERATOR", grid="JN68KF") -> dict:
    last_alerts = list()
    try:
        con = sqlite3.connect(DB_PATH)
        last_alerts = [f"P{r[0]} {r[1]}: {r[2]}" for r in con.execute("SELECT prio, sensor, msg FROM events ORDER BY rowid DESC LIMIT 3").fetchall()]
        con.close()
    except Exception:
        pass
    return {
        "node": callsign,
        "qth": grid,
        "ts_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "alerts": last_alerts
    }

class DeadManWatchdog:
    def __init__(self, timeout_sec: int = 7200):
        self.timeout_sec = timeout_sec
        self.last_checkin = time.time()
        self.armed = False

    def arm(self, enabled: bool = True, timeout_sec: int = 7200):
        self.armed = enabled
        self.timeout_sec = timeout_sec
        self.last_checkin = time.time()
        STATE_FILE.write_text(json.dumps({"armed": self.armed, "timeout_sec": self.timeout_sec, "last_checkin": self.last_checkin}))

    def checkin(self):
        self.last_checkin = time.time()
        STATE_FILE.write_text(json.dumps({"armed": self.armed, "timeout_sec": self.timeout_sec, "last_checkin": self.last_checkin}))
        return "DEAD-MAN-TIMER ZURUECKGESETZT -> OPERATOR AKTIV"

    def evaluate(self) -> dict:
        if not self.armed:
            return {"status": "DISARMED"}
        elapsed = time.time() - self.last_checkin
        if elapsed >= self.timeout_sec:
            return {"status": "TRIGGERED_PRIO3", "action": "AUTO_APRS_JS8_BEACON_QTH_JN68KF", "overdue_min": int(elapsed // 60)}
        return {"status": "ARMED_OK", "remaining_min": int((self.timeout_sec - elapsed) // 60)}

if __name__ == "__main__":
    dm = DeadManWatchdog(3600)
    dm.arm(True, 3600)
    print(json.dumps({"mesh": build_mesh_packet(), "deadman": dm.evaluate()}, indent=2))
