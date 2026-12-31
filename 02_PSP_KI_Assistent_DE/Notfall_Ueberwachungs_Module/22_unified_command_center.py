#!/usr/bin/env python3
import importlib.util, json, os, sqlite3, urllib.parse
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
DB_PATH = str(BASE_DIR / "copilot_blackbox.db")

def load_mod(fn, name):
    spec = importlib.util.spec_from_file_location(name, str(BASE_DIR / fn))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m

m_chat = load_mod("11_pc_copilot_chat_and_api.py", "m_chat")
m_sched = load_mod("13_satellite_and_band_scheduler.py", "m_sched")
m_qrh = load_mod("15_interactive_qrh_assistant.py", "m_qrh")
QRH_MGR = m_qrh.QrhSessionManager()

class CommandCenterHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        params = urllib.parse.parse_qs(parsed.query)
        q = params.get("q", [""])[0].strip()
        qrh_cmd = params.get("qrh", [""])[0].strip()

        reply_box = ""
        if qrh_cmd:
            reply_box = f"<div class='box warn'><b>QRH-FUEHRUNG:</b> {QRH_MGR.handle_command(qrh_cmd)}</div>"
        elif q:
            ans = m_chat.query_copilot(q)
            reply_box = f"<div class='box ok'><b>CO-PILOT ({ans['source']}):</b> {ans['answer']}</div>"

        if parsed.path == "/api/status":
            self.send_response(200); self.send_header("Content-Type", "application/json; charset=utf-8"); self.end_headers()
            self.wfile.write(json.dumps({"stick2": m_sched.schedule_stick2(), "facts": len(m_chat.ENTRIES)}, ensure_ascii=False).encode("utf-8"))
            return

        events_html = ""
        if os.path.exists(DB_PATH):
            con = sqlite3.connect(DB_PATH)
            rows = con.execute("SELECT ts, sensor, prio, msg FROM events ORDER BY rowid DESC LIMIT 10").fetchall()
            con.close()
            events_html = "".join(f"<li>[{r[0]}] <b>P{r[2]}</b> {r[1]}: {r[3]}</li>" for r in rows)

        s2 = m_sched.schedule_stick2()
        html = f"""<html><head><meta charset='utf-8'><title>Co-Pilot Command Center</title>
        <style>body{{background:#090d16;color:#e2e8f0;font-family:monospace;padding:18px}}
        .box{{padding:12px;border-radius:6px;margin:10px 0;background:#131c2e;border:1px solid #263554}}
        .warn{{border-color:#f59e0b;background:#291d0a}} .ok{{border-color:#10b981;background:#0a261d}}
        a.btn{{display:inline-block;padding:6px 10px;margin:3px;background:#1e293b;color:#38bdf8;text-decoration:none;border-radius:4px}}
        </style></head><body>
        <h2>AUTONOMES CO-PILOT COMMAND CENTER — JULBACH / HAIMING (JN68KF)</h2>
        <div class='box'><b>STICK 2 AUTO-PLAN:</b> {s2['task']} -> {s2['band']} ({s2['freq_mhz']} MHz {s2['mode']}) | {s2['reason']}</div>
        <form method='GET'><input name='q' style='width:68%;padding:8px;background:#0f172a;color:#fff;border:1px solid #334155' placeholder='Frage an Co-Pilot (Wissensbank {len(m_chat.ENTRIES)} Fakten, Lage, QRH)...' value='{q}'/>
        <button style='padding:8px 16px;background:#0284c7;color:#fff;border:none'>Senden</button></form>
        <div>QRH-Schnellstart: <a class='btn' href='?qrh=blackout'>Blackout</a><a class='btn' href='?qrh=hochwasser'>Hochwasser</a><a class='btn' href='?qrh=gasgeruch'>Gasgeruch</a><a class='btn' href='?qrh=gewitter'>Gewitter</a><a class='btn' href='?qrh=erledigt'>QRH Schritt Erledigt</a></div>
        {reply_box}
        <div class='box'><b>LIVE-BLACKBOX LOG (LETZTE 10 EREIGNISSE):</b><ul>{events_html or '<li>System bereit — keine offenen Alarme</li>'}</ul></div>
        </body></html>"""
        self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.end_headers()
        self.wfile.write(html.encode("utf-8"))

if __name__ == "__main__":
    print("Unified Command Center aktiv auf http://0.0.0 (PC, Smartphone & PSP-Browser)")
    HTTPServer(("0.0.0.0", 8090), CommandCenterHandler).serve_forever()
