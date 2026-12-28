@echo off
title SDR++ PSP-1000 rtl_tcp Server
echo Starte rtl_tcp-Server auf Port 1234 (250 kSPS, optimiert fuer PSP-1000 WLAN)...
echo Gib deine PC-IPv4-Adresse in SDR++ PSP-1000 mit [L + SELECT] ein:
ipconfig | findstr /i "IPv4"
rtl_tcp.exe -a 0.0.0.0 -p 1234 -s 250000
pause
