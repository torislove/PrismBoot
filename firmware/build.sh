#!/bin/bash
set -eu
cd "$(dirname "$0")"
p=${EFI_PREFIX:-/usr}
python3 art.py
cd target
ld -r -b binary art.bin -o art.o
gcc -I"$p/include/efi" -I"$p/include/efi/x86_64" -DGNU_EFI_USE_MS_ABI -fpic -fshort-wchar -ffreestanding -fno-stack-protector -mno-red-zone -O2 -c ../main.c -o main.o
ld -nostdlib -znocombreloc -T "$p/lib/elf_x86_64_efi.lds" -shared -Bsymbolic "$p/lib/crt0-efi-x86_64.o" main.o art.o -L"$p/lib" -lefi -lgnuefi -o prism.so
objcopy -j .text -j .rodata -j .sdata -j .data -j .dynamic -j .dynsym -j .rel -j .rela -j .reloc -O pei-x86-64 --subsystem efi-app prism.so Prism.efi
file Prism.efi
strings -el Prism.efi | grep -Fq '\EFI\ubuntu\shimx64.efi'
strings -el Prism.efi | grep -Fq '\EFI\Microsoft\Boot\bootmgfw.efi'
strings -el Prism.efi | grep -Fq 'Arrows: choose'
