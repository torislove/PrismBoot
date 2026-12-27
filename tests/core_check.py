"""Unit tests for shared prism_core state codec, config parser, and manifest."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import prism_core as pc

# State encode/decode round-trip
st = pc.BootState(
    flags=pc.FLAG_ACTIVE,
    os_kind=pc.OS_WINDOWS,
    attempts_left=3,
    attempts_done=0,
    generation=42,
    timeout_sec=8,
    partuuid="12345678-1234-1234-1234-123456789abc",
    loader_path=r"\EFI\Microsoft\Boot\bootmgfw.efi",
)
blob = pc.encode_state(st)
assert len(blob) == pc.STATE_SIZE == 128
decoded = pc.decode_state(blob)
assert decoded == st and decoded.active and decoded.os_name == "windows"

# Corrupt byte rejected by CRC32
bad = bytearray(blob)
bad[12] ^= 0xFF
try:
    pc.decode_state(bytes(bad))
except ValueError as e:
    assert "CRC" in str(e)
else:
    raise AssertionError("Corrupt state accepted")

# Path traversal rejected
for bad_path in (r"\..\evil.efi", r"\EFI\foo\bar.txt", ""):
    try:
        pc.validate_loader_path(bad_path)
    except ValueError:
        pass
    else:
        raise AssertionError(f"Unsafe path accepted: {bad_path}")

# Bounded retry stepping never loops endlessly
cur = st
for expected_left in (2, 1, 0):
    cur, handoff = pc.step_state(cur)
    assert handoff is True
    assert cur.attempts_left == expected_left
assert not cur.active and (cur.flags & pc.FLAG_RECOVERY_PAUSED)
cur_after, handoff = pc.step_state(cur)
assert handoff is False and cur_after.attempts_left == 0

# Atomic write + backup fallback when primary corrupts
with tempfile.TemporaryDirectory() as tmp:
    p = Path(tmp) / "state.bin"
    pc.atomic_write_state(p, st)
    loaded, src = pc.load_state_with_fallback(p)
    assert src == "primary" and loaded == st
    st2 = pc.BootState(**{**st.__dict__, "generation": 43, "attempts_left": 2})
    pc.atomic_write_state(p, st2)
    p.write_bytes(b"corrupted" * 20)
    recovered, src = pc.load_state_with_fallback(p)
    assert src == "backup" and recovered == st

# Config parse + serialize round-trip
conf_text = """
# comment
timeout = 10
default = Fedora
high_contrast = true
reduced_motion = yes
[entry]
label = Rescue USB
loader = /EFI/BOOT/BOOTX64.EFI
icon = efi
[entry]
label = Bad Traversal
loader = /EFI/../evil.efi
"""
cfg = pc.parse_config(conf_text)
assert cfg.timeout == 10 and cfg.default_entry == "Fedora"
assert cfg.high_contrast and cfg.reduced_motion
assert len(cfg.entries) == 1 and cfg.entries[0].loader == r"\EFI\BOOT\BOOTX64.EFI"
reparsed = pc.parse_config(pc.format_config(cfg))
assert reparsed.timeout == 10 and reparsed.default_entry == "Fedora" and len(reparsed.entries) == 1

manifest = pc.load_manifest()
assert len(manifest["sha256"]) == 64 and manifest["max_size_bytes"] == 2097152
print("prism_core tests passed")
