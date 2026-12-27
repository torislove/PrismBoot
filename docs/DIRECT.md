# Experimental direct startup

On an already prepared x86-64 Ubuntu system, run `direct.sh` from the local desktop. `direct.py` reads the expected EFI SHA-256 digest from `firmware/manifest.json` (single source of truth), verifies the mounted EFI System Partition, Ubuntu shim, and Windows loader on that partition, and refuses unsigned builds when Secure Boot is enabled. Keep firmware recovery and BitLocker recovery information accessible offline.

- **Direct Ubuntu trial — skip GRUB once (`quick`):** Installs the `99_prism_trial` hook (`trial.grub`), sets `prism_skip_once=1`, and queues a single `BootNext` boot to PrismBoot. Holding `Shift` shows GRUB.
- **Try glass cards once (`trial`):** Creates a separate UEFI entry if needed and sets `BootNext`. Firmware consumes that request once.
- **Make PrismBoot first (`enable`):** Only enabled after `BootCurrent` verifies as PrismBoot. Promotes PrismBoot to the front of `BootOrder` and hides GRUB for 2 seconds during Ubuntu handoff.
- **Restore normal GRUB startup (`undo`):** Removes the hidden-menu override and trial hook, clears `prism_left`, `prism_os`, `prism_skip_once`, and `prism_win_entry`, and removes PrismBoot from the front of `BootOrder`. Vendor files remain untouched.

`restore-standard-grub.sh` runs both `direct.py undo` and `apply.sh restore` together.
