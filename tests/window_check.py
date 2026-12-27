"""Unit checks for browser-isolated PrismBoot window & launcher."""
from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

import prismboot_window as pw  # noqa: E402


def main() -> int:
    # 1. URL isolation allowlist
    assert pw._is_local_app_url("http://127.0.0.1:8786/app")
    assert pw._is_local_app_url("http://localhost:8786/status")
    assert pw._is_local_app_url("about:blank")
    assert not pw._is_local_app_url("https://scraper.co.in/pricing/")
    assert not pw._is_local_app_url("https://github.com/torislove/PrismBoot")
    assert not pw._is_local_app_url("file:///etc/passwd")
    assert not pw._is_local_app_url("javascript:alert(1)")
    assert not pw._is_local_app_url("http://127.0.0.1:9999/app")

    # 2. Launcher never writes into or deletes ~/.config/google-chrome
    launcher = (ROOT / "prismboot-launcher.sh").read_text(encoding="utf-8")
    code_lines = [ln for ln in launcher.splitlines() if ln.strip() and not ln.lstrip().startswith("#")]
    code = "\n".join(code_lines)
    assert "--user-data-dir=" in code
    assert "browser-profile" in code
    assert 'rm -f "$ISOLATED_PROFILE/SingletonLock"' in code
    assert ".config/google-chrome" not in code

    # 3. Controls & desktop file isolation
    controls = (ROOT / "controls.sh").read_text(encoding="utf-8")
    assert "xdg-open http://127.0.0.1:8786" not in controls
    assert "prismboot-launcher.sh" in controls

    install_sh = (ROOT / "install.sh").read_text(encoding="utf-8")
    assert "StartupWMClass=com.prismboot.app" in install_sh
    assert "prismboot_window.py" in install_sh

    # 4. --print-mode works cleanly in both native and forced fallback modes
    env_fallback = dict(os.environ, PRISMBOOT_FORCE_CHROME_FALLBACK="1")
    out = subprocess.run(
        ["bash", str(ROOT / "prismboot-launcher.sh"), "--print-mode"],
        env=env_fallback,
        check=True,
        capture_output=True,
        text=True,
    ).stdout.strip()
    assert out.startswith("isolated-chromium:") or out.startswith("url-only:"), out

    out_default = subprocess.run(
        ["bash", str(ROOT / "prismboot-launcher.sh"), "--print-mode"],
        check=True,
        capture_output=True,
        text=True,
    ).stdout.strip()
    assert out_default in {"native-webkit2"} or out_default.startswith(("isolated-chromium:", "url-only:")), out_default

    print(f"window_check: OK (default={out_default}, fallback={out})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
