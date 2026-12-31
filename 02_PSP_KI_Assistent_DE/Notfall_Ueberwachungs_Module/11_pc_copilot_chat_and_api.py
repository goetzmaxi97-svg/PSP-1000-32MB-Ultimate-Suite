#!/usr/bin/env python3
import json, os, re, sqlite3, struct, urllib.parse
from collections import Counter
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
DB_PATH = str(BASE_DIR / "copilot_blackbox.db")
WDB_CANDIDATES = [
    Path("/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"),
    BASE_DIR.parent / "wissen.bin"
]
WDB_PATH = next((p for p in WDB_CANDIDATES if p.exists()), WDB_CANDIDATES[-1])

STOPWORDS = {"wie","was","wer","wo","wann","warum","wozu","ist","sind","wird","ein","eine","der","die","das","den","dem","des","und","oder","mit","auf","in","im","fuer","ueber","durch","beim","man","hat","haben","gilt","welche","welcher","bitte","sag","mir","bis","reihenfolge","rettet","leben"}

def load_wdb():
    entries = list()
    if not WDB_PATH.exists(): return entries
    with open(WDB_PATH, "rb") as f:
        if f.read(4) != b"WDB1": return entries
        cnt = struct.unpack("<I", f.read(4))[0]
        idx = [struct.unpack("<IHH", f.read(8)) for _ in range(cnt)]
        for off, ql, al in idx:
            f.seek(off)
            entries.append((f.read(ql).decode("utf-8", errors="ignore"), f.read(al).decode("utf-8", errors="ignore")))
    return entries

ENTRIES = load_wdb()

def query_copilot(question: str) -> dict:
    q_low = question.lower().strip()
    if any(k in q_low for k in ("lage", "status", "alarm", "blackbox", "ereignis")) and len(q_low.split()) <= 5:
        if os.path.exists(DB_PATH):
            con = sqlite3.connect(DB_PATH)
            rows = con.execute("SELECT ts, sensor, prio, msg FROM events ORDER BY rowid DESC LIMIT 5").fetchall()
            con.close()
            if rows:
                return {"source": "BLACKBOX-LIVE", "answer": "Aktuelle Einsatzlage: " + " | ".join(f"[{r[0]}] P{r[2]} {r[1]}: {r[3]}" for r in rows)}

    # Spezifische Grossbuchstaben-Codes erkennen (z.B. JA, JS, OE, PM95, JN68, DB0VO, EDMY)
    exact_codes = [c.lower() for c in re.findall(r"\b[A-Z]{2}[A-Z0-9]{0,4}\b", question) if c.lower() not in {"qrh", "itu", "uhf", "vhf", "usb", "dmx", "rtx", "nvis"}]
    words = [w for w in re.findall(r"[a-z0-9]+", q_low) if w not in STOPWORDS and (w.isdigit() or len(w) >= 3 or w in exact_codes)]
    if not words:
        return {"source": "GUARDRAIL", "answer": "Dazu habe ich aktuell keinen geprueften Fakt in meiner Offline-Wissensbank gespeichert."}

    q_counts = Counter(words)
    n_uniq = len(q_counts)
    best_sc, best_a = 0, ""

    for q, a in ENTRIES:
        ql, al = q.lower(), a.lower()
        if exact_codes and not all(re.search(rf"\b{re.escape(ec)}\b", ql) for ec in exact_codes):
            continue
        sc, m = 0, 0
        for w, cw in q_counts.items():
            if w in exact_codes or w.isdigit():
                hq = len(re.findall(rf"\b{re.escape(w)}\b", ql))
                if hq > 0: sc += 55 * min(cw, hq); m += 1
            else:
                hq = len(re.findall(rf"\b{re.escape(w)}", ql))
                if hq > 0: sc += (len(w) * 3 + 22) * min(cw, hq); m += 1
                elif len(w) >= 6 and w[:5] in ql: sc += len(w) + 8; m += 1
                elif w in al: sc += len(w) * 2; m += 1

        if n_uniq == 1 and m == 1 and (len(words[0]) >= 6 or words[0] in exact_codes):
            sc += 40
        elif n_uniq >= 3 and (m / n_uniq) < 0.50:
            continue
        elif n_uniq == 2 and m < 2:
            continue

        if m >= 2: sc += m * 20
        if sc > best_sc: best_sc, best_a = sc, a

    if best_sc >= 78:
        return {"source": f"WDB1 ({len(ENTRIES)} Fakten)", "answer": best_a}
    return {"source": "GUARDRAIL", "answer": "Dazu habe ich aktuell keinen geprueften Fakt in meiner Offline-Wissensbank gespeichert."}

class CopilotApiHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args): pass
    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        q = urllib.parse.parse_qs(parsed.query).get("q", [""])[0].strip()
        if parsed.path == "/api/ask" and q:
            self.send_response(200); self.send_header("Content-Type", "application/json; charset=utf-8"); self.end_headers()
            self.wfile.write(json.dumps(query_copilot(q), ensure_ascii=False).encode("utf-8")); return
        ans_html = f"<div style='padding:12px;background:#1e293b;border-radius:6px;margin-top:12px'><b>Antwort:</b> {query_copilot(q)['answer']}</div>" if q else ""
        page = f"<html><body style='background:#0f172a;color:#f8fafc;font-family:sans-serif;padding:20px'><h2>PC-CO-PILOT TERMINAL (JULBACH / HAIMING JN68KF | {len(ENTRIES)} Fakten)</h2><form method='GET'><input name='q' style='width:70%;padding:8px' value='{q}'/><button style='padding:8px 16px'>Fragen</button></form>{ans_html}</body></html>"
        self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.end_headers()
        self.wfile.write(page.encode("utf-8"))

if __name__ == "__main__":
    HTTPServer(("0.0.0.0", 8091), CopilotApiHandler).serve_forever()
