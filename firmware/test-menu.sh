#!/bin/bash
set -eu
cd "$(dirname "$0")"
if (( EUID != 0 )); then
  zenity --question --width=490 --title="PrismBoot animated test" --text="Add or remove the optional animated test in GRUB? Existing OS choices stay in place. Keep your recovery key available. Ubuntu may return to GRUB. No automatic restart." --ok-label="Continue" || exit
  if result=$(pkexec /bin/bash "$PWD/test-menu.sh" "${1:-add}" 2>&1); then
    zenity --info --no-markup --text="$result"
  else
    zenity --error --no-markup --text="Update did not complete. $result"
  fi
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
grep -qE 'windows-choice|bootmgfw\.efi' "$cfg"
backup=$(mktemp -d /var/backups/prism-test.XXXXXXXX)
cp -p "$cfg" "$backup/grub.cfg"
if [[ -e $hook ]]; then
  grep -qx '# PrismBoot optional test v1' "$hook"
  cp -p "$hook" "$backup/hook"
fi
regen_grub() {
  if command -v update-grub >/dev/null 2>&1; then
    update-grub
  elif command -v grub2-mkconfig >/dev/null 2>&1; then
    grub2-mkconfig -o "$cfg"
  elif command -v grub-mkconfig >/dev/null 2>&1; then
    grub-mkconfig -o "$cfg"
  else
    echo 'No GRUB config generator found.'
    return 1
  fi
}
if [[ ${1:-} == remove ]]; then
  test -f "$backup/hook"
  rm -- "$hook"
  if regen_grub && grub-script-check "$cfg" && ! grep -q 'prism-animated-test' "$cfg"; then
    rm -f -- "$dir/Prism.efi"
    echo 'Test entry removed.'
  else
    cp -p "$backup/hook" "$hook"
    cp -p "$backup/grub.cfg" "$cfg"
    exit 1
  fi
  exit
fi
expected=$(python3 -c 'import json; print(json.load(open("manifest.json"))["sha256"])')
echo "$expected  target/Prism.efi" | sha256sum -c -
if mokutil --sb-state | grep -q 'SecureBoot enabled'; then
  echo 'Secure Boot is enabled. Sign Prism.efi with your enrolled MOK key (firmware/sign.sh) before installing.'
  exit 1
fi
if [[ -e "$dir/Prism.efi" ]]; then cmp target/Prism.efi "$dir/Prism.efi"; fi
mkdir -p "$dir"
cp target/Prism.efi "$dir/Prism.efi"
sync -f "$dir/Prism.efi"
cmp target/Prism.efi "$dir/Prism.efi"
rollback() {
  cp -p "$backup/grub.cfg" "$cfg"
  if [[ -f "$backup/hook" ]]; then cp -p "$backup/hook" "$hook"; else rm -f -- "$hook"; fi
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
regen_grub
grub-script-check "$cfg"
grep -qE '^menuentry .*' "$cfg"
grep -qE 'windows-choice|bootmgfw\.efi' "$cfg"
grep -q '^menuentry .*prism-animated-test' "$cfg"
trap - ERR
echo "Verified. Choose PrismBoot animated test in GRUB after restarting. Backup: $backup"
