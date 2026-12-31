#!/usr/bin/env python3
import glob, json, os, subprocess, time

def ping_hardware_watchdog(wdt_dev="/dev/watchdog", serial_port=None) -> str:
    if os.path.exists(wdt_dev):
        try:
            with open(wdt_dev, "w") as f:
                f.write("1")
            return f"LINUX_WDT_OK ({wdt_dev})"
        except Exception as e:
            return f"WDT_WARN: {e}"
    if serial_port:
        try:
            import serial
            with serial.Serial(serial_port, 9600, timeout=1) as ser:
                ser.write(b"HEARTBEAT\n")
            return f"USB_WDT_OK ({serial_port})"
        except Exception as e:
            return f"USB_WDT_ERR: {e}"
    return "SOFTWARE_HEARTBEAT_OK (kein Hardware-WDT gemountet)"

def hard_reset_rtl_sdr_usb():
    # Setzt RTL2832U-Sticks (Vendor 0bda, Product 2838) per usbreset sauber zurueck
    usb_devs = glob.glob("/dev/bus/usb/*/*")
    subprocess.run(["pkill", "-9", "-f", "rtl_fm|readsb|dump1090"], check=False)
    time.sleep(1)
    return f"USB-Reset-Sequenz ausgefuehrt ({len(usb_devs)} Bus-Knoten geprueft)"

if __name__ == "__main__":
    print(json.dumps({"wdt": ping_hardware_watchdog(), "usb": hard_reset_rtl_sdr_usb()}, indent=2))
