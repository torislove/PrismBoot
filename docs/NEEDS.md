# What makes switching systems frustrating?

These are design priorities based on public reports and the original user brief. They are not a popularity ranking. A forum report demonstrates a problem can happen, without establishing how often it happens.

## Start with losing access

| What someone experiences | What the app should explain or offer | Evidence |
|---|---|---|
| “My Linux option vanished after an update.” | Compare firmware order, existing loader files and saved entries. Distinguish a moved entry from a missing file. Offer one-time boot only when verified. | [Reported Windows update case](https://askubuntu.com/questions/1525751/) |
| “The menu disappears before I can choose.” | Wait by default. Offer a visible countdown only if chosen. Show the next boot target before saving. | [GRUB manual](https://www.gnu.org/software/grub/manual/grub/grub.pdf) and user brief |
| “I see two identical entries.” | Group entries that resolve to the same partition and loader. Give same-name installations on different disks separate labels. Never silently delete entries. | Design hypothesis |
| “It asks for a recovery key.” | Explain why a boot change can trigger recovery. Before changes, ask the owner to confirm they can access the key elsewhere. Never collect the key. | [Microsoft BitLocker FAQ](https://learn.microsoft.com/en-us/windows/security/operating-system-security/data-protection/bitlocker/faq) |
| “I just want Windows for this restart.” | Offer Start once and Make default as separate choices. Explain which persists. | [Boot Loader Specification](https://wiki.freedesktop.org/Specifications/BootLoaderSpec/) and design hypothesis |

## Daily annoyances

| Problem | Proposed experience |
|---|---|
| [Clock changes when switching](https://askubuntu.com/questions/1235496/) | Show local time, zone, hardware clock convention and last successful sync independently. Preview a common UTC convention and verify both systems after reboot. Preserve the chosen zone. |
| [Bluetooth needs pairing again](https://askubuntu.com/questions/253949/) | Distinguish “off”, “unavailable”, “paired” and “connected”. Retry known devices for a limited period. Explain multi-device slots and pairing conflicts. No automatic key copying. |
| Wi-Fi does not return | Offer auto-connect for the selected saved profile. Respect airplane mode and metered connections. Explain when the other OS has no profile. [Windows network controls](https://learn.microsoft.com/windows-server/administration/windows-commands/netsh-wlan) |
| Shared files seem inaccessible | Warn about [Fast Startup and hibernation](https://learn.microsoft.com/en-us/windows/win32/power/system-power-states). Leave uncertain volumes untouched. Guide the user through a full shutdown. |
| A laptop dock or keyboard is missing at boot | Keep a keyboard-first layout, readable text fallback and firmware-entry instructions. Bluetooth keyboards may need a wired alternative before login. |
| Too many tools and commands | One dashboard with plain-language actions, impact previews, a cancel button and an undo path. Explain when OS approval is required. |

## Validate before expanding scope

Recruit 12 volunteers across new dual-boot users, experienced multi-disk users and keyboard or low-vision users. Use simulated screens first. Ask each person to choose Linux, start Windows once, identify a missing drive and undo a default change. Record completion, wrong choices and where they hesitate. Ask which problem they would fix first. No screen recording by default.

Proceed when at least 10 of 12 finish all four tasks without coaching, all distinguish a one-time boot from a permanent change, and nobody mistakes an unavailable entry for a working one. Publish anonymized findings and revise priorities. These are targets, not completed research.
