<p align="center"><img src="assets/prism.svg" width="92" alt="PrismBoot logo"></p>
<h1 align="center">PrismBoot</h1>
<p align="center">Free, open-source multi-boot manager for Windows and Linux. Choose your OS. Keep a way back.</p>

**Open-source · Apache-2.0 · Linux & Windows · Multi-distro UEFI**

PrismBoot helps anyone who switches between Windows and Linux (Ubuntu, Debian, Fedora, Arch, Linux Mint, openSUSE, Pop!_OS, Manjaro, NixOS, Rocky, AlmaLinux, Gentoo, Kali, elementary OS):

1. **See what's installed:** Read-only dashboard showing verified EFI boot entries, Secure Boot, RTC clock mode, ESP free space, Wi-Fi/Bluetooth, and active update sessions.
2. **Customize GRUB safely:** Universal `dual-glass` GRUB theme with 23 bundled Apache-2.0 icons, 6 `.pf2` fonts, 4 layout presets (`default`, `4k`, `compact`, `high-contrast`), dry-run diffs, automatic backups, and rollback.
3. **Keep a way back:** Optional bounded maintenance sessions (`state.bin` with CRC32 + `state.bak`), UEFI Firmware Settings / Restart / Power off entries, and one-click restore.
4. **Compact standalone UEFI bootloader (v0.2):** Rewritten x86-64 UEFI app with PRZ1-compressed assets (~364 KB asset pack, `< 2 MB` image gate), dynamic runtime framebuffer, multi-ESP discovery, high-contrast/text fallbacks, and opt-in MOK/`sbsign` signing.

## Quick install (Linux — any user, no root required)

```bash
bash install.sh
```

This installs PrismBoot into `~/.local/share/prismboot`, adds the `prismboot` command to `~/.local/bin`, creates the **PrismBoot** app menu & Desktop shortcut, and starts the read-only local dashboard at `http://127.0.0.1:8786/`. It **never** modifies `/boot` or EFI entries.

To remove PrismBoot later:

```bash
bash uninstall.sh
```

## Build public release packages

```bash
bash package.sh
```

Outputs clean distributable archives in `dist/` with `SHA256SUMS.txt` (`prismboot-<version>.tar.gz` for Linux and `prismboot-<version>-windows.zip` for Windows).

## Try it without installing

Open [index.html](index.html) directly in any browser to try the zero-write dual/triple-boot & 3-restart update simulator.

## Windows companion

Run [PrismBoot-Status.cmd](PrismBoot-Status.cmd) on Windows (no installation required) to check Windows Update / CBS pending reboots, UTC hardware clock (`RealTimeIsUniversal`), Fast Startup state, Linux GPT partitions, and UEFI firmware entries (elevated).

## Documentation

| For | Read |
|---|---|
| Everyday multi-boot issues | [docs/NEEDS.md](docs/NEEDS.md) |
| Live dashboard & universal GRUB CLI | [docs/LIVE.md](docs/LIVE.md) |
| Direct UEFI startup & rollback | [docs/DIRECT.md](docs/DIRECT.md) |
| Standalone UEFI firmware build & signing | [firmware/README.md](firmware/README.md) |
| Update continuity across restarts | [docs/UPDATES.md](docs/UPDATES.md) |
| Design & accessibility goals | [docs/DESIGN.md](docs/DESIGN.md) |
| Automated tests & VM matrix | [docs/TESTS.md](docs/TESTS.md) |
| Contributing & security | [CONTRIBUTING.md](CONTRIBUTING.md) · [SECURITY.md](SECURITY.md) |

## Free distribution

Original contents are licensed under [Apache-2.0](LICENSE) and created by Kadiyala Manoj and contributors. Third-party operating-system names identify compatibility targets. Always keep firmware recovery and offline BitLocker recovery keys accessible before changing boot order.
