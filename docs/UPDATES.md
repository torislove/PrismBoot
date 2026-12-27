# Keep updates moving through multiple restarts

The ordinary boot menu waits for a choice. During a **verified maintenance session** the updating system takes priority without a keypress, including restarts before sign-in. The system vendor controls the update and reboot schedule. PrismBoot only routes boot attempts. It never terminates an updater, disables updates or forces a restart.

## What appears at the top

| State | Banner | Action |
|---|---|---|
| Normal | Choose your operating system | Wait for selection. |
| Active | Windows is updating · Returning to Windows automatically | Pulse the Windows card and continue immediately. No artificial delay. |
| Further restart | Restart 2 · Windows still needs to finish | Route to the same verified loader. Count observed attempts only. |
| Complete | Windows reported completion · Your normal menu is back | Clear the session and honor the original wait or timeout policy on the next normal boot. |
| Failed or uncertain | Update status unknown · Review recovery options | Keep the vendor recovery path available and show what was last verified. |

Use the actual OS label. Never invent an update percentage, total number of restarts or completion. Animation may be skipped entirely if the system hands off quickly. When firmware bypasses PrismBoot it cannot show a banner.

## Required engineering

1. A Windows service or Linux system service observes documented update signals before sign-out. Bind each session to a verified loader, disk identity, update source, generation number and last confirmed healthy boot. A desktop startup shortcut cannot cover pre-login restarts.
2. Record the prior menu policy and a bounded, integrity-checked session in persistent storage accessible before boot. Use redundant records and atomic replacement. Design and review the trust boundary before implementation. Never accept arbitrary paths, unsigned executables or commands from a writable state file.
3. Respect firmware BootNext and vendor recovery or firmware capsule flows. [UEFI Boot Manager](https://uefi.org/specs/UEFI/2.10_A/03_Boot_Manager.html) defines a one-time override. It cannot by itself cover a multi-restart sequence. Avoid rewriting permanent BootOrder on every boot.
4. If PrismBoot is invoked during a valid session, hand off to the existing signed vendor loader. Keep normal menus out of the way. Offer a deliberate recovery override before the handoff when supported. Never interrupt an actual flashing or installation phase.
5. Require positive completion from the originating adapter after a healthy boot. [Windows Update Agent RebootRequired](https://learn.microsoft.com/en-us/windows/win32/api/wuapi/nf-wuapi-isysteminformation-get_rebootrequired) is one signal only. A false value does not prove a feature upgrade, driver installer or third-party app has finished. Linux adapters must separately recognize supported offline updates and kernel changes.
6. A missing disk, invalid record, repeated loader failures or stale state leads to a recovery choice, never an unbounded reboot loop. Define and test per-adapter limits. A restart count alone must not signal completion. A missing heartbeat during a known offline phase is expected.
7. Generic app installers may provide no reliable update signals. Offer a user-initiated “Stay on this OS through updates” session with explicit end and a recovery escape. Report unsupported cases honestly. A manually pinned session is distinct from automatic completion.

## Release blockers

Test normal, one-, three- and five-restart sequences, boot before login, interrupted power, firmware overrides, two pending OS updates, rollback, invalid session data, a missing loader and Secure Boot. Assert no user input during the healthy sequence, no forced reboot after completion, unchanged vendor files and restoration of the previous policy. Do not promise universal update continuity until verified on real hardware per adapter.
