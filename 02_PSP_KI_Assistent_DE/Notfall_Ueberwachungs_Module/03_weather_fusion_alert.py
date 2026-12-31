#!/usr/bin/env python3
def evaluate_weather(hpa_now, hpa_1h_ago, temp_c, rh_pct, qrn_high=False):
    alerts = list()
    drop = round(hpa_1h_ago - hpa_now, 2)
    dewpoint = temp_c - ((100.0 - rh_pct) / 5.0)
    if drop >= 2.0 and qrn_high:
        alerts.append(f"PRIO 3 GEWITTER-ALARM: Druckabfall {drop} hPa/h + QRN-Anstieg -> Antennen abstecken & erden!")
    elif drop >= 2.0:
        alerts.append(f"PRIO 2 STURMWARNUNG: Rascher Luftdruckabfall {drop} hPa/h.")
    if -5.0 <= temp_c <= 2.0 and (temp_c - dewpoint) <= 1.5:
        alerts.append("PRIO 2 GLAETTEWARNUNG: Temperatur nahe Taupunkt, ueberfrierende Naesse moeglich.")
    return alerts or ["WETTER OK"]

if __name__ == "__main__":
    print(evaluate_weather(1004.5, 1007.0, 14.0, 82.0, True))
