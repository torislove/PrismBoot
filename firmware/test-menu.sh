#!/bin/bash
set -eu
cd "$(dirname "$0")"
if (( EUID != 0 ));then
 zenity --question --width=490 --title="PrismBoot animated test" --text="Add or remove the optional animated test in GRUB? Existing OS choices stay in place. This unsigned prototype has only been tested in a virtual machine. Keep your recovery key available. Ubuntu may return to GRUB. No automatic restart." --ok-label="Continue" || exit
 if result=$(pkexec /bin/bash "$PWD/test-menu.sh" "${1:-add}" 2>&1);then zenity --info --no-markup --text="$result";else zenity --error --no-markup --text="Update did not complete. $result";fi
 exit
fi
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
export LC_ALL=C
esp=/boot/efi
dir=$esp/EFI/PrismBootTest
hook=/etc/grub.d/13_prism_test
cfg=/boot/grub/grub.cfg
uuid=$(findmnt -no UUID -M "$esp")
[[ "$uuid" =~ ^[a-fA-F0-9]{4}-[a-fA-F0-9]{4}$ ]] || exit 1
test -s "$esp/EFI/ubuntu/shimx64.efi"
test -s "$esp/EFI/Microsoft/Boot/bootmgfw.efi"
grep -q 'windows-choice' "$cfg"
backup=$(mktemp -d /var/backups/prism-test.XXXXXXXX)
cp -p "$cfg" "$backup/grub.cfg"
if [[ -e $hook ]];then
 grep -qx '# PrismBoot optional test v1' "$hook"
 cp -p "$hook" "$backup/hook"
fi
if [[ ${1:-} == remove ]];then
 test -f "$backup/hook"
 rm -- "$hook"
 if update-grub && grub-script-check "$cfg" && ! grep -q 'prism-animated-test' "$cfg";then
  rm -f -- "$dir/Prism.efi"
  echo 'Test entry removed.'
 else
  cp -p "$backup/hook" "$hook";cp -p "$backup/grub.cfg" "$cfg";exit 1
 fi
 exit
fi
mokutil --sb-state |grep -q 'SecureBoot disabled'
echo 'da0dea3c90d0cda7d9cec3fd8d948aee5583f601a237e1d4d2a9c45deea9fa3c  target/Prism.efi' |sha256sum -c -
if [[ -e "$dir/Prism.efi" ]];then cmp target/Prism.efi "$dir/Prism.efi";fi
mkdir -p "$dir"
cp target/Prism.efi "$dir/Prism.efi"
sync -f "$dir/Prism.efi"
cmp target/Prism.efi "$dir/Prism.efi"
rollback(){
 cp -p "$backup/grub.cfg" "$cfg"
 if [[ -f "$backup/hook" ]];then cp -p "$backup/hook" "$hook";else rm -f -- "$hook";fi
 echo "Previous menu restored. Backup: $backup"
}
trap rollback ERR
cat > "$hook" <<EOF
#!/bin/sh
# PrismBoot optional test v1
exec tail -n +4 "\$0"
menuentry 'PrismBoot animated test' --id prism-animated-test {
 insmod part_gpt
 insmod fat
 insmod chain
 search --no-floppy --fs-uuid --set=root $uuid
 chainloader /EFI/PrismBootTest/Prism.efi
}
EOF
chmod 755 "$hook"
update-grub
grub-script-check "$cfg"
grep -q '^menuentry .*Ubuntu' "$cfg"
grep -q '^menuentry .*windows-choice' "$cfg"
grep -q '^menuentry .*prism-animated-test' "$cfg"
trap - ERR
echo "Verified. Choose PrismBoot animated test in GRUB after restarting. Backup: $backup"
