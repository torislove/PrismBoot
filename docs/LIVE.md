# Linux developer build

The dashboard runs as an ordinary Linux user. Start it with `python3 -B live.py` and open http://127.0.0.1:8786/. It binds to loopback and reads UEFI inventory, NetworkManager, BlueZ, systemd and the Ubuntu restart marker. A missing command, inaccessible EFI system partition, or unmounted second disk can leave a field unknown. A file match does not prove an OS can start.

The browser has no boot configuration endpoint. Firmware order is distinct from GRUB defaults. The preview is separate from the live dashboard. No Windows Update status is inferred from Linux.

## Experimental controls for an existing compatible Ubuntu setup

The included controls require Zenity, PolicyKit, a working GRUB installation with a first Ubuntu entry, an existing windows-choice entry, the dual-glass theme and Glass Regular 28 font. This is not a generic installer. The activation helper uses an administrator prompt. Review all files before granting access. Do not test on your only working system without a verified rescue path. Keep your BitLocker recovery key available elsewhere.

1. Installation backs up the existing theme and current menu, installs a menu fragment and regenerates the configuration. It does not set a maintenance target or reboot.
2. A one- or three-start choice sets a counter on a plain ext4 boot partition. GRUB must be able to write its environment block. If it cannot save the counter, the override should stay inactive. A real reboot is required to test that capability.
3. During a counted GRUB visit the selected OS has an eight-second timeout. Press an arrow key to intervene. Each eligible visit consumes a count even if you choose another system. Vendor and firmware boots bypassing GRUB are not counted.
4. Recovery and existing one-time overrides take priority. Cancel maintenance clears the counter. Restore removes the managed fragment and restores the prior theme. Neither action uninstalls the operating systems.

A fixed counter cannot identify update completion. Do not rely on it for unattended updates. Secure Boot, system firmware behavior, display layout and actual reboot sequencing are unverified. Hardware testing belongs on a recoverable test machine first.

## Checks

Run python3 tests/check.py, python3 -B tests/live_check.py, node --check live.js and bash tests/maintenance.sh. The last check parses GRUB syntax and uses shell stubs to exercise the conditionals. It is not a firmware emulator.
