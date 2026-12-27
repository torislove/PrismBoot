"""Tests for PrismCapsule zero-secret continuity bridge."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import prism_capsule as cap

# Sensitive query params and URL userinfo must be stripped
assert cap.sanitize_url("https://user:pass@example.com/app?page=2&token=secret123&code=oauth9") == "https://example.com/app?page=2"
assert cap.sanitize_url("javascript:alert(1)") is None
assert cap.sanitize_url("file:///etc/passwd") is None

# Secrets in notes must be rejected
for bad in (
    "password=mysecret",
    "api_key: 1234567890",
    "ghp_abcdefghijklmnopqrstuvwxyz1234",
    "-----BEGIN RSA PRIVATE KEY-----",
):
    try:
        cap.validate_note(bad)
    except ValueError:
        pass
    else:
        raise AssertionError(f"Secret note was accepted: {bad}")

# Clean save + load round-trip
with tempfile.TemporaryDirectory() as tmp:
    p = Path(tmp) / "capsule.json"
    c = cap.build_capsule(
        urls=["https://github.com/torislove/PrismBoot?access_token=abc", "https://scraper.co.in"],
        projects=["/home/dev/projects/PrismBoot"],
        note="Finish testing PrismBoot v0.4 on Windows!",
        last_os="Ubuntu",
    )
    cap.save_capsule(c, p)
    loaded, src = cap.load_capsule(p)
    assert src == str(p)
    assert loaded["urls"] == ["https://github.com/torislove/PrismBoot", "https://scraper.co.in"]
    assert loaded["last_os"] == "Ubuntu"
    assert loaded["companions"]["linux"] is True
    assert "Finish testing" in loaded["note"]

doc = cap.session_doctor()
assert "privacy_note" in doc and "healthy" in doc
print("PrismCapsule zero-secret & Session Doctor tests passed")
