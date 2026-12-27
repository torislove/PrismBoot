# PrismBoot for x86-64 UEFI

Developer · Kadiyala Manoj

![Firmware menu](../docs/boot-preview.png)
![Keyboard help](../docs/boot-help.png)

## Architecture (v0.2)

- **Compact & fast:** Assets are PRZ1-compressed (~364 KB total for backdrop + 13 distro icons) and the framebuffer is allocated dynamically at runtime with `BS->AllocatePool` (no giant `.data` buffer). `firmware/build.sh` enforces a **2 MB maximum** `Prism.efi` size gate.
- **Multi-OS & multi-disk discovery:** Scans all `SimpleFileSystem` volumes for Windows, Ubuntu, Fedora, Debian, Arch, Linux Mint, openSUSE, Pop!_OS, Manjaro, NixOS, and rEFInd, plus custom entries and unavailable-disk labels from `\EFI\PrismBoot\prism.conf`.
- **Update continuity:** Reads CRC32-verified `\EFI\PrismBoot\state.bin` (with `state.bak` fallback) matching `prism_core.py`. Any keypress interrupts auto-handoff; exhausted/corrupt state pauses safely for recovery.
- **Controls:** Arrows/Tab navigate, `Enter` starts, `H` help, `C` high contrast, `T` text mode, `G` retry graphics, `F` UEFI Firmware Settings (`OsIndications`), `R` restart, `P` power off, `Esc` exit to firmware.

## Build & sign

```bash
# Requires gnu-efi, gcc, binutils, Pillow, and Lato or DejaVu Sans fonts
bash firmware/build.sh
```

`firmware/build.sh` validates size (`< 2 MB`), checks required strings, and updates `firmware/manifest.json` automatically.

For Secure Boot machines, sign `Prism.efi` with your own enrolled MOK key (never disables Secure Boot):

```bash
MOK_KEY=/path/to/MOK.key MOK_CERT=/path/to/MOK.crt bash firmware/sign.sh
```

Unsigned builds are blocked when Secure Boot is enabled. Keep working firmware recovery options and BitLocker recovery keys available offline.
