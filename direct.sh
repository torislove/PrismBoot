#!/bin/bash
cd "$(dirname "$0")" || exit
action=$(zenity --list --width=680 --height=360 --title="PrismBoot startup" \
  --text="Direct UEFI startup · No automatic restart" --column=Action \
  'Direct Linux trial — skip GRUB once' \
  '1. Try glass cards once' \
  '2. Make PrismBoot first' \
  'Restore normal GRUB startup') || exit
case "$action" in
  Direct*) op=quick ;;
  1*) op=trial ;;
  2*) op=enable ;;
  Restore*) op=undo ;;
  *) exit ;;
esac
zenity --question --width=520 --text="$action?

Direct trial adds a GRUB script to hide the next normal GRUB menu for two seconds. Choose your Linux entry. If you select Windows instead, the skip remains for the next GRUB visit. Hold Shift to show GRUB.

Keep your BitLocker recovery key and firmware boot menu available offline. Press H for help, C for high contrast, T for text mode, and G to retry graphics. Restore returns to GRUB and cancels PrismBoot maintenance. Vendor firmware entries always remain available." || exit
if msg=$(pkexec /usr/bin/python3 -I "$PWD/direct.py" "$op" 2>&1); then
  zenity --info --no-markup --text="$msg"
else
  zenity --error --no-markup --text="$msg"
fi
