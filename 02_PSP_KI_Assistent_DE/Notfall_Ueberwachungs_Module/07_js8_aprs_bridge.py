#!/usr/bin/env python3
import json, socket

def format_aprs_emergency(callsign, lat_aprs="4812.81N", lon_aprs="01253.49E", text="NOTSTROM AKTIV JN68KF"):
    return f"{callsign}>APRS,WIDE1-1,WIDE2-1:={lat_aprs}/{lon_aprs}E{text}"

def send_js8call_api(msg_text, host="127.0.0.1", port=2442):
    payload = json.dumps({"type": "TX.SEND_MESSAGE", "value": msg_text}) + "\n"
    with socket.create_connection((host, port), timeout=5) as s:
        s.sendall(payload.encode("utf-8"))
