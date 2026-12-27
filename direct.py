"""Direct UEFI startup for an already installed PrismBoot image."""
from __future__ import annotations

import hashlib
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from prism_core import load_manifest

ESP = Path('/boot/efi')
EFI = ESP / 'EFI/PrismBootTest/Prism.efi'
CFG = Path('/boot/grub/grub.cfg')
OPT = Path('/etc/default/grub.d/zz-prism-direct.cfg')
POLICY = b'# PrismBoot direct v1\nGRUB_DEFAULT=0\nGRUB_TIMEOUT_STYLE=hidden\nGRUB_TIMEOUT=2\nGRUB_RECORDFAIL_TIMEOUT=-1\n'
HOOK = Path('/etc/grub.d/99_prism_trial')
SCRIPT = b'#!/bin/sh\nexec tail -n +3 "$0"\n' + Path(__file__).with_name('trial.grub').read_bytes()

_MANIFEST = load_manifest(Path(__file__).resolve().parent)
DIGEST = str(_MANIFEST['sha256'])
LEGACY_DIGESTS = tuple(str(h) for h in _MANIFEST.get('legacy_sha256', ()))


def run(*args: str) -> str:
    return subprocess.run(args, check=True, stdout=subprocess.PIPE, text=True).stdout.strip()


def require(ok: object, message: str) -> None:
    if not ok:
        raise RuntimeError(message)


def parse(text: str, uuid: str):
    fields = dict(re.findall(r'^(BootCurrent|BootNext|BootOrder): ([0-9A-F,]+)', text, re.M))
    raw_order = fields.get('BootOrder', '')
    order = [x for x in raw_order.split(',') if x]
    require(bool(order) and all(re.fullmatch('[0-9A-F]{4}', n) for n in order), 'Unknown firmware order')
    matches = [
        line[4:8]
        for line in text.splitlines()
        if re.match(r'^Boot[0-9A-F]{4}\* PrismBoot\s', line)
        and uuid.lower() in line.lower()
        and (r'\efi\prismboottest\prism.efi' in line.lower() or r'\efi\prismboot\prism.efi' in line.lower())
    ]
    require(len(matches) <= 1, 'Duplicate PrismBoot entries. Check firmware first.')
    return order, fields.get('BootCurrent'), fields.get('BootNext'), next(iter(matches), None)


def reorder(order, key, enable: bool):
    rest = [n for n in order if n != key]
    require(rest, 'No fallback boot option')
    return ([key] if enable else []) + rest


def has_windows_fallback(config_text: str) -> bool:
    return (
        'windows-choice' in config_text
        or 'bootmgfw.efi' in config_text.lower()
        or bool(re.search(r"^menuentry ['\"].*Windows", config_text, re.M | re.I))
    )


def first_entry_is_ubuntu(config_text: str) -> bool:
    """True if first GRUB menuentry is a Linux distro entry (Ubuntu, Fedora, Debian, Arch, etc.)."""
    first = next((s for s in config_text.splitlines() if s.startswith('menuentry ')), '')
    return bool(re.search(r'ubuntu|debian|fedora|arch|mint|opensuse|suse|manjaro|pop!_os|nixos|rocky|alma|gentoo|kali|elementary|linux', first, re.I))


def main(action: str) -> None:
    quick = action == 'quick'
    if quick:
        action = 'trial'
    require(action in ('trial', 'enable', 'undo'), 'Unknown action')
    require(os.geteuid() == 0, 'Ubuntu administrator approval required.')
    os.environ.update(PATH='/usr/sbin:/usr/bin:/sbin:/bin', LC_ALL='C')
    dev = run('findmnt', '-no', 'SOURCE', '-M', str(ESP))
    parent, part, uuid = run('lsblk', '-no', 'PKNAME,PARTN,PARTUUID', dev).split()

    def state():
        return parse(run('efibootmgr'), uuid)

    order, current, pending, key = state()
    if HOOK.exists():
        require(HOOK.read_bytes() == SCRIPT, 'Unknown trial hook. No changes made.')
    if quick:
        require(key not in order, 'Restore GRUB first before a direct trial.')
        require(first_entry_is_ubuntu(CFG.read_text()), 'Ubuntu must be first')
    # Detect any Linux EFI loader instead of assuming Ubuntu-only
    if action != 'undo':
        require(not pending, 'Existing one-time boot request. Finish it first.')
        require('SecureBoot disabled' in run('mokutil', '--sb-state'), 'Unsigned firmware unsupported here.')
        linux_loaders = (
            'ubuntu/shimx64.efi', 'ubuntu/grubx64.efi',
            'fedora/shimx64.efi', 'debian/shimx64.efi',
            'arch/grubx64.efi', 'linuxmint/shimx64.efi',
            'opensuse/shimx64.efi', 'Manjaro/grubx64.efi',
            'systemd/systemd-bootx64.efi',
        )
        require(any((ESP / 'EFI' / f).is_file() for f in linux_loaders), 'No supported Linux EFI loader found on ESP')
        require((ESP / 'EFI/Microsoft/Boot/bootmgfw.efi').is_file(), 'Missing Microsoft/Boot/bootmgfw.efi')
        require(
            not re.search(r'^(recordfail|next_entry|prism_left)=[^0\n]', run('grub-editenv', '-', 'list'), re.M),
            'Pending boot override or recovery',
        )
        prior = EFI.read_bytes() if EFI.exists() else None
        if action == 'trial' and (prior is None or hashlib.sha256(prior).hexdigest() in LEGACY_DIGESTS):
            require(key not in order, 'Restore normal startup before testing a new image')
            image = (Path(__file__).parent / 'firmware/target/Prism.efi').read_bytes()
            require(hashlib.sha256(image).hexdigest() == DIGEST, 'Replacement failed integrity check')
            EFI.parent.mkdir(parents=True, exist_ok=True)
            folder = Path(tempfile.mkdtemp(prefix='prism-image-', dir='/var/backups'))
            if prior is not None:
                (folder / 'previous.efi').write_bytes(prior)
            with tempfile.NamedTemporaryFile(dir=EFI.parent, delete=False) as tmp:
                tmp.write(image)
                tmp.flush()
                os.fsync(tmp.fileno())
            candidate = Path(tmp.name)
            require(candidate.read_bytes() == image, 'Copy failed')
            candidate.replace(EFI)
            os.sync()
        require(hashlib.sha256(EFI.read_bytes()).hexdigest() == DIGEST, 'Unexpected PrismBoot image')

    if action == 'trial':
        if not key:
            run('efibootmgr', '-C', '-d', '/dev/' + parent, '-p', part, '-L', 'PrismBoot', '-l', r'\EFI\PrismBootTest\Prism.efi')
            now, _, _, key = state()
            require(key and now == order, 'Firmware entry not verified. Check firmware order.')
        created = False
        backup = None
        try:
            if quick:
                if not HOOK.exists():
                    backup = Path(tempfile.mkdtemp(prefix='prism-trial-', dir='/var/backups')) / 'grub.cfg'
                    backup.write_bytes(CFG.read_bytes())
                    with HOOK.open('xb') as hook:
                        created = True
                        hook.write(SCRIPT)
                    HOOK.chmod(0o755)
                    run('update-grub')
                run('grub-script-check', str(CFG))
                config = CFG.read_text()
                require(
                    'save_env prism_skip_once' in config
                    and has_windows_fallback(config)
                    and first_entry_is_ubuntu(config),
                    'Trial configuration failed verification',
                )
                run('grub-editenv', '-', 'set', 'prism_skip_once=1')
            elif HOOK.exists():
                run('grub-editenv', '-', 'unset', 'prism_skip_once')
            run('efibootmgr', '-n', key)
            require(state()[2] == key, 'One-time boot not verified')
        except Exception:
            if created:
                HOOK.unlink(missing_ok=True)
                if backup is not None and backup.exists():
                    CFG.write_bytes(backup.read_bytes())
            if quick:
                run('grub-editenv', '-', 'unset', 'prism_skip_once')
            raise
        if quick:
            print('Next restart only. Choose Ubuntu. Hold Shift for GRUB. Recovery may still show the menu.')
            return
        print('Next restart only: PrismBoot. Choose Ubuntu, then Ubuntu in GRUB. Keep GRUB first until both operating systems have passed separate trials.')
        return

    if action == 'enable':
        require(key and key == current, 'Choose Try PrismBoot once and boot Ubuntu through it first.')
        require(first_entry_is_ubuntu(CFG.read_text()), 'Ubuntu must be the first GRUB entry')
    if OPT.exists():
        require(OPT.read_bytes() == POLICY, 'Unexpected configuration. No changes made.')
    new = reorder(order, key, action == 'enable')
    backup = Path(tempfile.mkdtemp(prefix='prism-direct-', dir='/var/backups'))
    (backup / 'order').write_text(','.join(order))
    (backup / 'grub.cfg').write_bytes(CFG.read_bytes())
    before = OPT.read_bytes() if OPT.exists() else None
    env_before = run('grub-editenv', '-', 'list')
    had_skip_once = bool(re.search(r'^prism_skip_once=1$', env_before, re.M))
    changed = False
    had_hook = HOOK.exists()
    try:
        if had_hook:
            HOOK.unlink()
            run('grub-editenv', '-', 'unset', 'prism_skip_once')
        if action == 'enable':
            OPT.write_bytes(POLICY)
        else:
            OPT.unlink(missing_ok=True)
        run('update-grub')
        run('grub-script-check', str(CFG))
        generated = CFG.read_text()
        require(has_windows_fallback(generated) and first_entry_is_ubuntu(generated), 'Missing fallback entries')
        if action == 'enable':
            require('set timeout_style=hidden' in generated and 'set timeout=2\n' in generated, 'Hidden menu not verified')
        if new != order:
            changed = True
            run('efibootmgr', '-o', ','.join(new))
        require(state()[0] == new, 'Boot order not verified')
        if action == 'undo':
            if key and pending == key:
                run('efibootmgr', '-N')
            run('grub-editenv', '-', 'unset', 'prism_left', 'prism_os', 'prism_skip_once', 'prism_win_entry')
    except Exception:
        if had_hook and not HOOK.exists():
            HOOK.write_bytes(SCRIPT)
            HOOK.chmod(0o755)
        if had_skip_once:
            try:
                run('grub-editenv', '-', 'set', 'prism_skip_once=1')
            except Exception:
                pass
        if before is None:
            OPT.unlink(missing_ok=True)
        else:
            OPT.write_bytes(before)
        CFG.write_bytes((backup / 'grub.cfg').read_bytes())
        if changed:
            run('efibootmgr', '-o', ','.join(order))
        raise
    print(
        ('PrismBoot first. Hold Shift during Ubuntu handoff for GRUB.' if action == 'enable' else 'Normal boot menu restored.')
        + ' Backup: '
        + str(backup)
    )


if __name__ == '__main__':
    try:
        main(sys.argv[1])
    except Exception as e:
        sys.exit(str(e))
