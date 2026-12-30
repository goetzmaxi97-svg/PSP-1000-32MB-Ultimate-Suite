# Run as Administrator to install all Sony PSP USB Drivers (Type A/B/C/D, Go!Cam, GPS)
$ErrorActionPreference = "Stop"
$infPath = Join-Path $PSScriptRoot "Windows_USB_Treiber_INF\psp_usb_all_types.inf"
Write-Host "Installiere Sony PSP USB-Treiber (Type A, B, C, D, Go!Cam, GPS)..." -ForegroundColor Cyan
pnputil.exe /add-driver "$infPath" /install
Write-Host "FERTIG! Alle Sony PSP USB-Treiber wurden erfolgreich in Windows installiert." -ForegroundColor Green
Pause
