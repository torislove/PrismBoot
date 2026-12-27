#!/bin/bash
# Clean per-user uninstaller for PrismBoot.
# Does not touch /boot or EFI entries automatically — run restore-standard-grub.sh first if enabled.
set -euo pipefail

DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
BIN_HOME="${XDG_BIN_HOME:-$HOME/.local/bin}"
CONFIG_HOME="${XDG_CONFIG_HOME:-$HOME/.config}"
DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"

if command -v systemctl >/dev/null 2>&1; then
  systemctl --user disable --now prismboot-live.service 2>/dev/null || true
  systemctl --user disable prismboot-reconnect.service 2>/dev/null || true
  rm -f "$CONFIG_HOME/systemd/user/prismboot-live.service" \
        "$CONFIG_HOME/systemd/user/prismboot-reconnect.service"
  systemctl --user daemon-reload 2>/dev/null || true
fi

rm -f "$BIN_HOME/prismboot" \
      "$DATA_HOME/applications/prismboot.desktop" \
      "$DESKTOP_DIR/PrismBoot.desktop"
rm -rf "$DATA_HOME/prismboot"

echo "PrismBoot desktop app, isolated UI data, and background services removed."
echo "If you installed GRUB themes/hooks or direct UEFI startup earlier, run:"
echo "  sudo bash restore-standard-grub.sh"
echo "  sudo python3 prism_grub.py restore-all"
