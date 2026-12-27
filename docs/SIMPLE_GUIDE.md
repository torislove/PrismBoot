# PrismBoot Explained Simply

Think of your computer like a house with **two front doors**:
- Door 1: **Windows** (for games, Office, Windows apps)
- Door 2: **Linux** (Ubuntu, Fedora, Arch, Mint, etc.)

**PrismBoot** is the friendly doorman who greets you when you turn on the power and asks:
> *"Which door do you want to open today?"*

And it **always keeps a spare key** so you can get back if an update messes things up.

---

## Every button in the Desktop app (in plain words)

| Button | What it does | Is it safe? |
|---|---|---|
| **1. See my systems** | Opens a web page showing Windows, Linux, Wi-Fi, Bluetooth, clock, and health. | 100% safe — read-only |
| **2. Try the fake preview** | Opens a pretend practice screen where you can click around. | 100% safe — changes nothing |
| **3. Make the boot menu pretty** | Gives your plain GRUB menu a glass background, nice fonts, and 23 icons. | Safe — saves a backup first |
| **4. Try the 3D Glass Boot Screen** | Lets you test the glowing animated `Prism.efi` screen once, make it first, or undo it. | Asks admin — keeps fallback |
| **5. Turn on Wi-Fi & Bluetooth auto-fix** | After you log in, gently tries to reconnect saved Wi-Fi and trusted Bluetooth devices. | Safe — never locks you out |
| **6. Update helper & boot settings** | Adds Help/Power menu items or tells GRUB to pick Windows/Linux for 1 or 3 restarts. | Asks admin — undo anytime |
| **7. Go back to normal boot** | Your big **UNDO** button. Restores standard GRUB without deleting Windows or Linux. | Safe undo |
| **8. Run safety checks** | Runs automated tests to make sure everything in PrismBoot works properly. | 100% safe — no boot writes |
| **9. Save health report** | Saves a clean JSON file on your Desktop (no passwords or serial numbers). | 100% safe |
| **10. Support Developer** | Opens the GitHub repo and support page (`scraper.co.in`). | Safe |

---

## Every key on the 3D Glass Boot Screen

| Key | What it does |
|---|---|
| `←` `→` | Pick a different card (Windows, Ubuntu, Fedora, Arch…) |
| `Enter` | Start the glowing card you picked |
| `Tab` | Flip to Page 2 (`UEFI Setup`, `Restart`, `Power off`) |
| `H` | Open the Help & Features screen |
| `C` | **High Contrast mode** (bright yellow on pure black, easier to read) |
| `M` | Turn moving glass animations **ON / OFF** |
| `T` / `G` | Switch to simple **Text mode** / back to **3D Glass** |
| `F` | Jump straight into BIOS / UEFI settings |
| `R` | Restart computer |
| `P` | Turn computer off |
| `Esc` | Go back to your computer's normal boot menu |

---

## Why don't Wi-Fi & Bluetooth connect *inside* the boot screen?

When you first press the power button, **Windows and Linux haven't woken up yet**. Only the tiny BIOS/UEFI brain is awake — it doesn't know your Wi-Fi password or Bluetooth headphones.

So PrismBoot splits the job smartly:
1. **Before login (Boot Screen):** Pick your OS, protect updates, jump to BIOS, restart, or power off.
2. **Right after login (OS Companion App):** Automatically reconnect your saved Wi-Fi & trusted Bluetooth devices, check your clock, and watch for updates!

---

## How anyone installs PrismBoot (in 1 line)

### On Linux (Ubuntu, Debian, Fedora, Arch, Mint, openSUSE…)
```bash
bash install.sh --with-reconnect
```

### On Windows
Right-click `install-windows.ps1` → **Run with PowerShell** (or just double-click `PrismBoot-Status.cmd`).

### To remove it anytime
```bash
bash uninstall.sh
```
