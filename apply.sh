#!/bin/bash
set -euo pipefail
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
cd "$(dirname "$0")"
[[ $EUID == 0 ]] || { echo 'Administrator approval required.'; exit 1; }
cfg=/boot/grub/grub.cfg
envfile=/boot/grub/grubenv
hook=/etc/grub.d/98_prism_maintenance
target=/boot/grub/themes/dual-glass
backup=/var/backups/prismboot-v1
state(){ grub-editenv "$envfile" list; }
case "${1:-}" in
 cancel) grub-editenv "$envfile" unset prism_left prism_os;exit;;
 windows1|windows3|ubuntu1|ubuntu3|install|restore) ;;
 *) exit 2;;
esac
[[ -s $cfg && -s $envfile && -d $target ]] || { echo 'Requires existing dual-glass GRUB installation.';exit 1; }
grep -q '^menuentry .*windows-choice' "$cfg"
grep -q '^menuentry .*Ubuntu' "$cfg"
if [[ "$1" != install && "$1" != restore ]]; then
 test -x "$hook"
 grep -q '^### BEGIN /etc/grub.d/98_prism_maintenance ###' "$cfg"
 [[ "$(findmnt -no FSTYPE -T "$envfile")" == ext4 ]]
 [[ "$(lsblk -ndo TYPE "$(findmnt -no SOURCE -T "$envfile")")" == part ]]
 [[ -s /boot/efi/EFI/Microsoft/Boot/bootmgfw.efi ]]
 first=$(grep '^menuentry ' "$cfg"|head -1)
 [[ $first == *Ubuntu* ]]
 vars=$(state)
 if grep -Eq '^(next_entry|recordfail|initrdfail|prism_left)=[^0]' <<<"$vars";then echo "Existing override or recovery state. Cancel or resolve it first.";exit 1;fi
 grub-editenv "$envfile" set "prism_os=${1%?}" "prism_left=${1: -1}"
 state |grep '^prism_'
 exit
fi
if [[ "$1" == restore ]];then
 test -f "$backup/original/theme.txt"
 grub-editenv "$envfile" unset prism_left prism_os
 if [[ -f $hook ]];then grep -q '^# PrismBoot maintenance v1$' "$hook";rm -- "$hook";fi
 cp -a "$backup/original/." "$target/"
 update-grub
 grub-script-check "$cfg"
 exit
fi
[[ ! -e $hook ]] || { echo 'Already installed. Restore before reinstalling.';exit 1; }
grub-script-check maintenance.grub
install -d -m 700 "$backup"
if [[ ! -e $backup/original ]];then cp -a "$target" "$backup/original";fi
cp -a "$cfg" "$backup/last.cfg"
rollback(){ rm -f -- "$hook";cp -a "$backup/original/." "$target/";cp -a "$backup/last.cfg" "$cfg";echo 'Restored prior files.'; }
trap rollback ERR
install -m 644 theme/{theme.txt,*.png} "$target/"
install -m 644 theme/icons/*.png "$target/icons/"
printf '%s\n' '#!/bin/sh' '# PrismBoot maintenance v1' 'exec tail -n +4 "$0"' >"$hook"
cat maintenance.grub >>"$hook"
chmod 755 "$hook"
update-grub
grub-script-check "$cfg"
grep -q '^### BEGIN /etc/grub.d/98_prism_maintenance ###' "$cfg"
grep -q 'set theme=.*dual-glass/theme.txt' "$cfg"
grep -q '^menuentry .*windows-choice' "$cfg"
grep -q '^menuentry .*Ubuntu' "$cfg"
trap - ERR
echo 'Installed. Normal boot policy unchanged. Restart manually to test.'
