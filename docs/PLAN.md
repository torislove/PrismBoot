# Delivery plan

**Priority order:** keep operating systems reachable, keep updates moving, make choices understandable, then add visual polish. No release dates until the previous gate has passed.

| Milestone | Deliverable | Required proof |
|---|---|---|
| 0 · Experience | Offline simulator with separate cards and an animated top status area | Keyboard, reduced motion, dual and triple layouts, update completion and recovery examples. No writes. |
| 1 · Read-only desktop companion | Windows and Linux inventory, boot order, clock, saved wireless status and local diagnostic report | Compare against actual firmware and loaders on the test matrix. No credentials or persistent identifiers in shared reports. |
| 2 · Recovery first | Backup, restore, one-time boot, menu timeout and GRUB theme adapter | Restore the initial state in a VM after each failure injection. Require approval for changes. |
| 3 · Update continuity | Pre-login services, verified session state and signed-loader handoff | Pass [multi-restart tests](UPDATES.md) before enabling automatic routing. |
| 4 · Optional firmware UI | Prototype an x86-64 UEFI graphics application in QEMU with OVMF | Compare frame times, fallback, Secure Boot and recovery. No automatic replacement of vendor loaders. |
| 5 · Public beta | Signed builds, compatibility table, rollback guide, translations, release notes and checksums | Independent review and hardware results per supported combination. |

## Components and boundaries

- Platform-independent policy core: deterministic state machine with simulated inputs and outputs. A proposed Rust core shares decision logic between a minimal firmware target and desktop service. Keep network, pairing and account code out of firmware.
- Inventory adapters: UEFI variables and EFI system partitions, Windows Boot Manager, GRUB and [Boot Loader Specification](https://wiki.freedesktop.org/Specifications/BootLoaderSpec/) entries. Preserve vendor ownership. Handle multi-disk layouts without assuming a partition number.
- Privileged helper: small reviewed operations with explicit targets, dry-run diffs, authorization, backup and post-change verification. No generic command executor. If rollback cannot be guaranteed, stop before writing.
- Desktop: provide an accessible settings UI, startup status, update sessions and recovery instructions. No mandatory cloud account or telemetry. Recheck after updates and warn before any repair.
- Firmware: use graphics output protocol and pre-rendered translucent assets with a software fallback. Set an initial target of under 500 ms added boot delay on reference hardware. Skip visuals when handing off an update. Keep an independent firmware path. Generic GRUB cannot run the browser demo.

## Linux and icon coverage

Identify distributions from verified entry metadata and local os-release data when available. Use validated short IDs, never executable metadata. Maintain a versioned icon manifest with source, license, attribution and light/dark variants. Start with Ubuntu, Debian, Fedora, Linux Mint, Arch, openSUSE, Pop!_OS and Windows. Add Manjaro, Kali, elementary OS, Zorin, NixOS, Gentoo, Rocky, AlmaLinux, RHEL, CentOS Stream and others through reviewed contributions. Unknown distributions still get a separate card, readable name and generic Linux symbol. Distinguish multiple versions of the same distribution by disk label. Icon recognition does not certify boot support.

## Decisions still open

Choose the first physical test machines, review signing and distribution costs, determine safe maintenance-state storage, verify trademark permissions, and validate demand with users. Keep firmware installation disabled until recovery and trust requirements have passed.
