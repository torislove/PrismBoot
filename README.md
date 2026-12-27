<p align="center"><img src="assets/prism.svg" width="92" alt="PrismBoot logo"></p>
<h1 align="center">PrismBoot</h1>
<p align="center">Choose your operating system. Keep a way back.</p>

**Linux developer prototype · Apache-2.0 · No stable release**

PrismBoot is an experimental free, open-source multi-boot manager for people who switch between Windows and Linux. Its first job is to answer three questions before anything changes.

1. Which systems can I start?
2. What will happen when I restart?
3. How do I get back if something goes wrong?

Imagine a Windows update has finished and your laptop goes straight into Windows. PrismBoot should show whether the Ubuntu loader still exists, explain what changed and offer a one-time boot before suggesting a permanent change.

## Start here

**[Live dashboard and GRUB controls](docs/LIVE.md)** — Linux inventory works locally. Boot changes are experimental and require a compatible existing installation.

**[Open the offline preview](index.html)** by downloading the repository and double-clicking index.html. Choose Windows or Linux and press **Simulate 3 restarts**. The top banner shows what happens next. Try **Show recovery** during the sequence.

[Update continuity](docs/UPDATES.md) explains how the proposed design handles repeated restarts.

| For | Read |
|---|---|
| People switching systems | [Everyday problems and proposed fixes](docs/NEEDS.md) |
| Designers | [The boot screen and desktop experience](docs/DESIGN.md) |
| Developers | [Architecture and release plan](docs/PLAN.md) |
| Testers | [Compatibility and acceptance tests](docs/TESTS.md) |
| Contributors | [How to help](CONTRIBUTING.md) · [Security](SECURITY.md) |

The design starts with separate glass cards, keyboard navigation and no countdown. A small desktop companion handles settings that only work after sign-in. An animated pre-boot interface is a research goal.

This repository contains a local dashboard, simulator and experimental Ubuntu GRUB helper. **Use the preview to try the design without changing your boot settings.** No operating system is certified yet.

## Free distribution

The original contents are licensed under [Apache-2.0](LICENSE). Operating-system names identify compatibility targets. Third-party marks and artwork remain subject to their owners' terms. The working name has not been cleared for trademark or repository availability.
