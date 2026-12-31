#!/usr/bin/env python3
import datetime, json

SATELLITE_PROFILES = {
    "NOAA-15": {"freq_mhz": 137.6200, "mode": "WFM", "bw": "34k", "type": "APT-Wetterbild"},
    "NOAA-18": {"freq_mhz": 137.9125, "mode": "WFM", "bw": "34k", "type": "APT-Wetterbild"},
    "NOAA-19": {"freq_mhz": 137.1000, "mode": "WFM", "bw": "34k", "type": "APT-Wetterbild"},
    "ISS-VOICE": {"freq_mhz": 145.8000, "mode": "NFM", "bw": "12k", "type": "ISS-Voice/SSTV"},
    "ISS-APRS": {"freq_mhz": 145.8250, "mode": "NFM", "bw": "12k", "type": "ISS-Packet-1200Bd"}
}

def select_hf_band_by_utc(utc_hour: int, sfi: int = 130, k_index: int = 2) -> dict:
    if k_index >= 5:
        return {"band": "2m/70cm + NVIS 80m", "freq_mhz": 145.5000, "mode": "NFM", "reason": f"Geomagnetischer Sturm (K={k_index}) -> Ausweichen auf UKW & NVIS"}
    if 8 <= utc_hour <= 17:
        if sfi >= 140:
            return {"band": "10m / 15m DX", "freq_mhz": 28.0740, "mode": "USB", "reason": f"Tagbetrieb + hoher SFI ({sfi}) -> hohe DX-Baender offen"}
        return {"band": "20m Europa/DX", "freq_mhz": 14.0740, "mode": "USB", "reason": "Tagbetrieb -> 20m Hauptband"}
    return {"band": "40m / 80m Nacht-NVIS", "freq_mhz": 7.0740, "mode": "USB", "reason": "Daemmerung/Nacht -> 40m/80m Raumwelle & NVIS aktiv"}

def schedule_stick2(utc_now=None, active_sat_pass=None, sfi=130, k_index=2) -> dict:
    if utc_now is None:
        utc_now = datetime.datetime.now(datetime.timezone.utc)
    if active_sat_pass and active_sat_pass in SATELLITE_PROFILES:
        sat = SATELLITE_PROFILES[active_sat_pass]
        return {"task": "SATELLITE_CAPTURE", "target": active_sat_pass, **sat}
    band_plan = select_hf_band_by_utc(utc_now.hour, sfi=sfi, k_index=k_index)
    return {"task": "HF_VHF_WATCH", **band_plan}

if __name__ == "__main__":
    print(json.dumps(schedule_stick2(), indent=2))
