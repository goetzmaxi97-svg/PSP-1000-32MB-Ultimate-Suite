@echo off
cd /d "%~dp0"
echo Starte USBHostFS + PSP DirectX Streamer...
if exist usbhostfs_pc.exe start "" /min usbhostfs_pc.exe .
psp_dx_streamer.exe
