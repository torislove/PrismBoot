#!/bin/bash
# Universal PrismBoot desktop launcher (portable for all Linux users).
set -u
APP_DIR="${PRISMBOOT_HOME:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}"

open_live() {
  if ! curl -fsS --max-time 1 http://127.0.0.1:8786/status >/dev/null 2>&1; then
    systemctl --user start prismboot-live.service 2>/dev/null || nohup python3 -B "$APP_DIR/live.py" >/dev/null 2>&1 &
    for _ in 1 2 3 4 5 6; do
      sleep 0.25
      curl -fsS --max-time 1 http://127.0.0.1:8786/status >/dev/null 2>&1 && break
    done
  fi
  xdg-open http://127.0.0.1:8786/
}

grub_theme_menu() {
  choice=$(zenity --list --title='PrismBoot GRUB Theme & Policy' \
    --text='Choose a GRUB theme preset or action (no reboot).' \
    --width=520 --height=390 --column=Action \
    'Preview GRUB status (read-only)' \
    'Install dual-glass theme (default 1080p/1440p)' \
    'Install dual-glass theme (4K)' \
    'Install dual-glass theme (compact)' \
    'Install dual-glass theme (high-contrast)' \
    'Set GRUB to wait indefinitely (-1)' \
    'Restore previous GRUB theme') || return 0
  case "$choice" in
    Preview*)
      out=$(python3 -B "$APP_DIR/prism_grub.py" status 2>&1)
      zenity --text-info --width=640 --height=420 --title='PrismBoot GRUB Status' <<< "$out"
      ;;
    Install*default*) preset=default ;;
    Install*4K*) preset=4k ;;
    Install*compact*) preset=compact ;;
    Install*high-contrast*) preset=high-contrast ;;
    Set*wait*)
      zenity --question --width=460 --text="Set GRUB to wait indefinitely until you choose an OS?" || return 0
      if msg=$(pkexec /usr/bin/python3 -B "$APP_DIR/prism_grub.py" set-timeout -1 2>&1); then
        zenity --info --no-markup --text="$msg"
      else
        zenity --error --no-markup --text="$msg"
      fi
      return 0
      ;;
    Restore*)
      zenity --question --width=460 --text="Restore your previous GRUB theme?" || return 0
      if msg=$(pkexec /usr/bin/python3 -B "$APP_DIR/prism_grub.py" restore-theme 2>&1); then
        zenity --info --no-markup --text="$msg"
      else
        zenity --error --no-markup --text="$msg"
      fi
      return 0
      ;;
    *) return 0 ;;
  esac
  zenity --question --width=460 --text="Install the dual-glass ($preset) GRUB theme with bundled fonts and 23 icons?" || return 0
  if msg=$(pkexec /usr/bin/python3 -B "$APP_DIR/prism_grub.py" install-theme --preset "$preset" 2>&1); then
    zenity --info --no-markup --text="$msg"
  else
    zenity --error --no-markup --text="$msg"
  fi
}

run_self_tests() {
  tmp_log=$(mktemp)
  (
    cd "$APP_DIR" || exit 1
    echo "=== PrismBoot Self-Tests ==="
    for f in tests/core_check.py tests/direct_check.py tests/health_check.py tests/lifecycle.py tests/live_check.py tests/grub_check.py tests/service_check.py; do
      [[ -f "$f" ]] || continue
      echo "--- $f ---"
      python3 -B "$f" || exit 1
    done
    if [[ -f tests/check.py ]] && command -v node >/dev/null 2>&1; then
      echo "--- tests/check.py ---"
      python3 -B tests/check.py || exit 1
      echo "--- node --check live.js ---"
      node --check live.js || exit 1
    fi
    if command -v grub-script-check >/dev/null 2>&1; then
      echo "--- grub-script-check ---"
      for g in help.grub maintenance.grub power.grub trial.grub; do
        [[ -f "$g" ]] || continue
        grub-script-check "$g" || exit 1
        echo "OK: $g"
      done
      [[ -f tests/maintenance.sh ]] && bash tests/maintenance.sh || exit 1
    fi
    if [[ -f tests/firmware_core_test.c && -f firmware/target/art.pak ]] && command -v gcc >/dev/null 2>&1; then
      echo "--- C firmware core test ---"
      tbin=$(mktemp)
      tstate=$(mktemp)
      python3 -c "import prism_core as pc; open('$tstate','wb').write(pc.encode_state(pc.BootState(flags=pc.FLAG_ACTIVE,os_kind=pc.OS_WINDOWS,attempts_left=3,generation=1,timeout_sec=-1,partuuid='12345678-1234-1234-1234-123456789abc',loader_path=r'\\EFI\\Microsoft\\Boot\\bootmgfw.efi')))"
      gcc -Wall -Wextra -Werror -O1 -I firmware tests/firmware_core_test.c -o "$tbin" && "$tbin" "$tstate" firmware/target/art.pak
      rc=$?
      rm -f "$tbin" "$tstate"
      exit $rc
    fi
    echo "All available checks passed."
  ) >"$tmp_log" 2>&1
  status=$?
  title="PrismBoot Tests — PASSED"
  [[ $status -ne 0 ]] && title="PrismBoot Tests — FAILED"
  zenity --text-info --width=700 --height=480 --title="$title" --filename="$tmp_log"
  rm -f "$tmp_log"
}

export_diagnostics() {
  desk=$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")
  out="$desk/prismboot-diagnostics.json"
  if curl -fsS --max-time 2 http://127.0.0.1:8786/diagnostics -o "$out" 2>/dev/null; then
    zenity --info --no-markup --text="Saved sanitized diagnostics to:\n$out"
  else
    python3 -B -c "import json, live, health; open('$out','w').write(json.dumps(health.sanitize_report(live.status()), indent=2))" 2>/dev/null \
      && zenity --info --no-markup --text="Saved sanitized diagnostics to:\n$out" \
      || zenity --error --no-markup --text="Could not generate diagnostics report."
  fi
}

if ! command -v zenity >/dev/null 2>&1; then
  echo "Zenity not installed. Opening live dashboard directly (Ctrl+C to stop)..."
  exec python3 -B "$APP_DIR/live.py"
fi

case "$(zenity --list --title=PrismBoot --text='PrismBoot · Open-Source Multi-Boot Manager' \
  --width=480 --height=470 --column=Action \
  'Live dashboard' \
  'Offline update simulator' \
  'GRUB theme & presets' \
  'Animated startup (UEFI direct trial)' \
  'Boot settings and updates' \
  'Restore standard GRUB' \
  'Run self-tests (safe, no boot writes)' \
  'Export diagnostics' \
  'Open PrismBoot folder')" in
  Live*) open_live ;;
  Offline*) xdg-open "$APP_DIR/index.html" ;;
  GRUB*) grub_theme_menu ;;
  Animated*) exec "$APP_DIR/direct.sh" ;;
  Boot*) exec "$APP_DIR/controls.sh" ;;
  Restore*)
    zenity --question --width=480 --text="Restore standard GRUB and remove PrismBoot overrides? Vendor files remain untouched." || exit 0
    if msg=$(pkexec /bin/bash "$APP_DIR/restore-standard-grub.sh" 2>&1); then
      zenity --info --no-markup --text="$msg"
    else
      zenity --error --no-markup --text="$msg"
    fi
    ;;
  Run*) run_self_tests ;;
  Export*) export_diagnostics ;;
  Open*) xdg-open "$APP_DIR" ;;
esac
