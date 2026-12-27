#!/usr/bin/env python3
"""PrismCapsule — zero-secret cross-OS workspace continuity bridge.

Transfers ONLY safe, non-secret session metadata between Windows and Linux:
- Clean URLs (user/password & sensitive query params automatically stripped!)
- Project folder labels/paths
- Optional short scratchpad note (rejects tokens/passwords/private keys!)
- Last active OS & companion install markers

Never reads or copies browser cookies, OS keyrings, DPAPI secrets, or Wi-Fi keys.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Dict, List, Optional, Tuple
from urllib.parse import parse_qsl, urlencode, urlsplit, urlunsplit

CAPSULE_VERSION = 1
MAX_CAPSULE_BYTES = 65536
DEFAULT_CAPSULE_PATH = Path("/boot/efi/EFI/PrismBoot/capsule.json")
LOCAL_FALLBACK_PATH = Path.home() / ".local/share/prismboot/capsule.json"

SENSITIVE_QUERY_KEYS = {
    "token", "access_token", "refresh_token", "id_token", "auth", "code",
    "key", "api_key", "apikey", "secret", "password", "passwd", "pwd",
    "session", "sessionid", "sid", "cookie", "sig", "signature", "jwt",
}
SECRET_CONTENT_RE = re.compile(
    r"(-----BEGIN [A-Z ]*PRIVATE KEY-----|"
    r"\b(?:ghp|gho|github_pat|sk-|xox[baprs]-|AKIA)[A-Za-z0-9_-]{12,}|"
    r"\beyJ[A-Za-z0-9_-]{10,}\.[A-Za-z0-9_-]{10,}\.[A-Za-z0-9_-]{10,}|"
    r"(?i:(?:password|passwd|api[_-]?key|access[_-]?token|secret)\s*[:=]\s*\S+))",
)


def sanitize_url(raw: str) -> Optional[str]:
    """Keep only http/https URLs; strip userinfo and sensitive query params."""
    url = raw.strip()
    if not url or len(url) > 512:
        return None
    parts = urlsplit(url)
    if parts.scheme not in ("http", "https") or not parts.hostname:
        return None
    # Drop username/password in URL authority
    netloc = parts.hostname
    if parts.port:
        netloc = f"{netloc}:{parts.port}"
    # Strip sensitive query parameters
    safe_qs = [
        (k, v)
        for k, v in parse_qsl(parts.query, keep_blank_values=False)
        if k.lower() not in SENSITIVE_QUERY_KEYS and not SECRET_CONTENT_RE.search(v)
    ]
    cleaned = urlunsplit((parts.scheme, netloc, parts.path, urlencode(safe_qs), ""))
    if SECRET_CONTENT_RE.search(cleaned):
        return None
    return cleaned


def validate_note(note: str) -> str:
    """Reject any note that looks like a password, token, JWT, or private key."""
    text = note.strip()
    if len(text) > 2000:
        raise ValueError("Note exceeds 2000 character safety limit.")
    if SECRET_CONTENT_RE.search(text):
        raise ValueError("Refused: note appears to contain a password, token, API key, or private key.")
    return text


def detect_os_name() -> str:
    if sys.platform == "win32":
        return "Windows"
    osr = Path("/etc/os-release")
    try:
        for line in osr.read_text(encoding="utf-8").splitlines():
            if line.startswith("PRETTY_NAME="):
                return line.split("=", 1)[1].strip().strip('"')[:64]
    except OSError:
        pass
    return "Linux"


def session_doctor() -> Dict[str, object]:
    """Diagnose common non-credential reasons dual-boot apps sign out."""
    issues: List[str] = []
    tips: List[str] = []
    rtc = "Unknown"
    if sys.platform != "win32":
        try:
            out = subprocess.run(
                ["timedatectl", "show", "-p", "LocalRTC", "--value"],
                capture_output=True, text=True, timeout=3, env=dict(os.environ, LC_ALL="C"),
            ).stdout.strip()
            if out == "no":
                rtc = "UTC"
            elif out == "yes":
                rtc = "Local"
                issues.append("Hardware clock uses Local time (can invalidate OAuth/JWT logins after switching OSes).")
                tips.append("Click 'Fix Clock (UTC)' so Windows and Linux share the exact same clock.")
        except (OSError, subprocess.TimeoutExpired):
            pass
        try:
            ntp = subprocess.run(
                ["timedatectl", "show", "-p", "NTPSynchronized", "--value"],
                capture_output=True, text=True, timeout=3, env=dict(os.environ, LC_ALL="C"),
            ).stdout.strip()
            if ntp == "no":
                issues.append("Network clock is not synced yet.")
                tips.append("Connect to Wi-Fi and wait a few seconds for NTP time sync.")
        except (OSError, subprocess.TimeoutExpired):
            pass
        # Check for automatic login (can leave GNOME Keyring locked and sign apps out after reboot)
        for dm_cfg in (Path("/etc/gdm3/custom.conf"), Path("/etc/lightdm/lightdm.conf")):
            try:
                if dm_cfg.is_file():
                    txt = dm_cfg.read_text(encoding="utf-8", errors="ignore").lower()
                    if "automaticloginenable=true" in txt.replace(" ", ""):
                        issues.append("Automatic desktop login is enabled (may leave keyring locked and force app sign-outs).")
                        tips.append("Disable automatic login in OS Settings -> Users so your keyring unlocks cleanly at sign-in.")
                        break
            except OSError:
                pass
    return {
        "rtc_mode": rtc,
        "healthy": len(issues) == 0,
        "issues": issues,
        "tips": tips + (["Ensure Windows also has UTC clock enabled ('Fix Clock (UTC)' in the Windows app) so shutdown never shifts the clock."] if rtc == "UTC" else []),
        "privacy_note": "PrismCapsule never reads passwords, cookies, Wi-Fi keys, or BitLocker/LUKS keys.",
    }


def load_capsule(path: Optional[Path] = None) -> Tuple[Dict[str, object], str]:
    targets = [path] if path else [DEFAULT_CAPSULE_PATH, LOCAL_FALLBACK_PATH]
    for p in targets:
        if p and p.is_file():
            try:
                raw = p.read_bytes()
                if len(raw) > MAX_CAPSULE_BYTES:
                    continue
                data = json.loads(raw.decode("utf-8"))
                if isinstance(data, dict) and data.get("version") == CAPSULE_VERSION:
                    return data, str(p)
            except (OSError, ValueError, UnicodeDecodeError):
                continue
    return {
        "version": CAPSULE_VERSION,
        "last_os": "",
        "updated_at": 0,
        "urls": [],
        "projects": [],
        "note": "",
        "companions": {"linux": False, "windows": False},
    }, "none"


def build_capsule(
    urls: Optional[List[str]] = None,
    projects: Optional[List[str]] = None,
    note: Optional[str] = None,
    existing: Optional[Dict[str, object]] = None,
    last_os: Optional[str] = None,
) -> Dict[str, object]:
    base = dict(existing or {})
    companions = dict(base.get("companions") or {"linux": False, "windows": False})
    if sys.platform == "win32":
        companions["windows"] = True
    else:
        companions["linux"] = True

    clean_urls: List[str] = []
    if urls is not None:
        for u in urls[:30]:
            su = sanitize_url(u)
            if su and su not in clean_urls:
                clean_urls.append(su)
    else:
        clean_urls = [u for u in (base.get("urls") or []) if isinstance(u, str) and sanitize_url(u)][:30]

    clean_projects: List[str] = []
    if projects is not None:
        for p in projects[:15]:
            s = str(p).strip()[:200]
            if s and not SECRET_CONTENT_RE.search(s) and s not in clean_projects:
                clean_projects.append(s)
    else:
        clean_projects = [str(p)[:200] for p in (base.get("projects") or []) if isinstance(p, str)][:15]

    safe_note = validate_note(note) if note is not None else str(base.get("note", ""))[:2000]
    if safe_note and SECRET_CONTENT_RE.search(safe_note):
        raise ValueError("Existing note rejected by secret scanner.")

    capsule = {
        "version": CAPSULE_VERSION,
        "last_os": (last_os or detect_os_name())[:64],
        "updated_at": int(time.time()),
        "urls": clean_urls,
        "projects": clean_projects,
        "note": safe_note,
        "companions": companions,
    }
    encoded = json.dumps(capsule, indent=2).encode("utf-8")
    if len(encoded) > MAX_CAPSULE_BYTES:
        raise ValueError("Capsule exceeds 64 KB limit.")
    return capsule


def save_capsule(capsule: Dict[str, object], path: Optional[Path] = None) -> Path:
    encoded = json.dumps(capsule, indent=2).encode("utf-8")
    if len(encoded) > MAX_CAPSULE_BYTES:
        raise ValueError("Capsule exceeds 64 KB limit.")
    target = path or (DEFAULT_CAPSULE_PATH if DEFAULT_CAPSULE_PATH.parent.exists() and os.access(DEFAULT_CAPSULE_PATH.parent, os.W_OK) else LOCAL_FALLBACK_PATH)
    target.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp_name = tempfile.mkstemp(dir=target.parent, prefix=".capsule.")
    try:
        os.write(fd, encoded)
        os.fsync(fd)
    finally:
        os.close(fd)
    Path(tmp_name).replace(target)
    return target


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="PrismCapsule zero-secret cross-OS workspace bridge")
    parser.add_argument("--path", type=Path, default=None)
    sub = parser.add_subparsers(dest="cmd", required=True)
    sub.add_parser("status", help="Show current capsule and source")
    sub.add_parser("doctor", help="Run Session Persistence Doctor")
    p_save = sub.add_parser("save", help="Save safe workspace snapshot")
    p_save.add_argument("--url", action="append", default=[])
    p_save.add_argument("--project", action="append", default=[])
    p_save.add_argument("--note", default=None)
    sub.add_parser("clear", help="Clear saved workspace capsule")
    args = parser.parse_args(argv)

    try:
        if args.cmd == "status":
            cap, src = load_capsule(args.path)
            print(json.dumps({"source": src, "capsule": cap}, indent=2))
        elif args.cmd == "doctor":
            print(json.dumps(session_doctor(), indent=2))
        elif args.cmd == "save":
            cur, _ = load_capsule(args.path)
            cap = build_capsule(
                urls=args.url if args.url else None,
                projects=args.project if args.project else None,
                note=args.note,
                existing=cur,
            )
            dest = save_capsule(cap, args.path)
            print(json.dumps({"ok": True, "saved_to": str(dest), "capsule": cap}, indent=2))
        elif args.cmd == "clear":
            cap = build_capsule(urls=[], projects=[], note="", existing={})
            dest = save_capsule(cap, args.path)
            print(json.dumps({"ok": True, "cleared": str(dest)}, indent=2))
        return 0
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
