#!/bin/bash
# Universal per-user Linux installer for PrismBoot (no root required).
# Never modifies /boot, GRUB, or EFI boot order.
set -euo pipefail

SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
BIN_HOME="${XDG_BIN_HOME:-$HOME/.local/bin}"
CONFIG_HOME="${XDG_CONFIG_HOME:-$HOME/.config}"
APP_DIR="$DATA_HOME/prismboot"
DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"

INSTALL_DESKTOP=1
ENABLE_SERVICE=1
ENABLE_RECONNECT=0
DEV_MODE=0

for arg in "$@"; do
  case "$arg" in
    --no-desktop) INSTALL_DESKTOP=0 ;;
    --no-service) ENABLE_SERVICE=0 ;;
    --with-reconnect) ENABLE_RECONNECT=1 ;;
    --dev) DEV_MODE=1 ;;
    -h|--help)
      echo "Usage: bash install.sh [--no-desktop] [--no-service] [--with-reconnect] [--dev]"
      exit 0
      ;;
    *) echo "Unknown option: $arg" >&2; exit 2 ;;
  esac
done

echo "Installing PrismBoot for user: $USER"

if ! command -v python3 >/dev/null 2>&1; then
  echo "Error: python3 is required." >&2
  echo "  Debian/Ubuntu: sudo apt install python3" >&2
  echo "  Fedora:        sudo dnf install python3" >&2
  echo "  Arch:          sudo pacman -S python" >&2
  exit 1
fi

for opt in zenity curl pkexec efibootmgr; do
  if ! command -v "$opt" >/dev/null 2>&1; then
    echo "Note: optional tool '$opt' not found (some GUI/firmware actions may be unavailable)."
  fi
done

mkdir -p "$DATA_HOME/applications" "$BIN_HOME" "$CONFIG_HOME/systemd/user"

if (( DEV_MODE )); then
  rm -rf "$APP_DIR"
  ln -s "$SRC" "$APP_DIR"
  echo "Linked $APP_DIR -> $SRC (dev mode)"
else
  rm -rf "$APP_DIR"
  mkdir -p "$APP_DIR"
  for item in \
    README.md LICENSE LICENSE-MIT DISCLAIMER.md CONTRIBUTING.md SECURITY.md \
    index.html app.html app.js live.py live.js health.py prism_core.py prism_grub.py prism_service.py prism_reconnect.py direct.py \
    install.sh install-windows.ps1 uninstall.sh package.sh apply.sh controls.sh direct.sh restore-standard-grub.sh prismboot-launcher.sh \
    help.grub maintenance.grub power.grub trial.grub \
    assets docs firmware theme tests systemd; do
    if [[ -e "$SRC/$item" ]]; then
      cp -a "$SRC/$item" "$APP_DIR/"
    fi
  done
  # Strip heavy non-essential build intermediates from installed copy
  rm -f "$APP_DIR/firmware/target/art.bin" "$APP_DIR/firmware/target/art.o" "$APP_DIR/firmware/target/prism.so" "$APP_DIR/firmware/target/main.o"
  find "$APP_DIR" -name '__pycache__' -type d -exec rm -rf {} + 2>/dev/null || true
  chmod +x "$APP_DIR/prismboot-launcher.sh" "$APP_DIR/apply.sh" "$APP_DIR/controls.sh" \
           "$APP_DIR/direct.sh" "$APP_DIR/restore-standard-grub.sh" "$APP_DIR/prism_grub.py" \
           "$APP_DIR/prism_service.py" "$APP_DIR/prism_reconnect.py" "$APP_DIR/uninstall.sh" 2>/dev/null || true
fi

cat > "$BIN_HOME/prismboot" <<EOF
#!/bin/bash
export PRISMBOOT_HOME="$APP_DIR"
exec "$APP_DIR/prismboot-launcher.sh" "\$@"
EOF
chmod 755 "$BIN_HOME/prismboot"

cat > "$DATA_HOME/applications/prismboot.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=PrismBoot
Comment=Open-source multi-boot dashboard, GRUB theme manager, and UEFI boot controls
Icon=$APP_DIR/assets/prism.svg
Exec=$BIN_HOME/prismboot
Terminal=false
Categories=System;Utility;
EOF
chmod 755 "$DATA_HOME/applications/prismboot.desktop"

if (( INSTALL_DESKTOP )) && [[ -d "$DESKTOP_DIR" ]]; then
  cp "$DATA_HOME/applications/prismboot.desktop" "$DESKTOP_DIR/PrismBoot.desktop"
  chmod 755 "$DESKTOP_DIR/PrismBoot.desktop"
  command -v gio >/dev/null 2>&1 && gio set "$DESKTOP_DIR/PrismBoot.desktop" metadata::trusted true 2>/dev/null || true
fi

if (( ENABLE_SERVICE )) && command -v systemctl >/dev/null 2>&1; then
  cp "$APP_DIR/systemd/prismboot-live.service" "$CONFIG_HOME/systemd/user/prismboot-live.service"
  systemctl --user daemon-reload 2>/dev/null || true
  systemctl --user enable --now prismboot-live.service 2>/dev/null || true
  if (( ENABLE_RECONNECT )) && [[ -f "$APP_DIR/systemd/prismboot-reconnect.service" ]]; then
    cp "$APP_DIR/systemd/prismboot-reconnect.service" "$CONFIG_HOME/systemd/user/prismboot-reconnect.service"
    systemctl --user daemon-reload 2>/dev/null || true
    systemctl --user enable prismboot-reconnect.service 2>/dev/null || true
    echo "  Post-login reconnect:    enabled (Wi-Fi & trusted Bluetooth)"
  fi
fi

echo ""
echo "PrismBoot installed successfully!"
echo "  App menu / Desktop icon: PrismBoot"
echo "  CLI launcher:            $BIN_HOME/prismboot"
echo "  Live dashboard:          http://127.0.0.1:8786/"
echo "  Uninstall anytime:       bash $APP_DIR/uninstall.sh"
echo ""
echo "No boot settings were changed."
