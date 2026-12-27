"""Isolated sandbox tests for prism_grub.py (never touches /boot)."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import prism_grub as pg

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    cfg = root / "boot/grub/grub.cfg"
    env = root / "boot/grub/grubenv"
    cfg.parent.mkdir(parents=True)
    cfg.write_text(
        "menuentry 'Ubuntu' --class ubuntu --id ubuntu-main {\n}\n"
        "menuentry 'Windows Boot Manager (on /dev/nvme0n1p1)' --class windows --id osprober-efi-win {\n}\n"
        "menuentry 'Fedora Linux' --class fedora {\n}\n",
        encoding="utf-8",
    )
    env.write_text(("# GRUB Environment Block\n").ljust(1024, "#"), encoding="ascii")

    # Detection works without hardcoded 'windows-choice'
    st = pg.cmd_status(root, is_sandbox=True)
    assert len(st["entries"]) == 3
    assert st["windows_target"] == "osprober-efi-win"

    # Dry-run writes nothing
    msg = pg.cmd_install_theme(root, "default", dry_run=True, show_diff=False, is_sandbox=True)
    assert "[dry-run]" in msg
    assert not (root / "etc/default/grub.d/zz-prism-theme.cfg").exists()

    # Install & verify all 4 theme presets
    for preset in ("default", "compact", "4k", "high-contrast"):
        pg.cmd_install_theme(root, preset, dry_run=False, show_diff=False, is_sandbox=True)
        assert (root / "boot/grub/themes/dual-glass/theme.txt").is_file()
        assert (root / "boot/grub/themes/dual-glass/fonts/prism-28.pf2").is_file()
        assert (root / "boot/grub/themes/dual-glass/icons/fedora.png").is_file()

    # Install hooks (runs real grub-script-check on combined help + power + maintenance!)
    pg.cmd_install_hooks(root, dry_run=False, show_diff=False, is_sandbox=True)
    assert (root / "etc/grub.d/98_prism_maintenance").is_file()

    # Timeout policy
    pg.cmd_set_timeout(root, -1, dry_run=False, is_sandbox=True)
    assert "GRUB_TIMEOUT=-1" in (root / "etc/default/grub.d/zz-prism-policy.cfg").read_text()

    # Maintenance set + guard refusal on active override + cancel
    pg.cmd_set_maintenance(root, "windows", 3, dry_run=False, is_sandbox=True)
    try:
        pg.cmd_set_maintenance(root, "ubuntu", 1, dry_run=False, is_sandbox=True)
    except RuntimeError as exc:
        assert "Existing override" in str(exc)
    else:
        raise AssertionError("Allowed overlapping maintenance override")
    pg.cmd_cancel_maintenance(root, dry_run=False, is_sandbox=True)

    # Boot-once resolves Windows dynamically
    pg.cmd_boot_once(root, "windows", dry_run=False, is_sandbox=True)
    assert pg._read_grubenv(env, True)["next_entry"] == "osprober-efi-win"

    # Restore cleans up theme + hooks + env
    pg.cmd_restore_hooks(root, dry_run=False, is_sandbox=True)
    pg.cmd_restore_theme(root, dry_run=False, is_sandbox=True)
    assert not (root / "etc/grub.d/98_prism_maintenance").exists()
    assert not (root / "etc/default/grub.d/zz-prism-theme.cfg").exists()

print("prism_grub sandbox tests passed")
