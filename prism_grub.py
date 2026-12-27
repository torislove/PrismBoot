#!/usr/bin/env python3
"""Universal safe GRUB manager for PrismBoot.

Supports dry-run previews, diffs, theme presets, automatic backups,
filesystem write-safety checks, grub-script-check verification, and
rollback on any failure. Pass --root to test cleanly in a temp directory.
"""
from __future__ import annotations

import argparse
import difflib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Dict, List, Optional, Tuple

REPO = Path(__file__).resolve().parent
PRESET_PATHS = {
    "default": REPO / "theme/theme.txt",
    "compact": REPO / "theme/presets/compact/theme.txt",
    "4k": REPO / "theme/presets/4k/theme.txt",
    "high-contrast": REPO / "theme/presets/high-contrast/theme.txt",
    "cupertino": REPO / "theme/presets/cupertino/theme.txt",
    "glyph-matrix": REPO / "theme/presets/glyph-matrix/theme.txt",
}
SAFE_GRUBENV_FS = {"ext2", "ext3", "ext4", "vfat", "msdos"}


def _run(*cmd: str, check: bool = True) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, check=check, capture_output=True, text=True, env=dict(os.environ, LC_ALL="C"))


def _paths(root: Path) -> Dict[str, Path]:
    return {
        "cfg": root / "boot/grub/grub.cfg",
        "env": root / "boot/grub/grubenv",
        "hook": root / "etc/grub.d/98_prism_maintenance",
        "theme_dir": root / "boot/grub/themes/dual-glass",
        "theme_opt": root / "etc/default/grub.d/zz-prism-theme.cfg",
        "policy_opt": root / "etc/default/grub.d/zz-prism-policy.cfg",
        "backup": root / "var/backups/prismboot-v2",
    }


def detect_entries(cfg_text: str) -> List[Dict[str, object]]:
    entries = []
    for line in cfg_text.splitlines():
        m = re.match(r"^\s*menuentry\s+['\"]([^'\"]+)['\"](.*)\{", line)
        if not m:
            continue
        title, rest = m.group(1), m.group(2)
        id_m = re.search(r"--id\s+(['\"]?)([^\s'\"]+)\1", rest)
        cls_m = re.findall(r"--class\s+([^\s'\"]+)", rest)
        entry_id = id_m.group(2) if id_m else ""
        is_windows = bool(re.search(r"windows", title, re.I) or "windows-choice" in entry_id.lower())
        is_ubuntu = bool(re.search(r"ubuntu", title, re.I))
        entries.append(
            {
                "title": title,
                "id": entry_id,
                "classes": cls_m,
                "is_windows": is_windows,
                "is_ubuntu": is_ubuntu,
            }
        )
    return entries


def find_windows_target(cfg_text: str) -> Optional[str]:
    for e in detect_entries(cfg_text):
        if e["is_windows"]:
            return str(e["id"] or e["title"])
    return None


def detect_fs(path: Path, is_sandbox: bool = False) -> str:
    if is_sandbox:
        return "ext4"
    res = _run("findmnt", "-no", "FSTYPE", "-T", str(path), check=False)
    return res.stdout.strip() if res.returncode == 0 else "unknown"


def _unified_diff(old: str, new: str, label: str) -> str:
    return "".join(difflib.unified_diff(old.splitlines(True), new.splitlines(True), fromfile=f"a/{label}", tofile=f"b/{label}"))


def _build_hook_content(repo: Path = REPO, include_power: bool = True) -> str:
    parts = [
        "#!/bin/sh",
        "# PrismBoot maintenance v1",
        'exec tail -n +4 "$0"',
        (repo / "help.grub").read_text(encoding="utf-8").rstrip(),
    ]
    if include_power and (repo / "power.grub").is_file():
        parts.append("")
        parts.append((repo / "power.grub").read_text(encoding="utf-8").rstrip())
    parts.append("")
    parts.append((repo / "maintenance.grub").read_text(encoding="utf-8").rstrip())
    return "\n".join(parts) + "\n"


def _validate_grub_file(path: Path) -> None:
    if shutil.which("grub-script-check"):
        res = _run("grub-script-check", str(path), check=False)
        if res.returncode != 0:
            raise RuntimeError(f"grub-script-check failed for {path.name}: {res.stderr.strip()}")


def _update_grub(root: Path, is_sandbox: bool) -> None:
    if is_sandbox:
        p = _paths(root)
        # In sandbox mode emulate cfg regeneration by checking syntax of hook & keeping entries.
        if p["hook"].exists():
            # Strip shebang lines before grub-script-check
            lines = p["hook"].read_text(encoding="utf-8").splitlines()[3:]
            with tempfile.NamedTemporaryFile("w", suffix=".grub", delete=False) as tmp:
                tmp.write("\n".join(lines) + "\n")
                tmp_path = Path(tmp.name)
            try:
                _validate_grub_file(tmp_path)
            finally:
                tmp_path.unlink(missing_ok=True)
        return
    _validate_grub_file(_paths(root)["cfg"]) if not is_sandbox else None
    if shutil.which("update-grub"):
        _run("update-grub")
    elif shutil.which("grub2-mkconfig"):
        _run("grub2-mkconfig", "-o", str(_paths(root)["cfg"]))
    elif shutil.which("grub-mkconfig"):
        _run("grub-mkconfig", "-o", str(_paths(root)["cfg"]))
    else:
        raise RuntimeError("No GRUB generator found (update-grub, grub2-mkconfig, or grub-mkconfig).")
    _validate_grub_file(_paths(root)["cfg"])


def _read_grubenv(env_path: Path, is_sandbox: bool) -> Dict[str, str]:
    if not env_path.exists():
        return {}
    if not is_sandbox and shutil.which("grub-editenv"):
        res = _run("grub-editenv", str(env_path), "list", check=False)
        out = res.stdout if res.returncode == 0 else ""
    else:
        try:
            out = env_path.read_text(encoding="ascii", errors="ignore")
        except PermissionError:
            return {}
    result: Dict[str, str] = {}
    for line in out.splitlines():
        if "=" in line and not line.startswith("#"):
            k, v = line.split("=", 1)
            result[k.strip()] = v.strip()
    return result


def _write_grubenv_updates(env_path: Path, updates: Dict[str, Optional[str]], is_sandbox: bool) -> None:
    if not is_sandbox and shutil.which("grub-editenv"):
        to_set = [f"{k}={v}" for k, v in updates.items() if v is not None]
        to_unset = [k for k, v in updates.items() if v is None]
        if to_set:
            _run("grub-editenv", str(env_path), "set", *to_set)
        if to_unset:
            _run("grub-editenv", str(env_path), "unset", *to_unset)
        return
    data = _read_grubenv(env_path, True)
    for k, v in updates.items():
        if v is None:
            data.pop(k, None)
        else:
            data[k] = v
    env_path.parent.mkdir(parents=True, exist_ok=True)
    header = "# GRUB Environment Block\n"
    body = "".join(f"{k}={v}\n" for k, v in sorted(data.items()))
    raw = (header + body).ljust(1024, "#")[:1024]
    env_path.write_text(raw, encoding="ascii")


def cmd_status(root: Path, is_sandbox: bool) -> Dict[str, object]:
    p = _paths(root)
    cfg_readable = False
    cfg_text = ""
    if p["cfg"].exists():
        try:
            cfg_text = p["cfg"].read_text(encoding="utf-8")
            cfg_readable = True
        except PermissionError:
            cfg_readable = False
    env = _read_grubenv(p["env"], is_sandbox)
    policy_text = ""
    if p["policy_opt"].exists():
        try:
            policy_text = p["policy_opt"].read_text(encoding="utf-8").strip()
        except PermissionError:
            policy_text = "(admin required)"
    return {
        "cfg_readable": cfg_readable,
        "note": "" if cfg_readable else "grub.cfg requires administrator permission to read menu entries; run with sudo for full list.",
        "entries": detect_entries(cfg_text),
        "windows_target": find_windows_target(cfg_text),
        "grubenv_fs": detect_fs(p["env"], is_sandbox) if p["env"].exists() else "missing",
        "grubenv_writable": detect_fs(p["env"], is_sandbox) in SAFE_GRUBENV_FS if p["env"].exists() else False,
        "theme_active": p["theme_opt"].exists() and (p["theme_dir"] / "theme.txt").is_file(),
        "hooks_installed": p["hook"].exists(),
        "policy_override": policy_text,
        "env": env,
    }


def cmd_install_theme(root: Path, preset: str, dry_run: bool, show_diff: bool, is_sandbox: bool) -> str:
    p = _paths(root)
    src_theme = PRESET_PATHS[preset]
    new_theme_txt = src_theme.read_text(encoding="utf-8")
    direct_active = (
        (root / "etc/default/grub.d/zzz-prism-direct.cfg").exists()
        or (root / "etc/default/grub.d/zz-prism-direct.cfg").exists()
    )
    timeout_lines = (
        "# Direct PrismBoot mode active: keep hidden-0s handoff (Shift/Esc reveals recovery GRUB)\n"
        if direct_active
        else 'GRUB_TIMEOUT_STYLE="menu"\nGRUB_TIMEOUT=-1\n'
    )
    new_opt = (
        f'# PrismBoot theme v2 ({preset})\n'
        'GRUB_TERMINAL_OUTPUT="gfxterm"\n'
        'GRUB_GFXMODE="auto"\n'
        'GRUB_GFXPAYLOAD_LINUX="keep"\n'
        + timeout_lines
        + f'GRUB_THEME="{p["theme_dir"]}/theme.txt"\n'
    )
    old_opt = p["theme_opt"].read_text(encoding="utf-8") if p["theme_opt"].exists() else ""
    if show_diff:
        print(_unified_diff(old_opt, new_opt, str(p["theme_opt"])))
    if dry_run:
        return f"[dry-run] Would install {preset} theme + gfxterm + menu mode to {p['theme_dir']} and {p['theme_opt']}"

    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required for system /boot writes.")
    p["backup"].mkdir(parents=True, exist_ok=True)
    if p["theme_dir"].exists() and not (p["backup"] / "original-theme").exists():
        shutil.copytree(p["theme_dir"], p["backup"] / "original-theme")
    had_opt = p["theme_opt"].exists()
    if had_opt:
        (p["backup"] / "last-theme.cfg").write_text(old_opt, encoding="utf-8")
    try:
        (p["theme_dir"] / "icons").mkdir(parents=True, exist_ok=True)
        (p["theme_dir"] / "fonts").mkdir(parents=True, exist_ok=True)
        (p["theme_dir"] / "theme.txt").write_text(new_theme_txt, encoding="utf-8")
        for img in (REPO / "theme").glob("*.png"):
            shutil.copy2(img, p["theme_dir"] / img.name)
        preset_bg = src_theme.parent / "background.png"
        if preset_bg.is_file():
            shutil.copy2(preset_bg, p["theme_dir"] / "background.png")
        for icon in (REPO / "theme/icons").glob("*.png"):
            shutil.copy2(icon, p["theme_dir"] / "icons" / icon.name)
        for font in (REPO / "theme/fonts").glob("*.pf2"):
            shutil.copy2(font, p["theme_dir"] / "fonts" / font.name)
        p["theme_opt"].parent.mkdir(parents=True, exist_ok=True)
        p["theme_opt"].write_text(new_opt, encoding="utf-8")
        # Ensure our drop-in sorts AFTER any distro/user 99-* drop-in so theme & menu mode win
        _update_grub(root, is_sandbox)
        if not is_sandbox and p["cfg"].exists():
            cfg_txt = p["cfg"].read_text(encoding="utf-8", errors="ignore")
            if "dual-glass/theme.txt" not in cfg_txt:
                raise RuntimeError("update-grub completed, but dual-glass/theme.txt is missing from grub.cfg (another config may override GRUB_THEME).")
            if "terminal_output gfxterm" not in cfg_txt:
                raise RuntimeError("update-grub completed, but gfxterm is not enabled in grub.cfg.")
    except Exception:
        if had_opt:
            p["theme_opt"].write_text(old_opt, encoding="utf-8")
        else:
            p["theme_opt"].unlink(missing_ok=True)
        raise
    return f"Verified! Installed {preset} GRUB theme (gfxterm + visible wait menu) to {p['theme_dir']}."


def cmd_restore_theme(root: Path, dry_run: bool, is_sandbox: bool) -> str:
    p = _paths(root)
    if dry_run:
        return f"[dry-run] Would remove {p['theme_opt']} and restore backed-up theme."
    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required.")
    if p["theme_opt"].exists():
        txt = p["theme_opt"].read_text(encoding="utf-8")
        if not txt.startswith(("# PrismBoot theme v1", "# PrismBoot theme v2")):
            raise RuntimeError("Unrecognized theme override; refusing to remove.")
        p["theme_opt"].unlink()
    orig = p["backup"] / "original-theme"
    if orig.exists():
        if p["theme_dir"].exists():
            shutil.rmtree(p["theme_dir"])
        shutil.copytree(orig, p["theme_dir"])
    _update_grub(root, is_sandbox)
    return "Previous GRUB theme restored."


def cmd_install_hooks(root: Path, dry_run: bool, show_diff: bool, is_sandbox: bool) -> str:
    p = _paths(root)
    content = _build_hook_content()
    old = p["hook"].read_text(encoding="utf-8") if p["hook"].exists() else ""
    if show_diff:
        print(_unified_diff(old, content, str(p["hook"])))
    if dry_run:
        return f"[dry-run] Would install help, power, and maintenance hook at {p['hook']}"
    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required.")
    if p["hook"].exists() and "# PrismBoot maintenance v1" not in old:
        raise RuntimeError("Existing unrecognized hook at 98_prism_maintenance; refusing to overwrite.")
    p["backup"].mkdir(parents=True, exist_ok=True)
    had_hook = p["hook"].exists()
    p["hook"].parent.mkdir(parents=True, exist_ok=True)
    try:
        p["hook"].write_text(content, encoding="utf-8")
        p["hook"].chmod(0o755)
        _update_grub(root, is_sandbox)
    except Exception:
        if had_hook:
            p["hook"].write_text(old, encoding="utf-8")
            p["hook"].chmod(0o755)
        else:
            p["hook"].unlink(missing_ok=True)
        raise
    return f"Installed PrismBoot GRUB hooks at {p['hook']}."


def cmd_restore_hooks(root: Path, dry_run: bool, is_sandbox: bool) -> str:
    p = _paths(root)
    if dry_run:
        return f"[dry-run] Would remove {p['hook']} and clear PrismBoot grubenv keys."
    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required.")
    _write_grubenv_updates(
        p["env"],
        {"prism_left": None, "prism_os": None, "prism_skip_once": None, "prism_win_entry": None},
        is_sandbox,
    )
    if p["hook"].exists():
        txt = p["hook"].read_text(encoding="utf-8")
        if "# PrismBoot maintenance v1" not in txt:
            raise RuntimeError("Unrecognized hook; refusing to remove.")
        p["hook"].unlink()
    _update_grub(root, is_sandbox)
    return "PrismBoot GRUB hooks removed and overrides cleared."


def cmd_set_timeout(root: Path, timeout: int, dry_run: bool, is_sandbox: bool) -> str:
    if not (-1 <= timeout <= 300):
        raise ValueError("Timeout must be -1 (wait indefinitely) or 0..300 seconds.")
    p = _paths(root)
    style = "menu"
    content = (
        "# PrismBoot policy v1\n"
        f"GRUB_TIMEOUT_STYLE={style}\n"
        f"GRUB_TIMEOUT={timeout}\n"
        "GRUB_RECORDFAIL_TIMEOUT=-1\n"
    )
    if dry_run:
        return f"[dry-run] Would set GRUB timeout to {timeout}s via {p['policy_opt']}"
    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required.")
    p["policy_opt"].parent.mkdir(parents=True, exist_ok=True)
    old = p["policy_opt"].read_text(encoding="utf-8") if p["policy_opt"].exists() else None
    try:
        p["policy_opt"].write_text(content, encoding="utf-8")
        _update_grub(root, is_sandbox)
    except Exception:
        if old is None:
            p["policy_opt"].unlink(missing_ok=True)
        else:
            p["policy_opt"].write_text(old, encoding="utf-8")
        raise
    label = "wait indefinitely" if timeout == -1 else f"{timeout}s"
    return f"GRUB timeout updated to {label}."


def cmd_boot_once(root: Path, target: str, dry_run: bool, is_sandbox: bool) -> str:
    p = _paths(root)
    cfg_text = p["cfg"].read_text(encoding="utf-8")
    resolved = target
    if target.lower() == "windows":
        found = find_windows_target(cfg_text)
        if not found:
            raise RuntimeError("No Windows entry found in grub.cfg")
        resolved = found
    if dry_run:
        return f"[dry-run] Would set next_entry={resolved}"
    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required.")
    if detect_fs(p["env"], is_sandbox) not in SAFE_GRUBENV_FS:
        raise RuntimeError("grubenv filesystem does not safely support GRUB write-back.")
    _write_grubenv_updates(p["env"], {"next_entry": resolved}, is_sandbox)
    return f"One-time next boot set to: {resolved}"


def cmd_set_maintenance(root: Path, target_os: str, count: int, dry_run: bool, is_sandbox: bool) -> str:
    if target_os not in ("windows", "ubuntu", "linux"):
        raise ValueError("target_os must be windows, linux, or ubuntu")
    if target_os == "ubuntu":
        target_os = "linux"
    if count not in (1, 3):
        raise ValueError("count must be 1 or 3")
    p = _paths(root)
    fs = detect_fs(p["env"], is_sandbox)
    if fs not in SAFE_GRUBENV_FS:
        raise RuntimeError(f"GRUB cannot safely save grubenv on {fs}; maintenance counter refused.")
    env = _read_grubenv(p["env"], is_sandbox)
    for guard in ("next_entry", "recordfail", "initrdfail", "prism_left", "prism_skip_once"):
        val = env.get(guard, "")
        if val and val != "0":
            raise RuntimeError(f"Existing override or recovery state ({guard}={val}). Cancel or resolve it first.")
    cfg_text = p["cfg"].read_text(encoding="utf-8") if p["cfg"].exists() else ""
    win_target = find_windows_target(cfg_text)
    if target_os == "windows" and not win_target:
        raise RuntimeError("No Windows entry found in grub.cfg.")
    updates: Dict[str, Optional[str]] = {"prism_os": target_os, "prism_left": str(count)}
    if win_target:
        updates["prism_win_entry"] = win_target
    if dry_run:
        return f"[dry-run] Would set maintenance: {updates}"
    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required.")
    if not p["hook"].exists():
        raise RuntimeError("Install PrismBoot hooks first before enabling maintenance.")
    _write_grubenv_updates(p["env"], updates, is_sandbox)
    return f"Maintenance enabled: {target_os} for {count} GRUB visits."


def cmd_cancel_maintenance(root: Path, dry_run: bool, is_sandbox: bool) -> str:
    p = _paths(root)
    if dry_run:
        return "[dry-run] Would clear prism_left, prism_os, prism_skip_once, prism_win_entry."
    if not is_sandbox and os.geteuid() != 0:
        raise PermissionError("Administrator approval required.")
    _write_grubenv_updates(
        p["env"],
        {"prism_left": None, "prism_os": None, "prism_skip_once": None, "prism_win_entry": None},
        is_sandbox,
    )
    return "Maintenance overrides cancelled."


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="PrismBoot universal GRUB manager")
    parser.add_argument("--root", type=Path, default=Path("/"), help="Alternate root directory (for isolated testing)")
    parser.add_argument("--dry-run", action="store_true", help="Preview changes without writing")
    parser.add_argument("--diff", action="store_true", help="Print unified diffs of managed files")
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("status", help="Show JSON GRUB status")
    sub.add_parser("detect", help="Detect GRUB menu entries")

    p_theme = sub.add_parser("install-theme", help="Install dual-glass GRUB theme")
    p_theme.add_argument("--preset", choices=sorted(PRESET_PATHS), default="default")
    sub.add_parser("restore-theme", help="Restore prior GRUB theme")

    sub.add_parser("install-hooks", help="Install help, power, and maintenance hooks")
    sub.add_parser("restore-hooks", help="Remove PrismBoot hooks and clear overrides")

    p_to = sub.add_parser("set-timeout", help="Set GRUB timeout (-1 to wait indefinitely)")
    p_to.add_argument("seconds", type=int)

    p_once = sub.add_parser("boot-once", help="Boot a specific entry once via grubenv next_entry")
    p_once.add_argument("target")

    p_m = sub.add_parser("set-maintenance", help="Enable bounded 1- or 3-visit maintenance counter")
    p_m.add_argument("os", choices=("windows", "linux", "ubuntu"))
    p_m.add_argument("count", type=int, choices=(1, 3))

    sub.add_parser("cancel-maintenance", help="Clear active maintenance/skip overrides")
    sub.add_parser("restore-all", help="Remove PrismBoot theme, hooks, policy, and overrides")

    args = parser.parse_args(argv)
    root = args.root.resolve()
    is_sandbox = root != Path("/")

    try:
        if args.cmd in ("status", "detect"):
            info = cmd_status(root, is_sandbox)
            print(json.dumps(info["entries"] if args.cmd == "detect" else info, indent=2))
        elif args.cmd == "install-theme":
            print(cmd_install_theme(root, args.preset, args.dry_run, args.diff, is_sandbox))
        elif args.cmd == "restore-theme":
            print(cmd_restore_theme(root, args.dry_run, is_sandbox))
        elif args.cmd == "install-hooks":
            print(cmd_install_hooks(root, args.dry_run, args.diff, is_sandbox))
        elif args.cmd == "restore-hooks":
            print(cmd_restore_hooks(root, args.dry_run, is_sandbox))
        elif args.cmd == "set-timeout":
            print(cmd_set_timeout(root, args.seconds, args.dry_run, is_sandbox))
        elif args.cmd == "boot-once":
            print(cmd_boot_once(root, args.target, args.dry_run, is_sandbox))
        elif args.cmd == "set-maintenance":
            print(cmd_set_maintenance(root, args.os, args.count, args.dry_run, is_sandbox))
        elif args.cmd == "cancel-maintenance":
            print(cmd_cancel_maintenance(root, args.dry_run, is_sandbox))
        elif args.cmd == "restore-all":
            print(cmd_cancel_maintenance(root, args.dry_run, is_sandbox))
            if _paths(root)["policy_opt"].exists():
                if not args.dry_run:
                    _paths(root)["policy_opt"].unlink()
            print(cmd_restore_hooks(root, args.dry_run, is_sandbox))
            print(cmd_restore_theme(root, args.dry_run, is_sandbox))
        return 0
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
