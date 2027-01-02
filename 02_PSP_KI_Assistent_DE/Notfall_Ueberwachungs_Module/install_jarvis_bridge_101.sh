#!/usr/bin/env bash
set -e

INSTALL_DIR="/opt/jarvis_copilot"
REPO_URL="https://github.com"

echo "=== JARVIS DUAL-SERVER BRIDGE 1-KLICK-INSTALLER (.101 KI-SERVER) ==="
sudo mkdir -p "$INSTALL_DIR"
sudo chown -R "$USER":"$USER" "$INSTALL_DIR"

if [ -d "$INSTALL_DIR/repo/.git" ]; then
    git -C "$INSTALL_DIR/repo" pull --ff-only
else
    git clone --depth 1 "$REPO_URL" "$INSTALL_DIR/repo"
fi

cp -rf "$INSTALL_DIR/repo/02_PSP_KI_Assistent_DE/Notfall_Ueberwachungs_Module/"* "$INSTALL_DIR/"
cp -f "$INSTALL_DIR/repo/02_PSP_KI_Assistent_DE/wissen.bin" "$INSTALL_DIR/wissen.bin"

# Pfad zur wissen.bin in 11_pc_copilot_chat_and_api.py automatisch auf /opt/jarvis_copilot/wissen.bin setzen
sed -i 's|/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin|/opt/jarvis_copilot/wissen.bin|g' "$INSTALL_DIR/11_pc_copilot_chat_and_api.py"

sudo tee /etc/systemd/system/jarvis-copilot-bridge.service > /dev/null << SERVICE
[Unit]
Description=JARVIS Dual-Server Co-Pilot Bridge (.100 SDR/HA/ntfy <-> .101 Qwen3.5/HUD/WDB1)
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=$USER
WorkingDirectory=$INSTALL_DIR
ExecStart=/usr/bin/python3 $INSTALL_DIR/33_jarvis_dual_server_bridge.py &
ExecStartPre=/usr/bin/python3 /opt/jarvis_copilot/34_jarvis_tactical_hud_addon.py &
ExecStartPre=/usr/bin/python3 /opt/jarvis_copilot/35_jarvis_radio_transcriber.py &
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
SERVICE

sudo systemctl daemon-reload
sudo systemctl enable --now jarvis-copilot-bridge.service
sleep 1
sudo systemctl status jarvis-copilot-bridge.service --no-pager -l
echo ""
echo "FERTIG! Bridge laeuft dauerhaft auf Port 8095 (/api/jarvis, /api/ask_llm, /api/test_ntfy)."
