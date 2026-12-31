#!/usr/bin/env python3
import serial, subprocess

def sync_from_gps(port="/dev/ttyUSB0", baud=9600):
    with serial.Serial(port, baud, timeout=3) as ser:
        for _ in range(30):
            line = ser.readline().decode("ascii", errors="ignore").strip()
            if line.startswith("$GPRMC") or line.startswith("$GNRMC"):
                p = line.split(",")
                if len(p) >= 10 and p[2] == "A":
                    hh, mm, ss = p[1][0:2], p[1][2:4], p[1][4:6]
                    dd, mo, yy = p[9][0:2], p[9][2:4], "20" + p[9][4:6]
                    iso_utc = f"{yy}-{mo}-{dd} {hh}:{mm}:{ss}"
                    subprocess.run(["sudo", "date", "-u", "-s", iso_utc], check=False)
                    return f"UTC-Zeit synchronisiert: {iso_utc}Z"
    return "Kein gueltiger GPS-Fix"
