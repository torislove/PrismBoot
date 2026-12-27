#!/bin/bash
# Universal PrismBoot desktop launcher — zero browser locking!
# Launch order:
#   1. Native GTK 3 + WebKit2 desktop window (prismboot_window.py) — ZERO browser touch.
#   2. Isolated Chromium-family profile (--user-data-dir under ~/.local/share/prismboot/browser-profile)
#      so your real Chrome/Brave/Edge profile & SingletonLock are NEVER touched.
#   3. Friendly dialog showing the local URL instead of hijacking your default browser.
set -u
APP_DIR="${PRISMBOOT_HOME:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
APP_URL="http://127.0.0.1:8786/app"
ISOLATED_PROFILE="$DATA_HOME/prismboot/browser-profile"
PRINT_MODE=0
[[ "${1:-}" == "--print-mode" ]] && PRINT_MODE=1

ensure_server() {
  if ! curl -fsS --max-time 1 http://127.0.0.1:8786/api/token >/dev/null 2>&1; then
    systemctl --user start prismboot-live.service 2>/dev/null || \
      nohup python3 -B "$APP_DIR/live.py" >/dev/null 2>&1 &
    for _ in 1 2 3 4 5 6 7 8 9 10; do
      sleep 0.2
      curl -fsS --max-time 1 http://127.0.0.1:8786/api/token >/dev/null 2>&1 && break
    done
  fi
}

clean_isolated_lock() {
  # Only ever cleans stale locks inside PrismBoot's OWN isolated profile directory.
  local lock="$ISOLATED_PROFILE/SingletonLock"
  if [[ -L "$lock" || -e "$lock" ]]; then
    local target pid
    target="$(readlink "$lock" 2>/dev/null || true)"
    pid="${target##*-}"
    if [[ "$pid" =~ ^[0-9]+$ ]] && kill -0 "$pid" 2>/dev/null; then
      return 0
    fi
    rm -f "$ISOLATED_PROFILE/SingletonLock" "$ISOLATED_PROFILE/SingletonCookie" "$ISOLATED_PROFILE/SingletonSocket" 2>/dev/null || true
  fi
}

# 1. Preferred: native GTK 3 + WebKit2 standalone desktop window (zero browser conflict)
if [[ "${PRISMBOOT_FORCE_CHROME_FALLBACK:-0}" != "1" ]] && [[ -f "$APP_DIR/prismboot_window.py" ]]; then
  if python3 -B "$APP_DIR/prismboot_window.py" --check >/dev/null 2>&1; then
    if (( PRINT_MODE )); then
      echo "native-webkit2"
      exit 0
    fi
    ensure_server
    export PRISMBOOT_HOME="$APP_DIR"
    export PRISMBOOT_APP_URL="$APP_URL"
    exec python3 -B "$APP_DIR/prismboot_window.py"
  fi
fi

# 2. Fallback: isolated Chromium-family profile (NEVER touches ~/.config/google-chrome)
for browser in google-chrome chromium chromium-browser brave-browser microsoft-edge; do
  if command -v "$browser" >/dev/null 2>&1; then
    if (( PRINT_MODE )); then
      echo "isolated-chromium:$browser:$ISOLATED_PROFILE"
      exit 0
    fi
    ensure_server
    mkdir -p "$ISOLATED_PROFILE"
    chmod 700 "$ISOLATED_PROFILE" 2>/dev/null || true
    clean_isolated_lock
    exec "$browser" \
      --user-data-dir="$ISOLATED_PROFILE" \
      --app="$APP_URL" \
      --window-size=1180,840 \
      --class=com.prismboot.app \
      --no-first-run \
      --no-default-browser-check \
      --disable-extensions \
      --disable-sync \
      --new-window >/dev/null 2>&1
  fi
done

# 3. Last resort: tell user the URL cleanly without hijacking their browser
if (( PRINT_MODE )); then
  echo "url-only:$APP_URL"
  exit 0
fi
ensure_server
msg="PrismBoot background service is running safely.\nOpen this address in any browser:\n\n$APP_URL"
if command -v zenity >/dev/null 2>&1; then
  zenity --info --title="PrismBoot" --width=420 --text="$msg" >/dev/null 2>&1 || true
else
  printf '%b\n' "$msg"
fi
