#!/bin/bash
cd "$(dirname "$0")" || exit

ensure_live() {
  if ! curl -fsS --max-time 1 http://127.0.0.1:8786/status >/dev/null 2>&1; then
    systemctl --user start prismboot-live.service 2>/dev/null || nohup python3 -B "$PWD/live.py" >/dev/null 2>&1 &
    for _ in 1 2 3 4 5 6; do
      sleep 0.25
      curl -fsS --max-time 1 http://127.0.0.1:8786/status >/dev/null 2>&1 && break
    done
  fi
  exec "$PWD/prismboot-launcher.sh"
}

action=$(zenity --list --width=680 --height=560 --title='PrismBoot Controls' \
  --text='Nothing restarts automatically. Select an action.' \
  --column=Action \
  'Open live status dashboard' \
  'Animated UEFI startup (direct trial / enable / undo)' \
  'Install dual-glass GRUB theme' \
  'Restore previous GRUB theme' \
  'Install PrismBoot help, power and maintenance controls' \
  'Windows for one GRUB start' \
  'Windows for three GRUB starts' \
  'Linux for one GRUB start' \
  'Linux for three GRUB starts' \
  'Cancel maintenance' \
  'Restore plain GRUB and remove help and maintenance') || exit

case "$action" in
  Open*) ensure_live; exit 0 ;;
  Animated*) exec ./direct.sh ;;
  Install*theme*) op=install-theme ;;
  Restore*theme*) op=restore-theme ;;
  Install*help*) op=install ;;
  Windows*one*) op=windows1 ;;
  Windows*three*) op=windows3 ;;
  Linux*one*) op=linux1 ;;
  Linux*three*) op=linux3 ;;
  Cancel*) op=cancel ;;
  Restore*plain*) op=restore ;;
  *) exit 0 ;;
esac

if [[ "$op" == install && -x /etc/grub.d/98_prism_maintenance ]]; then
  zenity --info --text="PrismBoot GRUB controls are already installed. No further approval is needed. Animated firmware is a separate optional build."
  exit 0
fi

zenity --question --width=520 --title="Confirm boot setting" --text="$action?

Have a working recovery route and your BitLocker recovery key if enabled. Maintenance selects the specified system after 8 seconds for a fixed number of GRUB visits. Press an arrow key to intervene. It cannot detect when an update finishes. No reboot will be requested." || exit

command=("$PWD/apply.sh" "$op")
if [[ $op == restore ]]; then
  command=("$PWD/restore-standard-grub.sh")
fi
if msg=$(pkexec /bin/bash "${command[@]}" 2>&1); then
  zenity --info --no-markup --text="Completed. $msg"
else
  zenity --error --no-markup --text="Could not complete the action. Check administrator access and GRUB compatibility. $msg"
fi
