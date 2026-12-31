#!/usr/bin/env python3
import datetime, os, sqlite3
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
DB_PATH = str(BASE_DIR / "copilot_blackbox.db")
ADIF_PATH = str(BASE_DIR / "copilot_qso_log.adi")

def log_adif_qso(call: str, freq_mhz: float, mode: str, rst_sent="59", rst_rcvd="59", gridsquare="", comment="Auto-Logged Co-Pilot"):
    now = datetime.datetime.now(datetime.timezone.utc)
    qso_date = now.strftime("%Y%m%d")
    time_on = now.strftime("%H%M%S")
    band = "2m" if 144 <= freq_mhz <= 146 else ("70cm" if 430 <= freq_mhz <= 440 else ("20m" if 14 <= freq_mhz <= 14.35 else ("40m" if 7 <= freq_mhz <= 7.2 else "80m")))
    need_header = not os.path.exists(ADIF_PATH)
    with open(ADIF_PATH, "a", encoding="utf-8") as f:
        if need_header:
            f.write("ADIF Export from Autonomous PC Co-Pilot (QTH: JN68KF Haiming/Inn-Salzach)\n<ADIF_VER:5>3.1.4\n<EOH>\n")
        rec = (
            f"<CALL:{len(call)}>{call.upper()} <QSO_DATE:8>{qso_date} <TIME_ON:6>{time_on} "
            f"<BAND:{len(band)}>{band} <FREQ:{len(f'{freq_mhz:.4f}')}>{freq_mhz:.4f} "
            f"<MODE:{len(mode)}>{mode.upper()} <RST_SENT:{len(rst_sent)}>{rst_sent} <RST_RCVD:{len(rst_rcvd)}>{rst_rcvd} "
            f"<MY_GRIDSQUARE:6>JN68KF "
            + (f"<GRIDSQUARE:{len(gridsquare)}>{gridsquare.upper()} " if gridsquare else "")
            + f"<COMMENT:{len(comment)}>{comment} <EOR>\n"
        )
        f.write(rec)
    return f"ADIF gespeichert: {call.upper()} auf {freq_mhz:.4f} MHz ({mode.upper()})"

def generate_briefing() -> str:
    now_str = datetime.datetime.now().strftime("%d.%m.%Y %H:%M Uhr")
    p3_cnt, total_cnt, last_msg = 0, 0, "Keine kritischen Vorkommnisse"
    if os.path.exists(DB_PATH):
        con = sqlite3.connect(DB_PATH)
        total_cnt = con.execute("SELECT COUNT(*) FROM events").fetchone()[0]
        p3_cnt = con.execute("SELECT COUNT(*) FROM events WHERE prio >= 3").fetchone()[0]
        row = con.execute("SELECT msg FROM events ORDER BY rowid DESC LIMIT 1").fetchone()
        if row:
            last_msg = row[0]
        con.close()
    return (
        f"LAGEBRIEFING HAIMING / INN-SALZACH ({now_str}): "
        f"Blackbox-Eintraege gesamt: {total_cnt}, davon Prioritaet-3-Alarme: {p3_cnt}. "
        f"Letzter Status: {last_msg}. "
        f"Notfunk-Wache auf 145,500 MHz und 80m/40m NVIS einsatzbereit."
    )

if __name__ == "__main__":
    print(generate_briefing())
