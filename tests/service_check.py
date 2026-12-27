"""Tests for prism_service update continuity session management."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import prism_core as pc
import prism_service as ps

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    state_file = root / "esp/state.bin"

    # No pending update leaves no file
    assert ps.main(["--root", str(root), "--state-file", str(state_file), "sync"]) == 0
    assert not state_file.exists()

    # Pending Ubuntu reboot arms bounded session
    (root / "run").mkdir()
    (root / "run/reboot-required").touch()
    assert ps.main(["--root", str(root), "--state-file", str(state_file), "sync", "--attempts", "4"]) == 0
    st, src = pc.load_state_with_fallback(state_file)
    assert src == "primary" and st.active and st.attempts_left == 4 and st.os_name == "linux"

    # Clearing reboot flag marks session complete
    (root / "run/reboot-required").unlink()
    assert ps.main(["--root", str(root), "--state-file", str(state_file), "sync"]) == 0
    st, _ = pc.load_state_with_fallback(state_file)
    assert not st.active and (st.flags & pc.FLAG_COMPLETE)

    # Manual pin survives automatic sync when no Linux flag is set
    assert ps.main(["--root", str(root), "--state-file", str(state_file), "pin", "windows", "--attempts", "3"]) == 0
    assert ps.main(["--root", str(root), "--state-file", str(state_file), "sync"]) == 0
    st, _ = pc.load_state_with_fallback(state_file)
    assert st.active and st.os_name == "windows" and (st.flags & pc.FLAG_MANUAL_PIN)

    # Explicit completion clears manual pin
    assert ps.main(["--root", str(root), "--state-file", str(state_file), "complete"]) == 0
    st, _ = pc.load_state_with_fallback(state_file)
    assert not st.active and (st.flags & pc.FLAG_COMPLETE)

print("prism_service tests passed")
