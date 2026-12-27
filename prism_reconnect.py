#!/usr/bin/env python3
"""Optional post-login Wi-Fi and trusted Bluetooth reconnect helper for PrismBoot.

Runs cleanly as an ordinary user after sign-in (never blocks login forever,
respects airplane mode, and only retries already-paired trusted devices).
"""
from __future__ import annotations

import argparse
import os
import subprocess
import time
from typing import List, Optional


def _run(*cmd: str, timeout: int = 8) -> subprocess.CompletedProcess:
    return subprocess.run(
        cmd,
        timeout=timeout,
        capture_output=True,
        text=True,
        env=dict(os.environ, LC_ALL="C"),
    )


def reconnect_wifi(dry_run: bool = False) -> str:
    try:
        radio = _run("nmcli", "radio", "wifi").stdout.strip().lower()
    except (OSError, subprocess.TimeoutExpired):
        return "Wi-Fi: nmcli unavailable"
    if radio != "enabled":
        return f"Wi-Fi: skipped (radio {radio or 'unknown'})"
    state = _run("nmcli", "-t", "-f", "TYPE,STATE", "device").stdout
    if "wifi:connected" in state:
        return "Wi-Fi: already connected"
    if dry_run:
        return "Wi-Fi: [dry-run] would request auto-connect on saved profiles"
    try:
        _run("nmcli", "networking", "on", timeout=5)
        res = _run("nmcli", "device", "wifi", "rescan", timeout=10)
        _ = res
        return "Wi-Fi: requested reconnect"
    except (OSError, subprocess.TimeoutExpired):
        return "Wi-Fi: reconnect attempt timed out"


def reconnect_bluetooth(max_devices: int = 2, dry_run: bool = False) -> str:
    try:
        show = _run("bluetoothctl", "show").stdout
    except (OSError, subprocess.TimeoutExpired):
        return "Bluetooth: bluetoothctl unavailable"
    if "Powered: yes" not in show:
        return "Bluetooth: skipped (adapter off)"
    paired = _run("bluetoothctl", "devices", "Paired").stdout.splitlines()
    connected = _run("bluetoothctl", "devices", "Connected").stdout
    attempted: List[str] = []
    for line in paired:
        parts = line.split(maxsplit=2)
        if len(parts) < 3 or parts[0] != "Device":
            continue
        mac, name = parts[1], parts[2]
        if mac in connected:
            continue
        info = _run("bluetoothctl", "info", mac).stdout
        if "Trusted: yes" not in info or "Blocked: yes" in info:
            continue
        if dry_run:
            attempted.append(f"{name} (dry-run)")
        else:
            try:
                _run("bluetoothctl", "connect", mac, timeout=6)
                attempted.append(name)
            except subprocess.TimeoutExpired:
                attempted.append(f"{name} (timeout)")
        if len(attempted) >= max_devices:
            break
    if not attempted:
        return "Bluetooth: no disconnected trusted devices"
    return "Bluetooth: retried " + ", ".join(attempted)


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="PrismBoot post-login Wi-Fi & Bluetooth helper")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--delay", type=int, default=0, help="Seconds to wait before first retry")
    args = parser.parse_args(argv)
    if args.delay > 0 and not args.dry_run:
        time.sleep(min(30, args.delay))
    print(reconnect_wifi(dry_run=args.dry_run))
    print(reconnect_bluetooth(dry_run=args.dry_run))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
