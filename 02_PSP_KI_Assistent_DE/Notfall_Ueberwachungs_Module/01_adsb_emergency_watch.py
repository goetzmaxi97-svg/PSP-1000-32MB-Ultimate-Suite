#!/usr/bin/env python3
import json, math, socket, time

QTH_LAT, QTH_LON = 48.2135, 12.8915  # Haiming (Oberbayern, JN68KF)
EMERGENCY_SQUAWKS = {"7700": "LUFTNOTFALL", "7600": "FUNKAUSFALL", "7500": "ENTFUEHRUNG"}

def dist_bearing(lat2, lon2):
    r = 6371.0
    p1, p2 = math.radians(QTH_LAT), math.radians(lat2)
    dp, dl = math.radians(lat2 - QTH_LAT), math.radians(lon2 - QTH_LON)
    a = math.sin(dp/2)**2 + math.cos(p1)*math.cos(p2)*math.sin(dl/2)**2
    km = round(2 * r * math.atan2(math.sqrt(a), math.sqrt(1 - a)), 1)
    brg = int(round((math.degrees(math.atan2(math.sin(dl)*math.cos(p2), math.cos(p1)*math.sin(p2)-math.sin(p1)*math.cos(p2)*math.cos(dl))) + 360) % 360))
    return km, brg

def watch_sbs(host="127.0.0.1", port=30003):
    aircraft = dict()
    with socket.create_connection((host, port), timeout=10) as s:
        buf = ""
        while True:
            data = s.recv(4096).decode("utf-8", errors="ignore")
            if not data: break
            buf += data
            while "\n" in buf:
                line, buf = buf.split("\n", 1)
                p = line.strip().split(",")
                if len(p) < 18 or p[0] != "MSG": continue
                icao = p[4].strip()
                ac = aircraft.setdefault(icao, {"cs": icao, "alt": 0, "vr": 0, "lat": None, "lon": None, "sq": ""})
                if p[10].strip(): ac["cs"] = p[10].strip()
                if p[11].strip(): ac["alt"] = int(float(p[11]))
                if p[14].strip(): ac["lat"] = float(p[14])
                if p[15].strip(): ac["lon"] = float(p[15])
                if p[16].strip(): ac["vr"] = int(float(p[16]))
                if p[17].strip(): ac["sq"] = p[17].strip()
                if ac["sq"] in EMERGENCY_SQUAWKS or ac["vr"] <= -3500:
                    km, brg = dist_bearing(ac["lat"], ac["lon"]) if ac["lat"] else (0, 0)
                    print(json.dumps({"alert": EMERGENCY_SQUAWKS.get(ac["sq"], "NOTSINKFLUG"), "icao": icao, "cs": ac["cs"], "alt": ac["alt"], "km": km, "brg": brg}))

if __name__ == "__main__":
    watch_sbs()
