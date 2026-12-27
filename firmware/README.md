# Experimental x86-64 firmware prototype
Built with GNU EFI 4, GCC, binutils, Pillow and DejaVu Sans on Ubuntu. Run bash firmware/build.sh. Use only in a disposable QEMU / OVMF guest with a synthetic FAT volume. No physical installation is provided. Never overwrite an existing loader.

The GOP renderer needs at least 960 by 540. Arrow keys select a card. Enter attempts to load the existing Ubuntu shim or Windows boot manager on the same EFI system partition. Escape returns to firmware. The test guest contains neither OS. Card drawing and selection have been tested, OS handoff has not. The image is unsigned. It does not support update routing, extra disks or generic Linux discovery. The previous GRUB installation is independent.
