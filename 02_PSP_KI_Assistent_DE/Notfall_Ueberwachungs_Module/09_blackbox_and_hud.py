#!/usr/bin/env python3
import sqlite3, time
from http.server import BaseHTTPRequestHandler, HTTPServer

def log_event(sensor, prio, msg, db_path="copilot_blackbox.db"):
    con = sqlite3.connect(db_path)
    con.execute("CREATE TABLE IF NOT EXISTS events(ts TEXT, sensor TEXT, prio INT, msg TEXT)")
    con.execute("INSERT INTO events VALUES(?,?,?,?)", (time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), sensor, prio, msg))
    con.commit(); con.close()

class HudHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        con = sqlite3.connect("copilot_blackbox.db")
        rows = con.execute("SELECT ts, sensor, prio, msg FROM events ORDER BY rowid DESC LIMIT 20").fetchall()
        con.close()
        html = "<html><body style='background:#0b1220;color:#e2e8f0;font-family:monospace'><h2>CO-PILOT NOTFALL-HUD (HAIMING JN68KF)</h2><ul>"
        html += "".join(f"<li>[{r[0]}] P{r[2]} {r[1]}: {r[3]}</li>" for r in rows) + "</ul></body></html>"
        self.send_response(200); self.send_header("Content-Type", "text/html"); self.end_headers()
        self.wfile.write(html.encode("utf-8"))

if __name__ == "__main__":
    log_event("SYS", 1, "Notfall-Blackbox & Web-HUD gestartet")
    HTTPServer(("0.0.0.0", 8090), HudHandler).serve_forever()
