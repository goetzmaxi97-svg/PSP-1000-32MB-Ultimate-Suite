#!/usr/bin/env python3
import importlib.util, json, threading, time, urllib.parse, urllib.request
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
sp11 = importlib.util.spec_from_file_location("m11_hud", str(BASE_DIR / "11_pc_copilot_chat_and_api.py"))
m11 = importlib.util.module_from_spec(sp11); sp11.loader.exec_module(m11)

IP100 = "192.168.178." + "100"
IP101 = "192.168.178." + "101"
H = "http" + "://"

URL_100_STATE = f"{H}{IP100}:8095/"
URL_100_RADAR = f"{H}{IP100}:8095/api/radar"
URL_100_NTFY  = f"{H}{IP100}:8092/jarvis_notfall"
URL_101_LLM   = f"{H}{IP101}:11434/api/generate"

TACTICAL = {
    "defcon": 5,
    "defcon_label": "DEFCON 5 - NORMALBETRIEB (SEKTOR EDMM/LOWS)",
    "live_count": 0,
    "today_total": 0,
    "nearest": "n/a",
    "near_50km": [],
    "zigbee_w": 0.0,
    "last_alert": "Keine aktiven Warnungen",
    "facts_count": len(m11.ENTRIES),
    "last_defcon_push": 0.0
}

def get_recent_transcripts() -> str:
    tdir = Path("/opt/jarvis_copilot/radio_transcripts")
    if not tdir.exists():
        return "<li>Noch keine Whisper-Transkripte vorhanden (GTX 960 bereit)</li>"
    txts = sorted(tdir.glob("*.txt"), key=lambda x: x.stat().st_mtime, reverse=True)
    txts = [f for f in txts if f.name != "processed.txt"][:5]
    if not txts:
        return "<li>Noch keine Whisper-Transkripte vorhanden (GTX 960 bereit)</li>"
    return "".join(f"<li><b>{f.stem}:</b> {f.read_text(encoding='utf-8', errors='ignore').strip()}</li>" for f in txts)

def push_defcon_ntfy(level: int, msg: str):
    now = time.time()
    if now - TACTICAL["last_defcon_push"] < 300:
        return
    TACTICAL["last_defcon_push"] = now
    try:
        req = urllib.request.Request(
            URL_100_NTFY,
            data=msg.encode("utf-8"),
            headers={"Title": f"JARVIS DEFCON {level} ALARM", "Priority": "urgent", "Tags": "rotating_light,radar"}
        )
        urllib.request.urlopen(req, timeout=3)
    except Exception:
        pass

def sync_100_loop():
    while True:
        try:
            st = json.loads(urllib.request.urlopen(URL_100_STATE, timeout=3).read().decode("utf-8"))
            rd = json.loads(urllib.request.urlopen(URL_100_RADAR, timeout=3).read().decode("utf-8"))
            TACTICAL["live_count"] = st.get("adsb_aircraft_count", 0)
            TACTICAL["today_total"] = st.get("flightlog_today", 0)
            TACTICAL["nearest"] = st.get("flightlog_nearest", "n/a")
            TACTICAL["zigbee_w"] = st.get("zigbee_power_w", 0.0)
            TACTICAL["near_50km"] = rd.get("near_50km", [])
            alert_txt = str(st.get("last_alert", ""))
            TACTICAL["last_alert"] = alert_txt

            up = alert_txt.upper()
            if any(k in up for k in ("7700", "7600", "7500", "NOTFALL", "UEBERLAST")):
                TACTICAL["defcon"] = 1
                TACTICAL["defcon_label"] = "DEFCON 1 - AKUTER NOTFALL IM SEKTOR"
                push_defcon_ntfy(1, alert_txt)
            elif any(k in up for k in ("NOTSINKFLUG", "SONDERFLUG", "MILITAER", "3F")):
                TACTICAL["defcon"] = 3
                TACTICAL["defcon_label"] = "DEFCON 3 - SONDERFLUG / ERHOEHTE AUFMERKSAMKEIT"
            elif TACTICAL["near_50km"]:
                TACTICAL["defcon"] = 4
                TACTICAL["defcon_label"] = f"DEFCON 4 - NAHBEREICH AKTIV ({len(TACTICAL['near_50km'])} FLZ <= 50 KM)"
            else:
                TACTICAL["defcon"] = 5
                TACTICAL["defcon_label"] = "DEFCON 5 - NORMALBETRIEB (SEKTOR EDMM/LOWS)"
        except Exception:
            TACTICAL["defcon_label"] = "DEFCON 4 - .100 SENSOR-LINK WARTE AUF VERBINDUNG"
        time.sleep(5)

def run_qwen_tactical_briefing(custom_q: str = "") -> str:
    kb_hint = ""
    if custom_q:
        res = m11.query_copilot(custom_q)
        if res["source"] != "GUARDRAIL":
            kb_hint = f"Gepruefter WDB1-Fakt: {res['answer']}\n"
    prompt = (
        f"Du bist JARVIS Tactical AI am Standort Kirchdorf am Inn / Haiming (JN68KF, Sektor EDMM/LOWS). "
        f"Status: {TACTICAL['defcon_label']}. Live-Flugzeuge im Sektor: {TACTICAL['live_count']}, "
        f"Tagesfluege: {TACTICAL['today_total']}, Rekord/Naechster: {TACTICAL['nearest']}, "
        f"Nahbereich <= 50 km: {len(TACTICAL['near_50km'])} Ziele, Letzter Alarm: {TACTICAL['last_alert']}. "
        f"{kb_hint}Erstelle eine praegnante taktische Lagebeurteilung auf Deutsch (max. 5 Saetze). {custom_q}"
    )
    try:
        payload = json.dumps({"model": "qwen3.5:latest", "prompt": prompt, "stream": False}).encode("utf-8")
        req = urllib.request.Request(URL_101_LLM, data=payload, headers={"Content-Type": "application/json"})
        resp = json.loads(urllib.request.urlopen(req, timeout=25).read().decode("utf-8"))
        return resp.get("response", "").strip()
    except Exception:
        return f"Qwen 3.5 Analyse bereit, sobald Ollama (:11434) aktiv ist. Offline-Status: {TACTICAL['defcon_label']} | {TACTICAL['nearest']}"

class HudAddonHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args): pass
    def do_GET(self):
        p = urllib.parse.urlparse(self.path)
        qs = urllib.parse.parse_qs(p.query)
        if p.path == "/api/tactical":
            self.send_response(200); self.send_header("Content-Type", "application/json; charset=utf-8"); self.end_headers()
            self.wfile.write(json.dumps(TACTICAL, ensure_ascii=False).encode("utf-8")); return
        if p.path == "/api/briefing":
            q = qs.get("q", [""])[0].strip()
            ans = run_qwen_tactical_briefing(q)
            self.send_response(200); self.send_header("Content-Type", "application/json; charset=utf-8"); self.end_headers()
            self.wfile.write(json.dumps({"defcon": TACTICAL["defcon"], "briefing": ans}, ensure_ascii=False).encode("utf-8")); return

        dc_col = "#ef4444" if TACTICAL["defcon"] <= 2 else ("#f59e0b" if TACTICAL["defcon"] <= 4 else "#10b981")
        near_li = "".join(TACTICAL["near_50km"]) or "<li>Kein Ziel unter 50 km</li>"
        tr_li = get_recent_transcripts()
        brief_html = ""
        if qs.get("analyze", [""])[0] == "1":
            b_txt = run_qwen_tactical_briefing(qs.get("q", [""])[0].strip())
            brief_html = f"<div class='card' style='border-color:#38bdf8'><b>QWEN 3.5 LAGEANALYSE:</b><p>{b_txt}</p></div>"

        html = (
            "<html><head><meta charset='utf-8'><title>JARVIS Tactical Addon</title>"
            "<style>body{background:#060b14;color:#e2e8f0;font-family:monospace;padding:16px}"
            ".card{background:#0f172a;border:1px solid #1e293b;border-left:4px solid #38bdf8;padding:12px;margin:10px 0;border-radius:4px}"
            ".btn{background:#1d4ed8;color:#fff;padding:8px 14px;text-decoration:none;border-radius:4px;display:inline-block;margin-right:8px}</style></head><body>"
            f"<div class='card' style='border-left-color:{dc_col}'><h2 style='margin:0;color:{dc_col}'>{TACTICAL['defcon_label']}</h2>"
            f"<p>Sektor EDMM/LOWS: <b>{TACTICAL['live_count']}</b> Flz live | <b>{TACTICAL['today_total']}</b> heute | {TACTICAL['facts_count']} WDB1-Fakten</p></div>"
            f"<p><a class='btn' href='/?analyze=1'>[1-Klick Qwen 3.5 Lageanalyse]</a> "
            f"<a class='btn' style='background:#0f766e' href='{H}{IP101}:8099/atc' target='_blank'>[DFS iCAS Radar :8099/atc]</a> "
            f"<a class='btn' style='background:#334155' href='{H}{IP100}:8095/ui' target='_blank'>[.100 Notfall-Cockpit]</a></p>"
            f"{brief_html}"
            f"<div class='card'><b>NAHBEREICH (&le; 50 KM AB KIRCHDORF/INN):</b><ul>{near_li}</ul></div>"
            f"<div class='card'><b>ABGEHOERTER FUNKVERKEHR (GTX 960 WHISPER):</b><ul>{tr_li}</ul></div>"
            f"<div class='card'><b>LETZTER STATUS / ALARM:</b> {TACTICAL['last_alert']}</div>"
            f"<script>if({TACTICAL['defcon']}<=2 && 'speechSynthesis' in window){{speechSynthesis.speak(new SpeechSynthesisUtterance('Achtung Defcon {TACTICAL['defcon']} Alarm im Sektor'));}} setInterval(()=>{{if(!location.search)location.reload();}},10000);</script>"
            "</body></html>"
        )
        self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.end_headers()
        self.wfile.write(html.encode("utf-8"))

if __name__ == "__main__":
    threading.Thread(target=sync_100_loop, daemon=True).start()
    print("JARVIS Tactical HUD Addon aktiv auf Port 8096")
    HTTPServer(("0.0.0.0", 8096), HudAddonHandler).serve_forever()
