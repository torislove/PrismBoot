#!/bin/bash
cd "$(dirname "$0")" || exit
action=$(zenity --list --width=650 --height=520 --title='PrismBoot Controls' --text='Nothing restarts automatically. Select a maintenance action.' --column=Action 'Animated startup' 'Open live status' 'Add animated GRUB test' 'Remove animated GRUB test' 'Install centered GRUB theme and maintenance controls' 'Windows for one GRUB start' 'Windows for three GRUB starts' 'Ubuntu for one GRUB start' 'Ubuntu for three GRUB starts' 'Cancel maintenance' 'Restore previous theme and remove controls') || exit
case "$action" in
 Animated*) exec ./direct.sh;;
 Add*) exec ./firmware/test-menu.sh add;;
 Remove*) exec ./firmware/test-menu.sh remove;;
 Open*) xdg-open http://127.0.0.1:8786/;exit;;
 Install*) op=install;;
 Windows*one*) op=windows1;;
 Windows*three*) op=windows3;;
 Ubuntu*one*) op=ubuntu1;;
 Ubuntu*three*) op=ubuntu3;;
 Cancel*) op=cancel;;
 Restore*) op=restore;;
 *) exit;;
esac
if [[ "$op" == install && -x /etc/grub.d/98_prism_maintenance ]]; then
 zenity --info --text="PrismBoot GRUB controls are already installed. No further approval is needed. The GRUB menu is static. Animated firmware is a separate experimental build."
 exit 0
fi
zenity --question --width=510 --title="Confirm boot setting" --text="$action?

Experimental. Have a working recovery route and your BitLocker recovery key if enabled. Maintenance selects the specified system after 8 seconds for a fixed number of GRUB visits. Press an arrow key to intervene. It cannot detect when an update finishes. No reboot will be requested." || exit
if msg=$(pkexec /bin/bash "$PWD/apply.sh" "$op" 2>&1);then
 zenity --info --no-markup --text="Completed. $msg"
else
 zenity --error --no-markup --text="Could not complete the action. Check administrator access and GRUB compatibility. $msg"
fi
