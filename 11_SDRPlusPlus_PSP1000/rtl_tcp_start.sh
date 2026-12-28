#!/usr/bin/env bash
echo "Starte rtl_tcp-Server auf Port 1234 (250 kSPS, optimiert fuer PSP-1000 WLAN)..."
hostname -I
rtl_tcp -a 0.0.0.0 -p 1234 -s 250000
