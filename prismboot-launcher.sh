#!/bin/bash
# Universal PrismBoot desktop launcher — opens the gorgeous Liquid-Glass Home App!
set -u
APP_DIR="${PRISMBOOT_HOME:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}"
APP_URL="http://127.0.0.1:8786/app"

# Ensure the local PrismBoot server is running
if ! curl -fsS --max-time 1 http://127.0.0.1:8786/api/token >/dev/null 2>&1; then
  systemctl --user restart prismboot-live.service 2>/dev/null || \
    nohup python3 -B "$APP_DIR/live.py" >/dev/null 2>&1 &
  for _ in 1 2 3 4 5 6 7 8 9 10; do
    sleep 0.2
    curl -fsS --max-time 1 http://127.0.0.1:8786/api/token >/dev/null 2>&1 && break
  done
fi

# Open in a sleek native-feeling app window if a Chromium browser is available
for browser in google-chrome chromium chromium-browser brave-browser microsoft-edge; do
  if command -v "$browser" >/dev/null 2>&1; then
    exec "$browser" --app="$APP_URL" --window-size=1180,840 --class=PrismBoot >/dev/null 2>&1
  fi
done

# Fallback: open in default browser
exec xdg-open "$APP_URL"
