#!/usr/bin/env python3
import json

# Fail-Safe-Prinzip: Das 12V-Koaxrelais ist stromlos (OFF) immer auf ERDE/DUMMY-LOAD geschaltet!
def control_coax_relay(connect_antenna: bool, serial_relay_port=None) -> str:
    cmd = b"RELAY_ON\n" if connect_antenna else b"RELAY_OFF_GROUND\n"
    state_txt = "ANTENNE_VERBUNDEN" if connect_antenna else "FAILSAFE_GEERDET"
    if serial_relay_port:
        try:
            import serial
            with serial.Serial(serial_relay_port, 9600, timeout=1) as ser:
                ser.write(cmd)
        except Exception as e:
            return f"RELAIS_FEHLER ({state_txt}): {e}"
    return f"KOAX_RELAIS: {state_txt}"

def evaluate_inn_flood_and_lightning(water_sensor_wet: bool, inn_level_cm: float, lightning_km: float) -> dict:
    actions = list()
    prio = 1
    if water_sensor_wet:
        prio = 3
        actions.append("PRIO 3 WASSEREINTRITT KELLER: Sofort Keller-Sicherungen abschalten & Akkus hochstellen!")
    if inn_level_cm >= 450.0:
        prio = max(prio, 3)
        actions.append(f"PRIO 3 HOCHWASSER-WARNUNG INN/SIMBACH ({inn_level_cm:.0f} cm): Rueckstauklappen & EG sichern!")
    if lightning_km <= 15.0:
        prio = max(prio, 3)
        relay_msg = control_coax_relay(False)
        actions.append(f"PRIO 3 BLITZSCHUTZ ({lightning_km:.1f} km): Sendebetrieb stoppen -> {relay_msg}")
    return {"prio": prio, "actions": actions or ["LAGE NORMAL (Inn-Pegel, Keller & Gewitterabstand unkritisch)"]}

if __name__ == "__main__":
    print(json.dumps(evaluate_inn_flood_and_lightning(False, 465.0, 9.5), indent=2))
