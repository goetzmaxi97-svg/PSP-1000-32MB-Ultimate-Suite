# 20_Sony_PSP_Windows_USB_Treiber

Enthaelt alle Windows-USB-Treiberdefinitionen und Installer fuer die **Sony PSP-1000 / 1001**:

- **PSP Type A (`VID_054C&PID_01C8`):** Standard-USB-Verbindung (Memory Stick).
- **PSP Type B (`VID_054C&PID_01C9`):** USB-Host-Bridge / RemoteJoy / `18_PSP_USB_DirectX_Stream`.
- **PSP Type C (`VID_054C&PID_01CA`):** Sony Media Go / MTP-Synchronisation.
- **PSP Type D (`VID_054C&PID_01CB`):** Debug- & Entwickler-Schnittstelle.
- **PSP Go!Cam (`PID_02D2`) & PSP-290 GPS (`PID_02D3`):** Offizielle Peripherie-Treiber.

## Installation unter Windows 10 / 11:
1. Rechtsklick auf **`Install_Sony_PSP_Treiber.ps1`** -> **„Mit PowerShell ausführen“** (als Administrator).
2. PSP per USB-Kabel verbinden – alle Modi (`Type A` bis `Type D`) werden sofort erkannt.
