@echo off
cd /d "%~dp0"
taskkill /F /IM orig_usbhostfs_pc_v3.exe >nul 2>&1
taskkill /F /IM psp_dx_streamer_v4.exe >nul 2>&1
taskkill /F /IM psp_mirror_viewer.exe >nul 2>&1
start "" orig_usbhostfs_pc_v3.exe -v
start "" psp_mirror_viewer.exe
