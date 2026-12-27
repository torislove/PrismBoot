#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
[[ $EUID == 0 ]] || { echo 'Administrator approval required.';exit 1; }
/usr/bin/python3 -I direct.py undo
/bin/bash apply.sh restore
grub-script-check /boot/grub/grub.cfg
echo 'Standard startup restored. The inactive PrismBoot EFI file and recovery backups are retained.'
