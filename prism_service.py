#!/usr/bin/env python3
"""Optional Linux update-continuity session manager for PrismBoot.

Writes bounded, CRC32-verified state.bin records to the EFI System Partition
so PrismBoot can safely route through multi-restart updates without blind loops.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import List, Optional

from prism_core import (
    BootState,
    FLAG_ACTIVE,
    FLAG_COMPLETE,
    FLAG_MANUAL_PIN,
    OS_LINUX,
    OS_WINDOWS,
    atomic_write_state,
    load_state_with_fallback,
)

DEFAULT_STATE = Path("/boot/efi/EFI/PrismBoot/state.bin")
DEFAULT_UBUNTU_LOADER = r"\EFI\ubuntu\shimx64.efi"
DEFAULT_WINDOWS_LOADER = r"\EFI\Microsoft\Boot\bootmgfw.efi"


def detect_linux_update_pending(root: Path = Path("/")) -> bool:
    return (
        (root / "system-update").is_symlink()
        or (root / "system-update").exists()
        or (root / "run/reboot-required").exists()
    )


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="PrismBoot update continuity session manager")
    parser.add_argument("--state-file", type=Path, default=DEFAULT_STATE)
    parser.add_argument("--root", type=Path, default=Path("/"), help="Alternate root for update-signal checks")
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("status", help="Show current session state")

    p_pin = sub.add_parser("pin", help="Start a manual bounded stay-on-this-OS session")
    p_pin.add_argument("os", choices=("linux", "windows"))
    p_pin.add_argument("--attempts", type=int, choices=range(1, 11), default=3)
    p_pin.add_argument("--loader", default="")
    p_pin.add_argument("--partuuid", default="")

    p_sync = sub.add_parser("sync", help="Sync Linux update flags into state.bin (clear when no longer pending)")
    p_sync.add_argument("--attempts", type=int, choices=range(1, 11), default=3)
    p_sync.add_argument("--loader", default=DEFAULT_UBUNTU_LOADER)
    p_sync.add_argument("--partuuid", default="")

    sub.add_parser("complete", help="Mark the active update session complete and restore normal menu")

    args = parser.parse_args(argv)
    state_path: Path = args.state_file

    try:
        if args.cmd == "status":
            state, source = load_state_with_fallback(state_path)
            payload = {"source": source, "state": state.to_dict() if state else None}
            print(json.dumps(payload, indent=2))
            return 0

        existing, _ = load_state_with_fallback(state_path)
        next_gen = (existing.generation + 1) if existing else 1

        if args.cmd == "pin":
            os_kind = OS_WINDOWS if args.os == "windows" else OS_LINUX
            loader = args.loader or (DEFAULT_WINDOWS_LOADER if os_kind == OS_WINDOWS else DEFAULT_UBUNTU_LOADER)
            new_state = BootState(
                flags=FLAG_ACTIVE | FLAG_MANUAL_PIN,
                os_kind=os_kind,
                attempts_left=args.attempts,
                attempts_done=0,
                generation=next_gen,
                timeout_sec=-1,
                partuuid=args.partuuid,
                loader_path=loader,
            )
            atomic_write_state(state_path, new_state)
            print(f"Pinned {args.os} for up to {args.attempts} restarts ({state_path}).")
            return 0

        if args.cmd == "sync":
            if detect_linux_update_pending(args.root):
                if existing and existing.active and (existing.flags & FLAG_MANUAL_PIN):
                    print("Manual session already active; leaving untouched.")
                    return 0
                new_state = BootState(
                    flags=FLAG_ACTIVE,
                    os_kind=OS_LINUX,
                    attempts_left=args.attempts,
                    attempts_done=existing.attempts_done if (existing and existing.active) else 0,
                    generation=next_gen,
                    timeout_sec=-1,
                    partuuid=args.partuuid,
                    loader_path=args.loader,
                )
                atomic_write_state(state_path, new_state)
                print(f"Linux update detected; armed {args.attempts} bounded auto-boots.")
            else:
                if existing and existing.active and not (existing.flags & FLAG_MANUAL_PIN):
                    cleared = BootState(
                        flags=FLAG_COMPLETE,
                        os_kind=existing.os_kind,
                        attempts_left=0,
                        attempts_done=existing.attempts_done,
                        generation=next_gen,
                        timeout_sec=-1,
                        partuuid=existing.partuuid,
                        loader_path=existing.loader_path,
                    )
                    atomic_write_state(state_path, cleared)
                    print("No pending Linux update; marked session complete.")
                else:
                    print("No pending Linux update.")
            return 0

        if args.cmd == "complete":
            cleared = BootState(
                flags=FLAG_COMPLETE,
                os_kind=existing.os_kind if existing else OS_LINUX,
                attempts_left=0,
                attempts_done=existing.attempts_done if existing else 0,
                generation=next_gen,
                timeout_sec=-1,
                partuuid=existing.partuuid if existing else "",
                loader_path=existing.loader_path if existing else DEFAULT_UBUNTU_LOADER,
            )
            atomic_write_state(state_path, cleared)
            print("Update session marked complete; normal menu will appear on next restart.")
            return 0

        return 1
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
