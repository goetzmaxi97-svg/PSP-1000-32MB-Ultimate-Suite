@echo off
cd /d "%~dp0"
taskkill /F /IM usbhostfs_pc_v12.exe >nul 2>&1
taskkill /F /IM usbhostfs_pc_v13.exe >nul 2>&1
usbhostfs_pc_v13.exe
pause
