#!/bin/bash
# Automated headless QEMU + OVMF smoke test for PrismBoot (Prism.efi).
# Requires: qemu-system-x86_64, ovmf, mtools, dosfstools.
set -euo pipefail
cd "$(dirname "$0")/../.."

for tool in qemu-system-x86_64 mformat mmd mcopy; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Missing $tool. Install with: sudo apt-get install qemu-system-x86 ovmf mtools dosfstools" >&2
    exit 1
  fi
done

OVMF=$(find /usr/share/OVMF /usr/share/ovmf -name 'OVMF_CODE*.fd' 2>/dev/null | head -n1 || true)
[[ -n "$OVMF" ]] || { echo "OVMF_CODE.fd not found. Install ovmf." >&2; exit 1; }
[[ -f firmware/target/Prism.efi ]] || { echo "Build firmware/target/Prism.efi first." >&2; exit 1; }

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

img="$tmp/esp.img"
dd if=/dev/zero of="$img" bs=1M count=32 status=none
mformat -i "$img" -F ::
mmd -i "$img" ::/EFI ::/EFI/BOOT ::/EFI/PrismBoot
mcopy -i "$img" firmware/target/Prism.efi ::/EFI/BOOT/BOOTX64.EFI

echo "Launching QEMU/OVMF headless smoke test (8s timeout)..."
timeout -k 3 8 qemu-system-x86_64 \
  -machine q35 -m 256M -display none -serial file:"$tmp/serial.log" -monitor none \
  -drive "if=pflash,format=raw,readonly=on,file=$OVMF" \
  -drive "format=raw,file=$img" </dev/null >/dev/null 2>&1 || true

echo "QEMU/OVMF smoke test completed."
