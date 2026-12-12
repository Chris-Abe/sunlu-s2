#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SERVICE_USER="${SUDO_USER:-$USER}"
DRYER_URL="http://sunlu-s2-s3.local"
WEBUI_URL=""
MOONRAKER_DATA=""

usage() {
  echo "Usage: $0 [--dryer-url URL] [--webui-url URL] [--moonraker-data PATH] [--user USER]"
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dryer-url) DRYER_URL="$2"; shift 2 ;;
    --webui-url) WEBUI_URL="$2"; shift 2 ;;
    --moonraker-data) MOONRAKER_DATA="$2"; shift 2 ;;
    --user) SERVICE_USER="$2"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

if [[ -z "$WEBUI_URL" ]]; then
  WEBUI_URL="$DRYER_URL"
fi

SERVICE_HOME="$(getent passwd "$SERVICE_USER" | cut -d: -f6)"
SERVICE_GROUP="$(id -gn "$SERVICE_USER")"
if [[ -z "$SERVICE_HOME" || ! -d "$SERVICE_HOME" ]]; then
  echo "Could not resolve home directory for $SERVICE_USER" >&2
  exit 1
fi
if [[ -z "$MOONRAKER_DATA" ]]; then
  MOONRAKER_DATA="$SERVICE_HOME/printer_data"
fi

CONFIG_DIR="$MOONRAKER_DATA/config"
COMMS_DIR="$MOONRAKER_DATA/comms"
PRINTER_CONFIG="$CONFIG_DIR/printer.cfg"
INSTALL_ROOT="$SERVICE_HOME/moonraker_sunlu_s2"
AGENT_CONFIG="$CONFIG_DIR/sunlu_s2_agent.cfg"
MACRO_CONFIG="$CONFIG_DIR/sunlu_s2_macros.cfg"
HOOK_CONFIG="$CONFIG_DIR/sunlu_s2_hooks.cfg"
LEGACY_AGENT_CONFIG="$CONFIG_DIR/sunlu_s2_agent.ini"
LEGACY_MACRO_CONFIG="$CONFIG_DIR/sunlu_s2.cfg"
THEME_DIR="$CONFIG_DIR/.theme"
NAVI_CONFIG="$THEME_DIR/navi.json"
SERVICE_FILE="/etc/systemd/system/moonraker-sunlu-s2.service"
INCLUDE_LINE="[include sunlu_s2_macros.cfg]"
HOOK_INCLUDE_LINE="[include sunlu_s2_hooks.cfg]"
LEGACY_INCLUDE_LINE="[include sunlu_s2.cfg]"

for required in "$CONFIG_DIR" "$COMMS_DIR" "$PRINTER_CONFIG" "$SCRIPT_DIR/moonraker_sunlu_s2/agent.py" "$SCRIPT_DIR/scripts/update_navi.py"; do
  if [[ ! -e "$required" ]]; then
    echo "Required path not found: $required" >&2
    exit 1
  fi
done

# Authenticate before making any local changes so a failed/non-interactive sudo
# attempt cannot leave a partial installation behind.
sudo -v

BACKUP_DIR="$CONFIG_DIR/.sunlu_s2_backups"
STAMP="$(date +%Y%m%d_%H%M%S)"
install -d -m 0755 "$BACKUP_DIR"
cp -a "$PRINTER_CONFIG" "$BACKUP_DIR/printer.cfg.$STAMP"
if [[ -e "$MACRO_CONFIG" ]]; then
  cp -a "$MACRO_CONFIG" "$BACKUP_DIR/sunlu_s2_macros.cfg.$STAMP"
fi
if [[ -e "$HOOK_CONFIG" ]]; then
  cp -a "$HOOK_CONFIG" "$BACKUP_DIR/sunlu_s2_hooks.cfg.$STAMP"
fi
if [[ -e "$AGENT_CONFIG" ]]; then
  cp -a "$AGENT_CONFIG" "$BACKUP_DIR/sunlu_s2_agent.cfg.$STAMP"
fi
if [[ -e "$LEGACY_MACRO_CONFIG" ]]; then
  cp -a "$LEGACY_MACRO_CONFIG" "$BACKUP_DIR/sunlu_s2.cfg.$STAMP"
fi
if [[ -e "$LEGACY_AGENT_CONFIG" ]]; then
  cp -a "$LEGACY_AGENT_CONFIG" "$BACKUP_DIR/sunlu_s2_agent.ini.$STAMP"
fi
if [[ -e "$NAVI_CONFIG" ]]; then
  cp -a "$NAVI_CONFIG" "$BACKUP_DIR/navi.json.$STAMP"
fi

install -d -m 0755 "$INSTALL_ROOT/moonraker_sunlu_s2"
install -m 0644 "$SCRIPT_DIR/moonraker_sunlu_s2/__init__.py" "$INSTALL_ROOT/moonraker_sunlu_s2/__init__.py"
install -m 0644 "$SCRIPT_DIR/moonraker_sunlu_s2/agent.py" "$INSTALL_ROOT/moonraker_sunlu_s2/agent.py"
install -m 0644 "$SCRIPT_DIR/README.md" "$INSTALL_ROOT/README.md"
install -m 0644 "$SCRIPT_DIR/config/sunlu_s2_macros.cfg" "$MACRO_CONFIG"
if [[ ! -e "$HOOK_CONFIG" ]]; then
  install -m 0644 "$SCRIPT_DIR/config/sunlu_s2_hooks.cfg" "$HOOK_CONFIG"
fi

install -d -m 0755 "$THEME_DIR"
TEMP_NAVI="$(mktemp)"
python3 "$SCRIPT_DIR/scripts/update_navi.py" "$NAVI_CONFIG" "$TEMP_NAVI" "$WEBUI_URL"
install -m 0644 "$TEMP_NAVI" "$NAVI_CONFIG"
rm -f "$TEMP_NAVI"

if [[ ! -e "$AGENT_CONFIG" && -e "$LEGACY_AGENT_CONFIG" ]]; then
  install -m 0600 "$LEGACY_AGENT_CONFIG" "$AGENT_CONFIG"
fi

if [[ ! -e "$AGENT_CONFIG" ]]; then
  install -m 0600 /dev/null "$AGENT_CONFIG"
  {
    echo "[dryer]"
    echo "url = $DRYER_URL"
    echo "request_timeout = 5"
    echo "poll_interval = 1"
    echo "config_refresh_interval = 30"
    echo
    echo "[moonraker]"
    echo "socket = $COMMS_DIR/moonraker.sock"
    echo
    echo "[agent]"
    echo "log_level = INFO"
  } > "$AGENT_CONFIG"
fi

SAVE_CONFIG_MARKER="#*# <---------------------- SAVE_CONFIG ---------------------->"
TEMP_PRINTER="$(mktemp)"
awk -v marker="$SAVE_CONFIG_MARKER" -v include="$INCLUDE_LINE" -v hook_include="$HOOK_INCLUDE_LINE" -v legacy_include="$LEGACY_INCLUDE_LINE" '
  $0 == "# Standalone SUNLU S2 dryer controller" || $0 == include || $0 == hook_include || $0 == legacy_include { next }
  $0 == marker {
    print "# Standalone SUNLU S2 dryer controller"
    print include
    print hook_include
    print ""
    inserted = 1
  }
  { print }
  END {
    if (!inserted) {
      print ""
      print "# Standalone SUNLU S2 dryer controller"
      print include
      print hook_include
    }
  }
' "$PRINTER_CONFIG" > "$TEMP_PRINTER"
install -m 0644 "$TEMP_PRINTER" "$PRINTER_CONFIG"
rm -f "$TEMP_PRINTER"

chown -R "$SERVICE_USER:$SERVICE_GROUP" "$INSTALL_ROOT" "$MACRO_CONFIG" "$HOOK_CONFIG" "$AGENT_CONFIG" "$NAVI_CONFIG" "$BACKUP_DIR"

TEMP_SERVICE="$(mktemp)"
trap 'rm -f "$TEMP_SERVICE"' EXIT
sed \
  -e "s|__SERVICE_USER__|$SERVICE_USER|g" \
  -e "s|__SERVICE_GROUP__|$SERVICE_GROUP|g" \
  -e "s|__INSTALL_ROOT__|$INSTALL_ROOT|g" \
  -e "s|__CONFIG_PATH__|$AGENT_CONFIG|g" \
  "$SCRIPT_DIR/systemd/moonraker-sunlu-s2.service.in" > "$TEMP_SERVICE"

sudo install -m 0644 "$TEMP_SERVICE" "$SERVICE_FILE"
sudo systemctl daemon-reload
sudo systemctl enable moonraker-sunlu-s2.service
sudo systemctl restart moonraker-sunlu-s2.service
sudo systemctl is-active --quiet moonraker-sunlu-s2.service

# Remove the old names only after the replacement service has started
# successfully. Timestamped copies remain in .sunlu_s2_backups.
rm -f "$LEGACY_AGENT_CONFIG" "$LEGACY_MACRO_CONFIG"

echo "Installed moonraker-sunlu-s2."
echo "Agent:  $INSTALL_ROOT"
echo "Config: $AGENT_CONFIG"
echo "Macros: $MACRO_CONFIG"
echo "Hooks:  $HOOK_CONFIG (preserved on upgrades)"
echo "Web UI: $NAVI_CONFIG -> $WEBUI_URL"
echo "Backup: $BACKUP_DIR"
echo "Klipper has not been restarted. Run RESTART once you are ready to load the macros."
