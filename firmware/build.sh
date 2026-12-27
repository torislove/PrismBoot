#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${EFI_PREFIX:-/usr}

if [[ ! -f "$p/include/efi/efi.h" || ! -f "$p/lib/crt0-efi-x86_64.o" ]]; then
  echo "gnu-efi headers/libraries not found under EFI_PREFIX=$p." >&2
  echo "Install with: sudo apt-get install gnu-efi" >&2
  exit 1
fi

python3 art.py
cd target
ld -r -b binary art.pak -o art.o
gcc -I"$p/include/efi" -I"$p/include/efi/x86_64" -I.. \
  -DGNU_EFI_USE_MS_ABI -fpic -fshort-wchar -ffreestanding \
  -fno-stack-protector -mno-red-zone -O2 -Wall -Wextra \
  -c ../main.c -o main.o
ld -nostdlib -znocombreloc -T "$p/lib/elf_x86_64_efi.lds" -shared -Bsymbolic \
  "$p/lib/crt0-efi-x86_64.o" main.o art.o -L"$p/lib" -lefi -lgnuefi -o prism.so
objcopy -j .text -j .rodata -j .sdata -j .data -j .dynamic -j .dynsym \
  -j .rel -j .rela -j .reloc -O pei-x86-64 --subsystem efi-app prism.so Prism.efi

size_bytes=$(stat -c%s Prism.efi)
max_bytes=2097152
echo "Built Prism.efi: $((size_bytes / 1024)) KB"
if (( size_bytes > max_bytes )); then
  echo "ERROR: Prism.efi exceeds 2 MB size budget ($size_bytes > $max_bytes)" >&2
  exit 1
fi

strings -el Prism.efi | grep -Fq 'PRISMBOOT'
strings Prism.efi | grep -Fq '\EFI\ubuntu\shimx64.efi'
strings Prism.efi | grep -Fq '\EFI\Microsoft\Boot\bootmgfw.efi'

sha=$(sha256sum Prism.efi | awk '{print $1}')
python3 - <<PY
import json
from pathlib import Path
mpath = Path("../manifest.json")
m = json.loads(mpath.read_text()) if mpath.exists() else {}
old = m.get("sha256")
legacy = list(m.get("legacy_sha256", []))
if old and old != "$sha" and old not in legacy:
    legacy.append(old)
m.update({
    "name": "PrismBoot",
    "version": "0.2.0-dev",
    "target": "x86_64-uefi",
    "sha256": "$sha",
    "size_bytes": $size_bytes,
    "legacy_sha256": legacy,
    "max_size_bytes": $max_bytes,
})
mpath.write_text(json.dumps(m, indent=2) + "\n")
print("Updated firmware/manifest.json:", "$sha")
PY
