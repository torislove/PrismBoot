# Two moments, two interfaces

## Before boot

The screen asks “Where would you like to start?” Place each operating system on its own floating glass card. No common frame. Give each card its own tinted edge, specular highlight, high-contrast name and icon. Selection adds a check mark, a bright outline and a small lift. Never rely on color alone.

- Two systems sit side by side. Three get equal space. Four or more use a paged grid with a visible count. A disconnected disk keeps its place with a clear unavailable label.
- Start with the current default highlighted. Wait until Enter. Arrow keys move focus. Escape returns from details. Do not make the user wait for animations. Test pointer input only where firmware supports it.
- Keep recovery, older kernels, firmware setup and power controls reachable from More options. Never conceal the only known working entry.
- Provide a text layout, larger type, high contrast and reduced motion. Avoid tiny text and blurred labels. Respect localization and right-to-left languages.
- Desktop prototype target: subtle 4-degree tilt, independent reflections and 180 ms transitions. No continuous movement when idle. GRUB fallback uses a static background, icons and a highlighted vertical list. Firmware animation requires a separate tested renderer.

## After sign-in

The dashboard leads with “Next restart” and the actual default. Show a separate “Start once” action. Below, list system health, time, wireless, backups and recovery. Each action explains what changes, whether administrator approval is needed, when it takes effect and how to undo it.

Example: “Windows now starts first. Ubuntu’s boot file is still present. Try Ubuntu once before changing your default.” Only show this message after verifying both claims.

A status is one of Ready, Needs attention, Unknown or Unsupported. Show the last check time. A requested change remains Pending until independently verified. A previous failure must remain visible after restart.

## Demo library

Use fictional disks and no system writes. Demonstrate a first dual boot, adding a third system, a missing external drive, an update that reordered entries, a clock mismatch, an unavailable speaker and recovery from a bad theme. Each demo must show the before state, one action, the result and how to reverse it. Label all simulations clearly.
