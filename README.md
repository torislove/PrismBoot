<p align="center"><img src="assets/prism.svg" width="92" alt="PrismBoot logo"></p>
<h1 align="center">PrismBoot</h1>
<p align="center">Free, open-source <strong>3D Liquid-Glass UEFI bootloader</strong>, GRUB manager &amp; native Linux/Windows dual-boot apps.<br>Built with love in India by <strong>Kadiyala Manoj</strong> (<a href="https://scraper.co.in">scraper.co.in</a>).</p>

<p align="center">
  <a href="https://torislove.github.io/PrismBoot/"><img src="https://img.shields.io/badge/Website-Live%20Pages-0ea5e9?style=for-the-badge" alt="Live Website"></a>
  <a href="https://scraper.co.in/pricing/"><img src="https://img.shields.io/badge/Sponsor-Razorpay%20(scraper.co.in)-ff7e29?style=for-the-badge" alt="Support via Razorpay"></a>
  <a href="https://scraper.co.in"><img src="https://img.shields.io/badge/Made%20with%20%E2%99%A5%20in-India-ff9933?style=for-the-badge&labelColor=138808" alt="Made with love in India"></a>
  <img src="https://img.shields.io/badge/License-MIT%20OR%20Apache--2.0-38bdf8?style=for-the-badge" alt="Dual Licensed MIT OR Apache-2.0">
  <img src="https://img.shields.io/badge/UEFI-Adaptive%2060Hz%20HiDPI-6366f1?style=for-the-badge" alt="Adaptive 60Hz HiDPI UEFI">
</p>

<p align="center">
  <img src="docs/theme-aurora.png" width="32%" alt="PrismBoot Aurora Glass Theme">
  <img src="docs/theme-cupertino.png" width="32%" alt="PrismBoot Cupertino Pro (macOS Dark Glass) Theme">
  <img src="docs/theme-glyph.png" width="32%" alt="PrismBoot Glyph Matrix 8-Bit (Nothing OS) Theme">
</p>
<p align="center">
  <img src="docs/theme-chomp.png" width="48%" alt="PrismBoot Chomp Arcade (Live Animated Pac-Man) Theme">
  <img src="docs/theme-nebula.png" width="48%" alt="PrismBoot Nebula 3D Warp (Animated Starfield) Theme">
</p>

<p align="center">
  <img src="docs/app-home.png" width="76%" alt="PrismBoot Beginner-Friendly Liquid-Glass Desktop Home App">
</p>

<h2 align="center">⬇️ Direct App Downloads &amp; Easy Install (v1.0.0)</h2>

<p align="center">
  <a href="https://github.com/torislove/PrismBoot/releases/download/v1.0.0/PrismBoot-windows-x64.exe"><img src="https://img.shields.io/badge/Download-Windows%20App%20(.exe)-0078D4?style=for-the-badge&logo=windows&logoColor=white" alt="Download Windows App .exe"></a>
  <a href="https://github.com/torislove/PrismBoot/releases/download/v1.0.0/prismboot_1.0.0_amd64.deb"><img src="https://img.shields.io/badge/Download-Ubuntu%2FDebian%20(.deb)-E95420?style=for-the-badge&logo=ubuntu&logoColor=white" alt="Download Ubuntu Debian .deb"></a>
  <a href="https://github.com/torislove/PrismBoot/releases/download/v1.0.0/prismboot-1.0.0.tar.gz"><img src="https://img.shields.io/badge/Download-All%20Linux%20(.tar.gz)-FCC624?style=for-the-badge&logo=linux&logoColor=black" alt="Download Linux .tar.gz"></a>
  <a href="https://github.com/torislove/PrismBoot/releases/download/v1.0.0/Prism.efi"><img src="https://img.shields.io/badge/Download-Prism.efi%20(UEFI)-38bdf8?style=for-the-badge" alt="Download Prism.efi"></a>
  <a href="https://github.com/torislove/PrismBoot/releases/download/v1.0.0/SHA256SUMS.txt"><img src="https://img.shields.io/badge/Verify-SHA256SUMS.txt-10b981?style=for-the-badge" alt="SHA256 Checksums"></a>
</p>

| Platform | Real Bundled App | Easy Install |
|---|---|---|
| **Windows 10 / 11** *(Standalone `.exe`)* | [PrismBoot-windows-x64.exe](https://github.com/torislove/PrismBoot/releases/download/v1.0.0/PrismBoot-windows-x64.exe) | Double-click once! Includes built-in **GitHub auto-updater** (SHA-256 verified) + opt-in startup check. |
| **Ubuntu / Debian / Mint / Pop!_OS** *(Real `.deb`)* | [prismboot_1.0.0_amd64.deb](https://github.com/torislove/PrismBoot/releases/download/v1.0.0/prismboot_1.0.0_amd64.deb) | Double-click to install via App Center — or run `sudo apt install ./prismboot_1.0.0_amd64.deb` |
| **Fedora / Arch / openSUSE / NixOS** | [prismboot-1.0.0.tar.gz](https://github.com/torislove/PrismBoot/releases/download/v1.0.0/prismboot-1.0.0.tar.gz) | `curl -fsSL https://raw.githubusercontent.com/torislove/PrismBoot/main/install.sh \| bash` |
| **UEFI Bootloader** *(5 Animated Themes!)* | [Prism.efi (1.7 MB)](https://github.com/torislove/PrismBoot/releases/download/v1.0.0/Prism.efi) | **Aurora Glass** · **Cupertino Pro** · **Glyph 8-Bit** · **Chomp Arcade** · **Nebula 3D Warp** — [SHA256SUMS.txt](https://github.com/torislove/PrismBoot/releases/download/v1.0.0/SHA256SUMS.txt) |

> **Windows SmartScreen note:** Because `PrismBoot-windows-x64.exe` is unsigned open-source software, Windows may show *"Windows protected your PC"* on first run — click **More info → Run anyway** (you can verify the file hash against `SHA256SUMS.txt`).
>
> **Linux auto-reconnect option (Wi-Fi &amp; trusted Bluetooth):** `curl -fsSL https://raw.githubusercontent.com/torislove/PrismBoot/main/install.sh | bash -s -- --with-reconnect`
>
> **Website:** [torislove.github.io/PrismBoot](https://torislove.github.io/PrismBoot/) · **Developer:** Kadiyala Manoj ([scraper.co.in](https://scraper.co.in)) · **Support:** [Razorpay](https://scraper.co.in/pricing/)

**Open-source · Dual-licensed MIT OR Apache-2.0 · Experimental · Windows + 20 Linux distros · `PrismCapsule` · HiDPI 60 Hz UEFI**

> **Experimental Software — Strict "AS IS" Policy:** PrismBoot is provided **AS IS with NO WARRANTY and NO LIABILITY**. Read [DISCLAIMER.md](DISCLAIMER.md) before changing boot settings, test in a VM first, and always keep backups and offline BitLocker/LUKS recovery keys.

## One-line install (direct from GitHub!)

**Linux (Ubuntu, Debian, Fedora, Arch, Mint, openSUSE, Rocky, AlmaLinux, Pop!_OS, Manjaro, NixOS… — no root needed):**
```bash
curl -fsSL https://raw.githubusercontent.com/torislove/PrismBoot/main/install.sh | bash
```

**Windows (PowerShell — no admin needed):**
```powershell
irm https://raw.githubusercontent.com/torislove/PrismBoot/main/install-windows.ps1 | iex
```

Both installers download the latest verified GitHub Release and check `SHA256SUMS.txt` automatically.

PrismBoot helps anyone who switches between Windows and Linux (Ubuntu, Debian, Fedora, Arch, Linux Mint, openSUSE, Pop!_OS, Manjaro, NixOS, Rocky, AlmaLinux, Gentoo, Kali, elementary OS):

1. **See what's installed:** Read-only dashboard showing verified EFI boot entries, Secure Boot, RTC clock mode, ESP free space, Wi-Fi/Bluetooth, and active update sessions.
2. **Customize GRUB safely:** Universal `dual-glass` GRUB theme with 23 bundled Apache-2.0 icons, 6 `.pf2` fonts, 4 layout presets (`default`, `4k`, `compact`, `high-contrast`), dry-run diffs, automatic backups, and rollback.
3. **Keep a way back:** Optional bounded maintenance sessions (`state.bin` with CRC32 + `state.bak`), UEFI Firmware Settings / Restart / Power off entries, and one-click restore.
4. **Compact standalone UEFI bootloader (v0.2):** Rewritten x86-64 UEFI app with PRZ1-compressed assets (~364 KB asset pack, `< 2 MB` image gate), dynamic runtime framebuffer, multi-ESP discovery, high-contrast/text fallbacks, and opt-in MOK/`sbsign` signing.

## Quick install (Linux — any user, no root required)

```bash
bash install.sh                  # dashboard, GRUB theme/CLI, Desktop shortcut
bash install.sh --with-reconnect # also enables post-login Wi-Fi & trusted BT reconnect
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

Run `install-windows.ps1` (no admin required) to install the Windows companion with Desktop & Start Menu shortcuts, or launch [PrismBoot-Status.cmd](PrismBoot-Status.cmd) directly. Checks Windows Update / CBS pending reboots, UTC hardware clock (`RealTimeIsUniversal`), Fast Startup state, Linux GPT partitions, and UEFI firmware entries (elevated).

> **Note:** Pre-boot UEFI firmware runs before OS drivers load, so Wi-Fi/Bluetooth auto-reconnect and NTP clock sync run automatically *after sign-in* via the OS companion rather than inside firmware.

## Documentation

| For | Read |
|---|---|
| **Simple kid-friendly guide** | [docs/SIMPLE_GUIDE.md](docs/SIMPLE_GUIDE.md) |
| Everyday multi-boot issues | [docs/NEEDS.md](docs/NEEDS.md) |
| Live dashboard & universal GRUB CLI | [docs/LIVE.md](docs/LIVE.md) |
| Direct UEFI startup & rollback | [docs/DIRECT.md](docs/DIRECT.md) |
| Standalone UEFI firmware build & signing | [firmware/README.md](firmware/README.md) |
| Update continuity across restarts | [docs/UPDATES.md](docs/UPDATES.md) |
| Design & accessibility goals | [docs/DESIGN.md](docs/DESIGN.md) |
| Automated tests & VM matrix | [docs/TESTS.md](docs/TESTS.md) |
| Support developer | [docs/SUPPORT.md](docs/SUPPORT.md) |
| Contributing & security | [CONTRIBUTING.md](CONTRIBUTING.md) · [SECURITY.md](SECURITY.md) |

## Made with ♥ in India · Licensing & Support

Created by **Kadiyala Manoj** — **free for anyone to use, modify, and share** under your choice of **[MIT License](LICENSE-MIT)** or **[Apache-2.0](LICENSE)** (see [DISCLAIMER.md](DISCLAIMER.md)).

- **Website:** https://scraper.co.in
- **Razorpay (UPI / INR / Cards):** https://scraper.co.in/pricing/
- **Support & Contact:** https://scraper.co.in/contact/ (`support@scraper.co.in`)
- **GitHub:** https://github.com/torislove/PrismBoot
- **More details:** [docs/SUPPORT.md](docs/SUPPORT.md) · `.github/FUNDING.yml` (GitHub **Sponsor** button)

Third-party operating-system names identify compatibility targets. Always keep firmware recovery and offline BitLocker recovery keys accessible before changing boot order.
