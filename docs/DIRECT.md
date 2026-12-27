# Experimental direct startup

On an already prepared x86-64 Ubuntu system, run direct.sh from the local desktop. This is not a universal installer. It checks the exact installed test image hash, the mounted EFI system partition, Ubuntu shim and Windows loader on that partition. Secure Boot systems are unsupported by this unsigned prototype. Keep firmware recovery and BitLocker recovery information accessible.

Try once creates a separate UEFI entry if needed and sets BootNext. Firmware consumes that request once. Select Ubuntu and then Ubuntu in the normal menu. Only after the current firmware entry verifies as PrismBoot can you select Make PrismBoot first. That moves the entry to the front and hides GRUB for two seconds. Ubuntu still needs GRUB to load its kernel. Windows goes through its own boot manager. Normal GRUB maintenance counts cannot automate Windows updates when Windows starts directly.

Restore normal GRUB startup removes the hidden-menu override and removes PrismBoot from the preferred order. The independent EFI files and fallback entries stay available. If startup fails, use firmware boot selection to choose ubuntu or Windows Boot Manager. This path has not been validated on physical hardware. No vendor file should be removed.
