#!/bin/bash
# Universal PrismBoot desktop launcher — simple, plain-English options for everyone.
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
  choice=$(zenity --list --title='Make the boot menu pretty' \
    --text='Pick a look for your GRUB boot menu (no restart happens).' \
    --width=560 --height=400 --column=Choice \
    'See current status (safe, read-only)' \
    'Standard Glass (best for most laptops)' \
    '4K Big Screen Glass' \
    'Compact Glass (small screens)' \
    'High Contrast (bright yellow on black)' \
    'Always wait until I pick an OS' \
    'Go back to my old GRUB look') || return 0
  case "$choice" in
    See*)
      out=$(python3 -B "$APP_DIR/prism_grub.py" status 2>&1)
      zenity --text-info --width=640 --height=420 --title='Current GRUB Status' <<< "$out"
      return 0
      ;;
    Standard*) preset=default ;;
    4K*) preset=4k ;;
    Compact*) preset=compact ;;
    High*) preset=high-contrast ;;
    Always*)
      zenity --question --width=460 --text="Tell GRUB to wait forever until you choose Windows or Linux?" || return 0
      if msg=$(pkexec /usr/bin/python3 -B "$APP_DIR/prism_grub.py" set-timeout -1 2>&1); then
        zenity --info --no-markup --text="$msg"
      else
        zenity --error --no-markup --text="$msg"
      fi
      return 0
      ;;
    Go*)
      zenity --question --width=460 --text="Switch back to your previous GRUB look?" || return 0
      if msg=$(pkexec /usr/bin/python3 -B "$APP_DIR/prism_grub.py" restore-theme 2>&1); then
        zenity --info --no-markup --text="$msg"
      else
        zenity --error --no-markup --text="$msg"
      fi
      return 0
      ;;
    *) return 0 ;;
  esac
  zenity --question --width=480 --text="Install the $preset glass GRUB theme with 23 icons and crisp fonts? A backup is saved first." || return 0
  if msg=$(pkexec /usr/bin/python3 -B "$APP_DIR/prism_grub.py" install-theme --preset "$preset" 2>&1); then
    zenity --info --no-markup --text="$msg"
  else
    zenity --error --no-markup --text="$msg"
  fi
}

setup_reconnect() {
  choice=$(zenity --list --title='Wi-Fi & Bluetooth Auto-Fix' \
    --text='Retries saved Wi-Fi & trusted Bluetooth devices after you log in.' \
    --width=520 --height=260 --column=Choice \
    'Test now (safe dry-run)' \
    'Run reconnect once now' \
    'Turn ON automatically after login' \
    'Turn OFF auto-reconnect') || return 0
  case "$choice" in
    Test*)
      out=$(python3 -B "$APP_DIR/prism_reconnect.py" --dry-run 2>&1)
      zenity --info --no-markup --text="$out"
      ;;
    Run*)
      out=$(python3 -B "$APP_DIR/prism_reconnect.py" 2>&1)
      zenity --info --no-markup --text="$out"
      ;;
    Turn*ON*)
      mkdir -p "${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
      cp "$APP_DIR/systemd/prismboot-reconnect.service" "${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user/"
      systemctl --user daemon-reload && systemctl --user enable prismboot-reconnect.service
      zenity --info --text="Done! Wi-Fi & trusted Bluetooth will retry automatically after login."
      ;;
    Turn*OFF*)
      systemctl --user disable prismboot-reconnect.service 2>/dev/null || true
      zenity --info --text="Auto-reconnect turned off."
      ;;
  esac
}

run_self_tests() {
  tmp_log=$(mktemp)
  (
    cd "$APP_DIR" || exit 1
    echo "=== PrismBoot Safety Checks ==="
    for f in tests/core_check.py tests/direct_check.py tests/health_check.py tests/lifecycle.py tests/live_check.py tests/grub_check.py tests/service_check.py; do
      [[ -f "$f" ]] || continue
      echo "--- $f ---"
      python3 -B "$f" || exit 1
    done
    if [[ -f tests/check.py ]] && command -v node >/dev/null 2>&1; then
      python3 -B tests/check.py || exit 1
      node --check live.js || exit 1
    fi
    if command -v grub-script-check >/dev/null 2>&1; then
      for g in help.grub maintenance.grub power.grub trial.grub; do
        [[ -f "$g" ]] && grub-script-check "$g" || exit 1
      done
      [[ -f tests/maintenance.sh ]] && bash tests/maintenance.sh || exit 1
    fi
    if [[ -f tests/firmware_core_test.c && -f firmware/target/art.pak ]] && command -v gcc >/dev/null 2>&1; then
      tbin=$(mktemp); tstate=$(mktemp)
      python3 -c "import prism_core as pc; open('$tstate','wb').write(pc.encode_state(pc.BootState(flags=pc.FLAG_ACTIVE,os_kind=pc.OS_WINDOWS,attempts_left=3,generation=1,timeout_sec=-1,partuuid='12345678-1234-1234-1234-123456789abc',loader_path=r'\\EFI\\Microsoft\\Boot\\bootmgfw.efi')))"
      gcc -Wall -Wextra -Werror -O1 -I firmware tests/firmware_core_test.c -o "$tbin" && "$tbin" "$tstate" firmware/target/art.pak
      rc=$?; rm -f "$tbin" "$tstate"; exit $rc
    fi
    echo "ALL CHECKS PASSED!"
  ) >"$tmp_log" 2>&1
  status=$?
  title="PrismBoot Checks — PASSED"
  [[ $status -ne 0 ]] && title="PrismBoot Checks — FAILED"
  zenity --text-info --width=700 --height=480 --title="$title" --filename="$tmp_log"
  rm -f "$tmp_log"
}

export_diagnostics() {
  desk=$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")
  out="$desk/prismboot-diagnostics.json"
  if curl -fsS --max-time 2 http://127.0.0.1:8786/diagnostics -o "$out" 2>/dev/null; then
    zenity --info --no-markup --text="Saved clean health report to:\n$out"
  else
    python3 -B -c "import json, live, health; open('$out','w').write(json.dumps(health.sanitize_report(live.status()), indent=2))" 2>/dev/null \
      && zenity --info --no-markup --text="Saved clean health report to:\n$out" \
      || zenity --error --no-markup --text="Could not generate health report."
  fi
}

if ! command -v zenity >/dev/null 2>&1; then
  echo "Zenity not installed. Opening live dashboard directly (Ctrl+C to stop)..."
  exec python3 -B "$APP_DIR/live.py"
fi

case "$(zenity --list --title=PrismBoot \
  --text='PrismBoot · Developer: Kadiyala Manoj (scraper.co.in) · Free & Open Source' \
  --width=560 --height=510 --column=Action \
  '1. See my systems (Safe Dashboard)' \
  '2. Try the fake preview (Simulator)' \
  '3. Make the boot menu pretty (GRUB Theme)' \
  '4. Try the 3D Glass Boot Screen (UEFI)' \
  '5. Turn on Wi-Fi & Bluetooth auto-fix' \
  '6. Update helper & boot settings' \
  '7. Go back to normal boot (Undo all)' \
  '8. Run safety checks (No changes)' \
  '9. Save health report to Desktop' \
  '10. Made in India · Support (scraper.co.in)')" in
  1.*) open_live ;;
  2.*) xdg-open "$APP_DIR/index.html" ;;
  3.*) grub_theme_menu ;;
  4.*) exec "$APP_DIR/direct.sh" ;;
  5.*) setup_reconnect ;;
  6.*) exec "$APP_DIR/controls.sh" ;;
  7.*)
    zenity --question --width=480 --text="Go back to normal GRUB boot? Windows and Linux will NOT be deleted." || exit 0
    if msg=$(pkexec /bin/bash "$APP_DIR/restore-standard-grub.sh" 2>&1); then
      zenity --info --no-markup --text="$msg"
    else
      zenity --error --no-markup --text="$msg"
    fi
    ;;
  8.*) run_self_tests ;;
  9.*) export_diagnostics ;;
  10.*)
    xdg-open "https://scraper.co.in/pricing/" 2>/dev/null || true
    xdg-open "https://github.com/torislove/PrismBoot" 2>/dev/null || true
    ;;
esac
