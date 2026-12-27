"""Real, verified UEFI bootloader installer & switcher for PrismBoot.

Actions:
- trial     : Install latest Prism.efi, ensure UEFI entry, set BootNext (one-time test)
- enable    : Install latest Prism.efi, put PrismBoot FIRST in BootOrder, AND write
              zz-prism-direct.cfg so Ubuntu/Linux boots straight in (hold Shift for GRUB!)
- update    : Replace EFI binary with latest verified build from firmware/target/Prism.efi
- once-win  : Set BootNext to Windows Boot Manager (one-time restart into Windows)
- once-lin  : Set BootNext to first non-PrismBoot Linux entry
- undo      : Remove zz-prism-direct.cfg, restore visible GRUB, move PrismBoot off front
"""
from __future__ import annotations

import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from prism_core import load_manifest

ESP = Path('/boot/efi')
EFI = ESP / 'EFI/PrismBoot/Prism.efi'
LEGACY_EFI = ESP / 'EFI/PrismBootTest/Prism.efi'
def _detect_grub_cfg() -> Path:
    for cand in (Path('/boot/grub/grub.cfg'), Path('/boot/grub2/grub.cfg')):
        if cand.exists():
            return cand
    return Path('/boot/grub/grub.cfg')


CFG = _detect_grub_cfg()
OPT = Path('/etc/default/grub.d/zzz-prism-direct.cfg')
OLD_OPT = Path('/etc/default/grub.d/zz-prism-direct.cfg')
# Drop-in policy hiding GRUB's duplicate menu when PrismBoot is default.
# Shift / Esc always reveals recovery GRUB; recordfail shows GRUB for 5 s.
POLICY = (
    b'# PrismBoot direct v2\n'
    b'GRUB_DEFAULT=0\n'
    b'GRUB_TIMEOUT_STYLE=hidden\n'
    b'GRUB_TIMEOUT=0\n'
    b'GRUB_RECORDFAIL_TIMEOUT=5\n'
)
HOOK = Path('/etc/grub.d/99_prism_trial')

_MANIFEST = load_manifest(Path(__file__).resolve().parent)
DIGEST = str(_MANIFEST['sha256'])
LEGACY_DIGESTS = tuple(str(h) for h in _MANIFEST.get('legacy_sha256', ()))


def run(*args: str) -> str:
    return subprocess.run(args, check=True, stdout=subprocess.PIPE, text=True).stdout.strip()


def require(ok: object, message: str) -> None:
    if not ok:
        raise RuntimeError(message)


def _regen_grub() -> None:
    if shutil.which('update-grub'):
        run('update-grub')
    elif shutil.which('grub2-mkconfig'):
        run('grub2-mkconfig', '-o', str(CFG))
    elif shutil.which('grub-mkconfig'):
        run('grub-mkconfig', '-o', str(CFG))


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
        and (r'\efi\prismboot\prism.efi' in line.lower() or r'\efi\prismboottest\prism.efi' in line.lower())
    ]
    return order, fields.get('BootCurrent'), fields.get('BootNext'), next(iter(matches), None)


def reorder(order, key, enable: bool):
    rest = [n for n in order if n != key]
    require(rest, 'No fallback boot option')
    return ([key] if enable else []) + rest


def _install_image(target: Path) -> None:
    src = Path(__file__).resolve().parent / 'firmware/target/Prism.efi'
    require(src.is_file(), 'Missing firmware/target/Prism.efi — run bash firmware/build.sh first.')
    image = src.read_bytes()
    require(hashlib.sha256(image).hexdigest() == DIGEST, 'Built Prism.efi does not match manifest.json')
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.exists():
        try:
            folder = Path(tempfile.mkdtemp(prefix='prism-image-', dir='/var/backups'))
            (folder / 'previous.efi').write_bytes(target.read_bytes())
        except OSError:
            pass
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as tmp:
        tmp.write(image)
        tmp.flush()
        os.fsync(tmp.fileno())
    cand = Path(tmp.name)
    require(cand.read_bytes() == image, 'EFI copy verification failed')
    cand.replace(target)
    os.sync()


def _find_entry_by_pattern(raw: str, pattern: str) -> str | None:
    for line in raw.splitlines():
        if re.match(r'^Boot[0-9A-F]{4}\*\s', line) and re.search(pattern, line, re.I):
            return line[4:8]
    return None


THEME_MAP = {
    'set-theme-aurora': ('aurora', 'Aurora Glass'),
    'set-theme-cupertino': ('cupertino', 'Cupertino Pro'),
    'set-theme-glyph': ('glyph-matrix', 'Glyph Matrix 8-Bit'),
    'set-theme-chomp': ('chomp-arcade', 'Chomp Arcade'),
    'set-theme-nebula': ('nebula-warp', 'Nebula 3D Warp'),
}


def _write_theme_files(theme_slug: str) -> None:
    """Safely persist selected UEFI theme to theme.cfg and prism.conf (plus legacy dir if present)."""
    fixed = f'theme = {theme_slug:<12}\n'.encode('ascii')
    for d in (EFI.parent, LEGACY_EFI.parent):
        if not d.exists():
            continue
        tcfg = d / 'theme.cfg'
        tcfg.write_bytes(fixed)
        pconf = d / 'prism.conf'
        if pconf.exists():
            lines = pconf.read_text(encoding='utf-8', errors='ignore').splitlines()
            out = []
            replaced = False
            for ln in lines:
                if re.match(r'^\s*theme\s*=', ln, re.I):
                    out.append(f'theme = {theme_slug}')
                    replaced = True
                else:
                    out.append(ln)
            if not replaced:
                out.insert(0, f'theme = {theme_slug}')
            pconf.write_text('\n'.join(out) + '\n', encoding='utf-8')
        else:
            pconf.write_text(f'theme = {theme_slug}\n', encoding='utf-8')
    os.sync()


def main(action: str) -> None:
    require(
        action in ('trial', 'quick', 'enable', 'update', 'once-win', 'once-lin', 'undo', *THEME_MAP.keys()),
        f'Unknown action: {action}',
    )
    require(os.geteuid() == 0, 'Administrator approval required.')
    os.environ.update(PATH='/usr/sbin:/usr/bin:/sbin:/bin', LC_ALL='C')

    if action in THEME_MAP:
        slug, label = THEME_MAP[action]
        require(EFI.parent.exists() or LEGACY_EFI.parent.exists(), 'PrismBoot is not installed on /boot/efi yet. Click Make Default first.')
        # Auto-upgrade Prism.efi if outdated so new themes (Chomp Arcade, Nebula 3D Warp) always work immediately!
        src_efi = Path(__file__).resolve().parent / 'firmware/target/Prism.efi'
        upgraded = False
        if src_efi.is_file():
            for tgt in (EFI, LEGACY_EFI):
                if tgt.exists() and hashlib.sha256(tgt.read_bytes()).hexdigest() != DIGEST:
                    _install_image(tgt)
                    upgraded = True
        _write_theme_files(slug)
        chk = (EFI.parent / 'theme.cfg').read_text(encoding='ascii', errors='ignore') if (EFI.parent / 'theme.cfg').exists() else ''
        require(slug in chk, 'Theme verification failed after write.')
        note = ' (and upgraded Prism.efi to the latest build!)' if upgraded else ''
        print(f'Verified! Bootloader theme saved: {label} ({slug}){note} It will show on your next restart!')
        return

    dev = run('findmnt', '-no', 'SOURCE', '-M', str(ESP))
    parent, part, uuid = run('lsblk', '-no', 'PKNAME,PARTN,PARTUUID', dev).split()

    def state():
        raw = run('efibootmgr')
        return raw, parse(raw, uuid)

    raw_efi, (order, current, pending, key) = state()

    if action == 'once-win':
        win_id = _find_entry_by_pattern(raw_efi, r'Windows Boot Manager|bootmgfw\.efi')
        require(win_id, 'Windows Boot Manager UEFI entry not found.')
        run('efibootmgr', '-n', win_id)
        _, (_, _, chk, _) = state()
        require(chk == win_id, 'BootNext verification failed.')
        print(f'Verified! Next restart will boot Windows (UEFI {win_id}) once.')
        return

    if action == 'once-lin':
        lin_id = _find_entry_by_pattern(raw_efi, r'ubuntu|fedora|debian|arch|mint|opensuse|manjaro|shimx64\.efi')
        require(lin_id, 'Linux UEFI entry not found.')
        run('efibootmgr', '-n', lin_id)
        _, (_, _, chk, _) = state()
        require(chk == lin_id, 'BootNext verification failed.')
        print(f'Verified! Next restart will boot Linux (UEFI {lin_id}) once.')
        return

    if action == 'undo':
        new = reorder(order, key, False) if key else order
        if OPT.exists():
            OPT.unlink()
        if OLD_OPT.exists():
            OLD_OPT.unlink()
        if HOOK.exists():
            HOOK.unlink()
        run('grub-editenv', '-', 'unset', 'prism_left', 'prism_os', 'prism_skip_once', 'prism_win_entry')
        if new != order:
            run('efibootmgr', '-o', ','.join(new))
        if key and pending == key:
            run('efibootmgr', '-N')
        _regen_grub()
        _, (chk_order, _, _, _) = state()
        require(chk_order == new, 'BootOrder restore failed verification.')
        print('Verified! Standard visible GRUB boot restored as default.')
        return

    sb = run('mokutil', '--sb-state')
    require('SecureBoot disabled' in sb, 'Secure Boot is enabled. Sign Prism.efi with firmware/sign.sh first.')

    _install_image(EFI)
    if LEGACY_EFI.exists():
        _install_image(LEGACY_EFI)

    if action == 'update':
        print('Verified! Updated Prism.efi to the latest build.')
        return

    if not key:
        run('efibootmgr', '-C', '-d', '/dev/' + parent, '-p', part, '-L', 'PrismBoot', '-l', r'\EFI\PrismBoot\Prism.efi')
        _, (order, current, pending, key) = state()
        require(key, 'Failed to create PrismBoot UEFI entry.')

    if action in ('trial', 'quick'):
        run('efibootmgr', '-n', key)
        _, (_, _, chk, _) = state()
        require(chk == key, 'One-time BootNext verification failed.')
        print(f'Verified! Next restart ONLY will boot PrismBoot 3D Glass (UEFI {key}).')
        return

    if action == 'enable':
        # 1. Eliminate the double GRUB menu cleanly (hold Shift/Esc for recovery GRUB)
        old_opt = OPT.read_bytes() if OPT.exists() else None
        old_cfg = CFG.read_bytes() if CFG.exists() else None
        try:
            if HOOK.exists():
                HOOK.unlink()
            if OLD_OPT.exists():
                OLD_OPT.unlink()
            OPT.parent.mkdir(parents=True, exist_ok=True)
            OPT.write_bytes(POLICY)
            _regen_grub()
            if CFG.exists():
                cfg_txt = CFG.read_text(encoding='utf-8', errors='ignore')
                require('timeout_style=hidden' in cfg_txt, 'Hidden GRUB policy did not apply in grub.cfg.')
                require('PrismBoot animated test' not in cfg_txt, 'Stale PrismBoot animated test entry still present in grub.cfg.')
        except Exception:
            if old_opt is None:
                OPT.unlink(missing_ok=True)
            else:
                OPT.write_bytes(old_opt)
            if old_cfg is not None:
                CFG.write_bytes(old_cfg)
            raise

        # 2. Promote PrismBoot to FIRST in BootOrder and verify
        new = reorder(order, key, True)
        run('efibootmgr', '-o', ','.join(new))
        _, (chk_order, _, _, _) = state()
        require(chk_order[0] == key, 'Firmware did not keep PrismBoot first in BootOrder.')
        print(
            f'Verified! PrismBoot (UEFI {key}) is FIRST and duplicate GRUB menu is hidden '
            '(Linux boots straight in; hold Shift/Esc for recovery GRUB).'
        )
        return


if __name__ == '__main__':
    try:
        main(sys.argv[1])
    except Exception as e:
        sys.exit(str(e))
