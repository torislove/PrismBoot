#!/bin/bash
# Build clean, public release packages for all Linux and Windows users.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

VERSION=$(python3 -c 'import json; print(json.load(open("firmware/manifest.json")).get("version", "0.2.0-dev"))')
OUT="dist"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

mkdir -p "$OUT"
rm -f "$OUT"/prismboot-"$VERSION"* "$OUT"/SHA256SUMS.txt

PKG="$STAGE/prismboot-$VERSION"
mkdir -p "$PKG"

for item in \
  README.md LICENSE LICENSE-MIT NOTICE llms.txt DISCLAIMER.md CONTRIBUTING.md SECURITY.md \
  index.html app.html app.js live.py live.js health.py prism_core.py prism_grub.py prism_service.py prism_reconnect.py prism_capsule.py direct.py prismboot_window.py \
  install.sh install-windows.ps1 PrismBoot-App.ps1 uninstall.sh package.sh apply.sh controls.sh direct.sh restore-standard-grub.sh prismboot-launcher.sh \
  help.grub maintenance.grub power.grub trial.grub \
  PrismBoot-Status.cmd \
  assets docs firmware theme tests systemd .github; do
  [[ -e "$item" ]] && cp -a "$item" "$PKG/"
done

# Remove local build intermediates, caches, and oversized legacy binaries from public tarball
rm -rf "$PKG/firmware/target"
find "$PKG" -name '__pycache__' -type d -exec rm -rf {} + 2>/dev/null || true
find "$PKG" -name '*.pyc' -delete 2>/dev/null || true

# Rebuild tiny PRZ1 asset pack if Pillow available
if python3 -c 'import PIL' >/dev/null 2>&1; then
  python3 "$PKG/firmware/art.py" >/dev/null
  rm -f "$PKG/firmware/target/art.bin" "$PKG/firmware/target/art.o" "$PKG/firmware/target/prism.so" "$PKG/firmware/target/main.o"
fi

# 1. Cross-platform Linux source + installer archive
tar -C "$STAGE" -czf "$OUT/prismboot-$VERSION.tar.gz" "prismboot-$VERSION"

# 2. Standalone Windows companion archive
WIN_STAGE="$STAGE/prismboot-windows-$VERSION"
mkdir -p "$WIN_STAGE"
cp "$PKG/PrismBoot-Status.cmd" "$PKG/PrismBoot-App.ps1" "$PKG/install-windows.ps1" "$PKG/index.html" "$PKG/README.md" "$PKG/LICENSE" "$PKG/LICENSE-MIT" "$PKG/DISCLAIMER.md" "$WIN_STAGE/"
cp -a "$PKG/assets" "$WIN_STAGE/"
cp "$PKG/docs/SIMPLE_GUIDE.md" "$WIN_STAGE/"
python3 - "$WIN_STAGE" "$OUT/prismboot-$VERSION-windows.zip" <<'PY'
import sys, zipfile
from pathlib import Path
src, dst = Path(sys.argv[1]), Path(sys.argv[2])
with zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED) as zf:
    for f in sorted(src.rglob("*")):
        if f.is_file():
            zf.write(f, f.relative_to(src.parent))
PY

(cd "$OUT" && sha256sum "prismboot-$VERSION.tar.gz" "prismboot-$VERSION-windows.zip" > SHA256SUMS.txt)
ls -lh "$OUT"
cat "$OUT/SHA256SUMS.txt"
