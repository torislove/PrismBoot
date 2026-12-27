#!/bin/bash
cd "$(dirname "$0")" || exit
action=$(zenity --list --width=540 --height=350 --title="PrismBoot startup" --text="Experimental · No automatic restart" --column=Action '1. Update glass cards and try once' '2. Make PrismBoot first' 'Restore normal GRUB startup') || exit
case "$action" in
1*) op=trial;;
2*) op=enable;;
Restore*) op=undo;;
*) exit;;
esac
zenity --question --width=500 --text="$action?

Keep your BitLocker recovery key and firmware boot menu available. The new firmware replaces only the experimental image after a backup. Press T for text mode. Windows updates may require selecting Windows each time. Ubuntu and Windows firmware entries will remain available." || exit
if msg=$(pkexec /usr/bin/python3 -I "$PWD/direct.py" "$op" 2>&1);then zenity --info --no-markup --text="$msg";else zenity --error --no-markup --text="$msg";fi
