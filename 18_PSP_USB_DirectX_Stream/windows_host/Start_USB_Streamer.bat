@echo off
cd /d "%~dp0"
start "" usbhostfs_pc.exe
psp_dx_streamer.exe
pause
