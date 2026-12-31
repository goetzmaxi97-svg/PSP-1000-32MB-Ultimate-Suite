#!/usr/bin/env python3
import datetime, json, math

def predict_threshold_time(samples: list, threshold: float, unit: str = "hPa") -> dict:
    # samples = [(minutes_ago, value), ...] z.B. [(-60, 1008.0), (-30, 1006.8), (0, 1005.5)]
    if len(samples) < 2:
        return {"status": "ZU_WENIG_DATEN"}
    n = len(samples)
    sx = sum(x for x, _ in samples)
    sy = sum(y for _, y in samples)
    sxx = sum(x * x for x, _ in samples)
    sxy = sum(x * y for x, y in samples)
    denom = n * sxx - sx * sx
    if abs(denom) < 1e-9:
        return {"status": "STABIL", "slope_per_h": 0.0}
    slope_per_min = (n * sxy - sx * sy) / denom
    slope_per_h = round(slope_per_min * 60.0, 2)
    cur_val = samples[-1][1]
    if abs(slope_per_min) < 1e-6:
        return {"status": "STABIL", "slope_per_h": 0.0}
    mins_to_hit = (threshold - cur_val) / slope_per_min
    if mins_to_hit <= 0:
        return {"status": "SCHWELLE_BEREITS_ERREICHT", "current": cur_val, "slope_per_h": slope_per_h}
    eta = datetime.datetime.now() + datetime.timedelta(minutes=mins_to_hit)
    return {
        "status": "PROGNOSE_AKTIV",
        "current": cur_val,
        "target": threshold,
        "unit": unit,
        "slope_per_h": slope_per_h,
        "eta_local": eta.strftime("%H:%M Uhr"),
        "minutes_left": int(round(mins_to_hit))
    }

def detect_formation_or_orbit(tracks: list) -> list:
    # tracks = [{"icao": "...", "lat": 48.2, "lon": 12.9, "hdg": 270, "spd": 420, "alt": 28000}, ...]
    findings = list()
    for i in range(len(tracks)):
        for j in range(i + 1, len(tracks)):
            a, b = tracks[i], tracks[j]
            dlat = (a["lat"] - b["lat"]) * 111.0
            dlon = (a["lon"] - b["lon"]) * 74.0
            dist_km = math.hypot(dlat, dlon)
            hdg_diff = abs((a["hdg"] - b["hdg"] + 180) % 360 - 180)
            alt_diff = abs(a["alt"] - b["alt"])
            if dist_km <= 3.5 and hdg_diff <= 8 and alt_diff <= 1000:
                findings.append(f"FORMATIONSFLUG: {a['icao']} + {b['icao']} (Abstand {dist_km:.1f} km, Kurs {a['hdg']} Grad, FL{a['alt']//100})")
    return findings

if __name__ == "__main__":
    print(json.dumps(predict_threshold_time([(-60, 1008.5), (-30, 1007.1), (0, 1005.6)], 1000.0, "hPa"), indent=2))
