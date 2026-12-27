#!/bin/bash
# Opt-in Secure Boot signing helper using a user-owned MOK key (sbsign).
# Never modifies firmware Secure Boot state or enrolls keys automatically.
set -euo pipefail
cd "$(dirname "$0")"

KEY="${MOK_KEY:-}"
CERT="${MOK_CERT:-}"
IN="${1:-target/Prism.efi}"
OUT="${2:-target/Prism.signed.efi}"

if [[ -z "$KEY" || -z "$CERT" ]]; then
  cat <<'EOF'
Usage: MOK_KEY=/path/to/MOK.key MOK_CERT=/path/to/MOK.crt bash firmware/sign.sh [input.efi] [output.efi]

Create and enroll your own Machine Owner Key (MOK) manually if you use Secure Boot:
  openssl req -newkey rsa:2048 -nodes -keyout MOK.key -x509 -days 3650 -subj "/CN=PrismBoot Local MOK/" -out MOK.crt
  openssl x509 -outform DER -in MOK.crt -out MOK.cer
  sudo mokutil --import MOK.cer   # completes on next reboot via MokManager
EOF
  exit 2
fi

command -v sbsign >/dev/null || { echo "sbsign not installed (apt-get install sbsigntool)"; exit 1; }
[[ -f "$KEY" && -f "$CERT" && -f "$IN" ]] || { echo "Missing key, cert, or input EFI file."; exit 1; }

sbsign --key "$KEY" --cert "$CERT" --output "$OUT" "$IN"
if command -v sbverify >/dev/null; then
  sbverify --cert "$CERT" "$OUT"
fi
echo "Signed EFI image written to $OUT"
sha256sum "$OUT"
