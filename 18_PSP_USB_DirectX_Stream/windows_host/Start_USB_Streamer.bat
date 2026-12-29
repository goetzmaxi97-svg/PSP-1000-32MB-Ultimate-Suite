@echo off
cd /d "%~dp0"
echo Starte USBHostFS + PSP DirectX Streamer...
if exist usbhostfs_pc.exe start "" /min usbhostfs_pc.exe .
if not exist psp_dx_streamer.exe (
    echo FEHLER: psp_dx_streamer.exe fehlt!
    pause
    exit /b 1
)
psp_dx_streamer.exe
pause
