#!/bin/bash
# Build a real double-clickable Debian/Ubuntu/Mint/Pop!_OS .deb installer for PrismBoot.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

VERSION="$(python3 -c 'import json; print(json.load(open("firmware/manifest.json")).get("version", "0.7.0"))')"
ARCH="amd64"
PKG_NAME="prismboot_${VERSION}_${ARCH}"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

mkdir -p "$STAGE/$PKG_NAME/DEBIAN" \
         "$STAGE/$PKG_NAME/opt/prismboot" \
         "$STAGE/$PKG_NAME/usr/bin" \
         "$STAGE/$PKG_NAME/usr/share/applications" \
         "$STAGE/$PKG_NAME/usr/share/icons/hicolor/scalable/apps" \
         "$ROOT/dist"

for item in \
  README.md LICENSE LICENSE-MIT NOTICE llms.txt DISCLAIMER.md CONTRIBUTING.md SECURITY.md \
  index.html app.html app.js live.py live.js health.py prism_core.py prism_grub.py prism_service.py prism_reconnect.py prism_capsule.py direct.py prismboot_window.py \
  install.sh uninstall.sh apply.sh controls.sh direct.sh restore-standard-grub.sh prismboot-launcher.sh \
  help.grub maintenance.grub power.grub trial.grub \
  assets docs firmware theme tests systemd; do
  [[ -e "$item" ]] && cp -a "$item" "$STAGE/$PKG_NAME/opt/prismboot/"
done

rm -f "$STAGE/$PKG_NAME/opt/prismboot/firmware/target/art.bin" \
      "$STAGE/$PKG_NAME/opt/prismboot/firmware/target/art.o" \
      "$STAGE/$PKG_NAME/opt/prismboot/firmware/target/prism.so" \
      "$STAGE/$PKG_NAME/opt/prismboot/firmware/target/main.o"
find "$STAGE/$PKG_NAME/opt/prismboot" -name '__pycache__' -type d -exec rm -rf {} + 2>/dev/null || true
find "$STAGE/$PKG_NAME/opt/prismboot" -name '*.pyc' -delete 2>/dev/null || true
chmod +x "$STAGE/$PKG_NAME/opt/prismboot/prismboot-launcher.sh" \
         "$STAGE/$PKG_NAME/opt/prismboot/prismboot_window.py" \
         "$STAGE/$PKG_NAME/opt/prismboot/apply.sh" \
         "$STAGE/$PKG_NAME/opt/prismboot/controls.sh" \
         "$STAGE/$PKG_NAME/opt/prismboot/direct.sh" \
         "$STAGE/$PKG_NAME/opt/prismboot/restore-standard-grub.sh" \
         "$STAGE/$PKG_NAME/opt/prismboot/prism_grub.py" \
         "$STAGE/$PKG_NAME/opt/prismboot/prism_service.py" \
         "$STAGE/$PKG_NAME/opt/prismboot/prism_reconnect.py" 2>/dev/null || true

cat > "$STAGE/$PKG_NAME/usr/bin/prismboot" <<'EOF'
#!/bin/bash
export PRISMBOOT_HOME="/opt/prismboot"
exec "/opt/prismboot/prismboot-launcher.sh" "$@"
EOF
chmod 755 "$STAGE/$PKG_NAME/usr/bin/prismboot"

cp "$ROOT/assets/prism.svg" "$STAGE/$PKG_NAME/usr/share/icons/hicolor/scalable/apps/prismboot.svg"

cat > "$STAGE/$PKG_NAME/usr/share/applications/com.prismboot.app.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=PrismBoot
Comment=3D Liquid-Glass Multi-Boot Manager (Zero Browser Lock) by Kadiyala Manoj
Icon=prismboot
Exec=/usr/bin/prismboot
Terminal=false
StartupWMClass=com.prismboot.app
StartupNotify=true
Categories=System;Utility;
EOF
chmod 644 "$STAGE/$PKG_NAME/usr/share/applications/com.prismboot.app.desktop"

INSTALLED_KB="$(du -sk "$STAGE/$PKG_NAME/opt/prismboot" | awk '{print $1}')"

cat > "$STAGE/$PKG_NAME/DEBIAN/control" <<EOF
Package: prismboot
Version: ${VERSION}
Section: utils
Priority: optional
Architecture: ${ARCH}
Installed-Size: ${INSTALLED_KB}
Depends: python3, python3-gi, gir1.2-gtk-3.0, gir1.2-webkit2-4.1, curl
Recommends: efibootmgr, pkexec, policykit-1
Maintainer: Kadiyala Manoj <support@scraper.co.in>
Homepage: https://torislove.github.io/PrismBoot/
Description: Free 3D Liquid-Glass Multi-Boot Manager & UEFI Bootloader
 PrismBoot lets dual-boot and multi-boot Linux and Windows users manage UEFI
 boot entries, GRUB themes, UTC clock sync, Wi-Fi/Bluetooth reconnect, and
 zero-secret PrismCapsule continuity from a native GTK3/WebKit2 desktop app
 with zero browser locking.
 Made with love in India by Kadiyala Manoj (https://scraper.co.in).
 Dual-licensed MIT OR Apache-2.0.
EOF

OUT_DEB="$ROOT/dist/${PKG_NAME}.deb"
rm -f "$OUT_DEB"
dpkg-deb --build --root-owner-group "$STAGE/$PKG_NAME" "$OUT_DEB"
ls -lh "$OUT_DEB"
