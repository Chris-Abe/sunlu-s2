#!/usr/bin/env bash
set -euo pipefail

SERVICE_USER="${SUDO_USER:-$USER}"
SERVICE_HOME="$(getent passwd "$SERVICE_USER" | cut -d: -f6)"
MOONRAKER_DATA="${MOONRAKER_DATA:-$SERVICE_HOME/printer_data}"
PRINTER_CONFIG="$MOONRAKER_DATA/config/printer.cfg"
INSTALL_ROOT="$SERVICE_HOME/moonraker_sunlu_s2"

sudo systemctl disable --now moonraker-sunlu-s2.service 2>/dev/null || true
sudo rm -f /etc/systemd/system/moonraker-sunlu-s2.service
sudo systemctl daemon-reload

if [[ -f "$PRINTER_CONFIG" ]]; then
  sed -i.bak '/^# Standalone SUNLU S2 dryer controller$/d;/^\[include sunlu_s2_macros\.cfg\]$/d;/^\[include sunlu_s2_hooks\.cfg\]$/d;/^\[include sunlu_s2\.cfg\]$/d' "$PRINTER_CONFIG"
fi
rm -rf "$INSTALL_ROOT"

echo "Agent and service removed."
echo "The macro/config files and automatic printer.cfg backup were preserved in $MOONRAKER_DATA/config."
echo "Run RESTART when convenient to unload the macros."
