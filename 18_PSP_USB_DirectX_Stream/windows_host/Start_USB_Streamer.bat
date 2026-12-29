@echo off
cd /d "%~dp0"
taskkill /F /IM usbhostfs_pc_v16.exe >nul 2>&1
taskkill /F /IM usbhostfs_pc_v17.exe >nul 2>&1
usbhostfs_pc_v17.exe
pause
