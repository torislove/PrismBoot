"""Shared platform-independent core for PrismBoot.

Provides:
- Atomic, CRC32-verified binary boot state (`state.bin` / `state.bak`)
  matching `firmware/prism_state.h` byte-for-byte.
- Safe `prism.conf` parser and serializer.
- Firmware manifest reader (`firmware/manifest.json`).
- Sanitized path and retry-policy helpers.
"""
from __future__ import annotations

import json
import os
import re
import struct
import tempfile
import zlib
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Tuple

STATE_MAGIC = b"PRISMBT1"
STATE_VERSION = 1
STATE_SIZE = 128
# Layout: 8s H H B B B B I h H 36s 64s I = 128 bytes little-endian
STATE_STRUCT = struct.Struct("<8sHHBBBBIhH36s64sI")
assert STATE_STRUCT.size == STATE_SIZE

FLAG_ACTIVE = 1 << 0
FLAG_MANUAL_PIN = 1 << 1
FLAG_RECOVERY_PAUSED = 1 << 2
FLAG_COMPLETE = 1 << 3

OS_NONE = 0
OS_LINUX = 1
OS_WINDOWS = 2
OS_OTHER = 3
OS_NAMES = {OS_NONE: "none", OS_LINUX: "linux", OS_WINDOWS: "windows", OS_OTHER: "other"}
OS_IDS = {v: k for k, v in OS_NAMES.items()}

MAX_ATTEMPTS = 10
UUID_RE = re.compile(r"^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$")
SHORT_ID_RE = re.compile(r"^[a-z0-9][a-z0-9_.-]{0,47}$")


def validate_loader_path(path: str) -> str:
    """Validate an EFI loader path (no traversal, ASCII, starts with backslash, ends with .efi)."""
    if not path or len(path) >= 64:
        raise ValueError("Loader path must be 1..63 ASCII characters")
    if any(ord(ch) < 32 or ord(ch) > 126 for ch in path):
        raise ValueError("Loader path must contain printable ASCII only")
    normalized = path.replace("/", "\\")
    if not normalized.startswith("\\"):
        normalized = "\\" + normalized
    parts = [p for p in normalized.split("\\") if p]
    if not parts or any(p in (".", "..") for p in parts):
        raise ValueError("Loader path contains invalid segment")
    if not normalized.lower().endswith(".efi"):
        raise ValueError("Loader path must target an .efi binary")
    return "\\" + "\\".join(parts)


def validate_partuuid(partuuid: str) -> str:
    p = partuuid.strip().lower()
    if p and not UUID_RE.match(p):
        raise ValueError(f"Invalid GPT PARTUUID: {partuuid!r}")
    return p


@dataclass
class BootState:
    flags: int = 0
    os_kind: int = OS_NONE
    attempts_left: int = 0
    attempts_done: int = 0
    generation: int = 0
    timeout_sec: int = -1
    partuuid: str = ""
    loader_path: str = ""

    @property
    def active(self) -> bool:
        return bool(self.flags & FLAG_ACTIVE) and not bool(self.flags & FLAG_RECOVERY_PAUSED)

    @property
    def os_name(self) -> str:
        return OS_NAMES.get(self.os_kind, "unknown")

    def to_dict(self) -> Dict[str, object]:
        return {
            "active": self.active,
            "manual_pin": bool(self.flags & FLAG_MANUAL_PIN),
            "recovery_paused": bool(self.flags & FLAG_RECOVERY_PAUSED),
            "complete": bool(self.flags & FLAG_COMPLETE),
            "os": self.os_name,
            "attempts_left": self.attempts_left,
            "attempts_done": self.attempts_done,
            "generation": self.generation,
            "timeout_sec": self.timeout_sec,
            "partuuid": self.partuuid,
            "loader_path": self.loader_path,
        }


def encode_state(state: BootState) -> bytes:
    """Serialize BootState into a 128-byte CRC32-protected binary record."""
    if state.os_kind not in OS_NAMES:
        raise ValueError(f"Invalid os_kind: {state.os_kind}")
    if not (0 <= state.attempts_left <= MAX_ATTEMPTS):
        raise ValueError(f"attempts_left must be 0..{MAX_ATTEMPTS}")
    if not (0 <= state.attempts_done <= 255):
        raise ValueError("attempts_done must be 0..255")
    if not (0 <= state.generation <= 0xFFFFFFFF):
        raise ValueError("generation out of uint32 range")
    if not (-1 <= state.timeout_sec <= 300):
        raise ValueError("timeout_sec must be -1..300")
    partuuid = validate_partuuid(state.partuuid)
    loader = validate_loader_path(state.loader_path) if state.loader_path else ""
    if (state.flags & FLAG_ACTIVE) and not loader:
        raise ValueError("Active boot state requires a loader_path")

    part_bytes = partuuid.encode("ascii")
    loader_bytes = loader.encode("ascii")
    body = STATE_STRUCT.pack(
        STATE_MAGIC,
        STATE_VERSION,
        state.flags & 0xFFFF,
        state.os_kind,
        state.attempts_left,
        state.attempts_done,
        0,
        state.generation,
        state.timeout_sec,
        0,
        part_bytes,
        loader_bytes,
        0,
    )[:124]
    crc = zlib.crc32(body) & 0xFFFFFFFF
    return body + struct.pack("<I", crc)


def decode_state(raw: bytes) -> BootState:
    """Validate and decode a 128-byte binary BootState record."""
    if len(raw) != STATE_SIZE:
        raise ValueError(f"Expected {STATE_SIZE} bytes, got {len(raw)}")
    magic, version, flags, os_kind, left, done, _r1, gen, timeout_sec, _r2, part_b, loader_b, stored_crc = (
        STATE_STRUCT.unpack(raw)
    )
    if magic != STATE_MAGIC:
        raise ValueError("Invalid state magic")
    if version != STATE_VERSION:
        raise ValueError(f"Unsupported state version: {version}")
    calc_crc = zlib.crc32(raw[:124]) & 0xFFFFFFFF
    if calc_crc != stored_crc:
        raise ValueError(f"CRC mismatch: expected {stored_crc:#010x}, got {calc_crc:#010x}")
    if os_kind not in OS_NAMES:
        raise ValueError(f"Invalid os_kind: {os_kind}")
    if left > MAX_ATTEMPTS:
        raise ValueError(f"attempts_left exceeds limit: {left}")
    if not (-1 <= timeout_sec <= 300):
        raise ValueError(f"timeout_sec out of range: {timeout_sec}")
    partuuid = part_b.split(b"\x00", 1)[0].decode("ascii")
    loader_path = loader_b.split(b"\x00", 1)[0].decode("ascii")
    if partuuid:
        partuuid = validate_partuuid(partuuid)
    if loader_path:
        loader_path = validate_loader_path(loader_path)
    if (flags & FLAG_ACTIVE) and not loader_path:
        raise ValueError("Active state missing loader_path")
    return BootState(
        flags=flags,
        os_kind=os_kind,
        attempts_left=left,
        attempts_done=done,
        generation=gen,
        timeout_sec=timeout_sec,
        partuuid=partuuid,
        loader_path=loader_path,
    )


def step_state(state: BootState) -> Tuple[BootState, bool]:
    """Advance state for a single pre-boot visit.

    Returns (new_state, should_auto_handoff).
    Never allows unbounded loops: when attempts_left hits 0, flags recovery_paused.
    """
    if not state.active:
        return state, False
    if state.attempts_left == 0:
        paused = BootState(
            flags=(state.flags & ~FLAG_ACTIVE) | FLAG_RECOVERY_PAUSED,
            os_kind=state.os_kind,
            attempts_left=0,
            attempts_done=state.attempts_done,
            generation=state.generation + 1,
            timeout_sec=state.timeout_sec,
            partuuid=state.partuuid,
            loader_path=state.loader_path,
        )
        return paused, False
    new_left = state.attempts_left - 1
    new_done = min(255, state.attempts_done + 1)
    new_flags = state.flags
    if new_left == 0:
        # Last allowed automated visit; clear active so next unplanned boot waits.
        new_flags = (new_flags & ~FLAG_ACTIVE) | FLAG_RECOVERY_PAUSED
    updated = BootState(
        flags=new_flags,
        os_kind=state.os_kind,
        attempts_left=new_left,
        attempts_done=new_done,
        generation=state.generation + 1,
        timeout_sec=state.timeout_sec,
        partuuid=state.partuuid,
        loader_path=state.loader_path,
    )
    return updated, True


def atomic_write_state(path: Path, state: BootState, backup_path: Optional[Path] = None) -> bytes:
    """Atomically write state.bin and preserve last valid state in state.bak."""
    payload = encode_state(state)
    path.parent.mkdir(parents=True, exist_ok=True)
    if backup_path is None:
        backup_path = path.with_suffix(".bak")
    if path.exists():
        try:
            existing = path.read_bytes()
            decode_state(existing)
            fd_bak, tmp_bak = tempfile.mkstemp(dir=backup_path.parent, prefix=".statebak.")
            try:
                os.write(fd_bak, existing)
                os.fsync(fd_bak)
            finally:
                os.close(fd_bak)
            Path(tmp_bak).replace(backup_path)
        except (OSError, ValueError):
            pass
    fd, tmp_name = tempfile.mkstemp(dir=path.parent, prefix=".state.")
    try:
        os.write(fd, payload)
        os.fsync(fd)
    finally:
        os.close(fd)
    tmp_path = Path(tmp_name)
    tmp_path.replace(path)
    return payload


def load_state_with_fallback(path: Path, backup_path: Optional[Path] = None) -> Tuple[Optional[BootState], str]:
    """Read state.bin, falling back to state.bak if primary is corrupt.

    Returns (state_or_none, source_status).
    """
    if backup_path is None:
        backup_path = path.with_suffix(".bak")
    primary_err = None
    if path.exists():
        try:
            return decode_state(path.read_bytes()), "primary"
        except (OSError, ValueError) as exc:
            primary_err = str(exc)
    if backup_path.exists():
        try:
            return decode_state(backup_path.read_bytes()), "backup"
        except (OSError, ValueError):
            return None, "corrupt"
    if primary_err is not None:
        return None, "corrupt"
    return None, "absent"


@dataclass
class CustomEntry:
    label: str
    loader: str
    icon: str = "linux"
    partuuid: str = ""
    hidden: bool = False


@dataclass
class PrismConfig:
    timeout: int = -1
    default_entry: str = ""
    theme: str = "glass"
    high_contrast: bool = False
    reduced_motion: bool = False
    text_mode: bool = False
    show_hidden: bool = False
    auto_detect: bool = True
    entries: List[CustomEntry] = field(default_factory=list)


def _parse_bool(val: str) -> bool:
    return val.strip().lower() in ("1", "true", "yes", "on")


def parse_config(text: str) -> PrismConfig:
    """Parse a prism.conf file matching firmware/prism_conf.h."""
    cfg = PrismConfig()
    current: Optional[CustomEntry] = None
    for raw_line in text.splitlines():
        line = raw_line.split("#", 1)[0].strip()
        if not line:
            continue
        if line == "[entry]":
            if current and current.label and current.loader:
                cfg.entries.append(current)
            current = CustomEntry(label="", loader="")
            continue
        if "=" not in line:
            continue
        key, value = (part.strip() for part in line.split("=", 1))
        key = key.lower()
        if current is not None:
            if key == "label":
                current.label = value[:48]
            elif key == "loader":
                try:
                    current.loader = validate_loader_path(value)
                except ValueError:
                    current.loader = ""
            elif key == "icon" and SHORT_ID_RE.match(value.lower()):
                current.icon = value.lower()
            elif key == "partuuid":
                try:
                    current.partuuid = validate_partuuid(value)
                except ValueError:
                    current.partuuid = ""
            elif key == "hidden":
                current.hidden = _parse_bool(value)
        else:
            if key == "timeout":
                try:
                    n = int(value)
                    if -1 <= n <= 300:
                        cfg.timeout = n
                except ValueError:
                    pass
            elif key == "default":
                cfg.default_entry = value[:48]
            elif key == "theme" and value.lower() in ("glass", "high-contrast", "compact", "minimal"):
                cfg.theme = value.lower()
            elif key == "high_contrast":
                cfg.high_contrast = _parse_bool(value)
            elif key == "reduced_motion":
                cfg.reduced_motion = _parse_bool(value)
            elif key == "text_mode":
                cfg.text_mode = _parse_bool(value)
            elif key == "show_hidden":
                cfg.show_hidden = _parse_bool(value)
            elif key == "auto_detect":
                cfg.auto_detect = _parse_bool(value)
    if current and current.label and current.loader:
        cfg.entries.append(current)
    return cfg


def format_config(cfg: PrismConfig) -> str:
    """Serialize PrismConfig cleanly to prism.conf text."""
    lines = [
        "# PrismBoot configuration",
        f"timeout = {cfg.timeout}",
        f"default = {cfg.default_entry}",
        f"theme = {cfg.theme}",
        f"high_contrast = {'true' if cfg.high_contrast else 'false'}",
        f"reduced_motion = {'true' if cfg.reduced_motion else 'false'}",
        f"text_mode = {'true' if cfg.text_mode else 'false'}",
        f"show_hidden = {'true' if cfg.show_hidden else 'false'}",
        f"auto_detect = {'true' if cfg.auto_detect else 'false'}",
    ]
    for entry in cfg.entries:
        lines.extend([
            "",
            "[entry]",
            f"label = {entry.label}",
            f"loader = {validate_loader_path(entry.loader)}",
            f"icon = {entry.icon}",
        ])
        if entry.partuuid:
            lines.append(f"partuuid = {validate_partuuid(entry.partuuid)}")
        if entry.hidden:
            lines.append("hidden = true")
    return "\n".join(lines) + "\n"


def load_manifest(root: Optional[Path] = None) -> Dict[str, object]:
    """Load firmware/manifest.json (single source of truth for EFI digest & version)."""
    base = root if root is not None else Path(__file__).resolve().parent
    manifest_path = base / "firmware" / "manifest.json"
    return json.loads(manifest_path.read_text(encoding="utf-8"))
