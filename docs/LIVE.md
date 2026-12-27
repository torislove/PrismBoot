# Linux developer build

The dashboard runs as an ordinary Linux user. Start it with `python3 -B live.py` and open http://127.0.0.1:8786/. It binds strictly to loopback and reads UEFI inventory, NetworkManager, BlueZ, systemd, Secure Boot state, ESP free space, RTC clock mode, GRUB theme/hook state, `state.bin` update session status, and Ubuntu restart flags.

- The browser has **no write endpoints**.
- Use **Export diagnostics** (`/diagnostics`) to save a sanitized JSON report without serial numbers or keys.
- Use `controls.sh` (auto-starts `live.py` when opening the dashboard) or the universal `prism_grub.py` CLI for GRUB actions.

## Universal GRUB manager (`prism_grub.py`)

```bash
python3 prism_grub.py status
python3 prism_grub.py detect
python3 prism_grub.py install-theme --preset default --dry-run --diff
sudo python3 prism_grub.py install-theme --preset default   # default | compact | 4k | high-contrast
sudo python3 prism_grub.py install-hooks                    # help, power (UEFI/reboot/off), maintenance
sudo python3 prism_grub.py set-timeout -1                   # wait indefinitely (default)
sudo python3 prism_grub.py boot-once windows                # one-time next_entry
sudo python3 prism_grub.py set-maintenance windows 3        # bounded 1 or 3 GRUB visits
sudo python3 prism_grub.py cancel-maintenance
sudo python3 prism_grub.py restore-all
```

Every write action backs up prior configs, verifies generated scripts with `grub-script-check`, checks whether `grubenv` resides on a writable filesystem (ext2/3/4/FAT), and rolls back on failure.

## Bundled GRUB theme assets

Run `python3 theme/build_theme.py` to regenerate all 23 Apache-2.0 geometric distro/utility icons (`theme/icons/`), 6 `.pf2` bitmap fonts (`theme/fonts/`), and 4 theme presets (`theme/theme.txt` and `theme/presets/`).

## Checks

See [TESTS.md](TESTS.md) for the full automated test suite.
