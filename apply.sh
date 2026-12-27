#!/bin/bash
set -euo pipefail
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
cd "$(dirname "$0")"
[[ $EUID == 0 ]] || { echo 'Administrator approval required.'; exit 1; }
cfg=/boot/grub/grub.cfg
envfile=/boot/grub/grubenv
hook=/etc/grub.d/98_prism_maintenance
theme_dir=/boot/grub/themes/dual-glass
theme_opt=/etc/default/grub.d/zz-prism-theme.cfg
backup=/var/backups/prismboot-v1

state() { grub-editenv "$envfile" list; }

regen_grub() {
  if command -v update-grub >/dev/null 2>&1; then
    update-grub
  elif command -v grub2-mkconfig >/dev/null 2>&1; then
    grub2-mkconfig -o "$cfg"
  elif command -v grub-mkconfig >/dev/null 2>&1; then
    grub-mkconfig -o "$cfg"
  else
    echo 'No GRUB config generator found (update-grub / grub-mkconfig / grub2-mkconfig).'
    return 1
  fi
}

find_windows_entry() {
  if grep -q '^menuentry .*windows-choice' "$cfg"; then
    echo "windows-choice"
    return 0
  fi
  local line
  line=$(grep -Ei "^menuentry ['\"].*Windows" "$cfg" | head -1 || true)
  if [[ -n "$line" ]]; then
    sed -nE "s/^menuentry ['\"]([^'\"]+)['\"].*/\1/p" <<<"$line"
    return 0
  fi
  return 1
}

find_linux_first() {
  local first
  first=$(grep '^menuentry ' "$cfg" | head -1 || true)
  [[ -n "$first" ]] || return 1
  grep -Eiq 'ubuntu|debian|fedora|arch|mint|opensuse|suse|manjaro|pop!_os|nixos|rocky|alma|gentoo|kali|elementary|linux' <<<"$first"
}

case "${1:-}" in
  cancel)
    grub-editenv "$envfile" unset prism_left prism_os prism_skip_once prism_win_entry
    echo 'Maintenance and skip overrides cancelled.'
    exit 0
    ;;
  windows1|windows3|ubuntu1|ubuntu3|linux1|linux3|install|restore|install-theme|restore-theme) ;;
  *) echo "Usage: $0 {install|restore|install-theme|restore-theme|cancel|windows1|windows3|linux1|linux3|ubuntu1|ubuntu3}"; exit 2 ;;
esac

[[ -s $cfg && -s $envfile ]] || { echo 'GRUB configuration or environment missing.'; exit 1; }
win_entry=$(find_windows_entry || true)

if [[ "$1" == install-theme ]]; then
  install -d -m 700 "$backup"
  cp -a "$cfg" "$backup/last.cfg"
  if [[ -d "$theme_dir" && ! -d "$backup/original-theme" ]]; then
    cp -a "$theme_dir" "$backup/original-theme"
  fi
  if [[ -f "$theme_opt" && ! -f "$backup/last-theme.cfg" ]]; then
    cp -a "$theme_opt" "$backup/last-theme.cfg"
  fi
  rollback_theme() {
    cp -a "$backup/last.cfg" "$cfg"
    if [[ -f "$backup/last-theme.cfg" ]]; then
      cp -a "$backup/last-theme.cfg" "$theme_opt"
    else
      rm -f -- "$theme_opt"
    fi
    echo 'Previous theme settings restored.'
  }
  trap rollback_theme ERR
  install -d -m 755 "$theme_dir" "$theme_dir/icons" "$theme_dir/fonts"
  install -m 644 theme/theme.txt theme/*.png "$theme_dir/"
  install -m 644 theme/icons/*.png "$theme_dir/icons/"
  if compgen -G "theme/fonts/*.pf2" >/dev/null; then
    install -m 644 theme/fonts/*.pf2 "$theme_dir/fonts/"
  fi
  install -d -m 755 /etc/default/grub.d
  printf '%s\n' '# PrismBoot theme v1' "GRUB_THEME=\"$theme_dir/theme.txt\"" > "$theme_opt"
  regen_grub
  grub-script-check "$cfg"
  trap - ERR
  echo 'PrismBoot dual-glass theme installed and verified.'
  exit 0
fi

if [[ "$1" == restore-theme ]]; then
  install -d -m 700 "$backup"
  cp -a "$cfg" "$backup/last.cfg"
  if [[ -f "$theme_opt" ]]; then
    grep -q '^# PrismBoot theme v1' "$theme_opt" || { echo 'Unrecognized theme override; refusing to remove.'; exit 1; }
    rm -- "$theme_opt"
  fi
  if [[ -d "$backup/original-theme" ]]; then
    rm -rf -- "$theme_dir"
    cp -a "$backup/original-theme" "$theme_dir"
  fi
  regen_grub
  grub-script-check "$cfg"
  echo 'Previous GRUB theme restored.'
  exit 0
fi

if [[ "$1" != install && "$1" != restore ]]; then
  test -x "$hook"
  grep -q '^### BEGIN /etc/grub.d/98_prism_maintenance ###' "$cfg"
  fstype=$(findmnt -no FSTYPE -T "$envfile")
  [[ "$fstype" == ext4 || "$fstype" == ext3 || "$fstype" == ext2 || "$fstype" == vfat ]] || {
    echo "GRUB cannot safely write grubenv on $fstype. Maintenance counter requires plain ext2/3/4 or FAT."
    exit 1
  }
  target_os="${1%?}"
  [[ "$target_os" == ubuntu ]] && target_os=linux
  if [[ "$target_os" == windows && -z "$win_entry" ]]; then
    echo 'No Windows entry found in GRUB configuration.'
    exit 1
  fi
  find_linux_first || { echo 'A Linux entry must be first in GRUB for maintenance counters.'; exit 1; }
  vars=$(state)
  if grep -Eq '^(next_entry|recordfail|initrdfail|prism_left|prism_skip_once)=[^0]' <<<"$vars"; then
    echo 'Existing override or recovery state. Cancel or resolve it first.'
    exit 1
  fi
  if [[ -n "$win_entry" ]]; then
    grub-editenv "$envfile" set "prism_os=$target_os" "prism_left=${1: -1}" "prism_win_entry=$win_entry"
  else
    grub-editenv "$envfile" set "prism_os=$target_os" "prism_left=${1: -1}"
  fi
  state | grep '^prism_'
  exit 0
fi

install -d -m 700 "$backup"
cp -a "$cfg" "$backup/last.cfg"
had_hook=no
if [[ -e $hook ]]; then
  grep -q '^# PrismBoot maintenance v1$' "$hook"
  if [[ $1 == install ]]; then
    echo 'Maintenance already available.'
    exit 0
  fi
  had_hook=yes
  cp -a "$hook" "$backup/last.hook"
fi

rollback() {
  cp -a "$backup/last.cfg" "$cfg"
  if [[ $1 == install ]]; then
    rm -f -- "$hook"
  elif [[ "$had_hook" == yes && -f "$backup/last.hook" ]]; then
    cp -a "$backup/last.hook" "$hook"
  fi
  echo 'Previous GRUB configuration restored.'
}

if [[ $1 == restore ]]; then
  grub-editenv "$envfile" unset prism_left prism_os prism_skip_once prism_win_entry
  if [[ ! -e $hook ]]; then
    echo 'Maintenance already disabled.'
    exit 0
  fi
  trap 'rollback restore' ERR
  rm -- "$hook"
else
  trap 'rollback install' ERR
  grub-script-check help.grub
  grub-script-check maintenance.grub
  grub-script-check power.grub
  printf '%s\n' '#!/bin/sh' '# PrismBoot maintenance v1' 'exec tail -n +4 "$0"' > "$hook"
  cat help.grub power.grub maintenance.grub >> "$hook"
  chmod 755 "$hook"
fi

regen_grub
grub-script-check "$cfg"
if [[ $1 == install ]]; then
  grep -q '98_prism_maintenance' "$cfg"
fi
trap - ERR
echo 'Maintenance settings saved.'
