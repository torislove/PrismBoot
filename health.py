"""Read-only boot, firmware, clock, theme, and update health probes."""
from __future__ import annotations

import hashlib
import os
import re
import subprocess
from pathlib import Path
from typing import Dict, Optional

from prism_core import load_manifest, load_state_with_fallback


def _read(*cmd: str) -> str:
    try:
        p = subprocess.run(cmd, timeout=4, capture_output=True, text=True, env=dict(os.environ, LC_ALL='C'))
        return p.stdout.strip() if p.returncode == 0 else ''
    except (OSError, subprocess.TimeoutExpired):
        return ''


def boot_status(env: Path = Path('/boot/grub/grubenv')) -> str:
    try:
        raw = env.read_bytes().decode('ascii', 'ignore').splitlines()
        fields = dict(
            line.split('=', 1)
            for line in raw
            if line.startswith(('prism_left=', 'prism_os=', 'prism_skip_once=', 'recordfail=', 'next_entry='))
        )
    except OSError:
        return 'GRUB state unavailable'
    if fields.get('recordfail') == '1' or fields.get('next_entry'):
        return 'Recovery or one-time override'
    if fields.get('prism_skip_once') == '1':
        return 'Direct Ubuntu trial queued (skip GRUB once)'
    n = fields.get('prism_left', '0')
    if n == '0':
        return 'Normal menu · no override'
    osname = fields.get('prism_os')
    if n not in ('1', '2', '3') or osname not in ('windows', 'ubuntu', 'linux'):
        return 'Unknown override'
    return f'{osname.title()} · {n} GRUB visits left'


def updates(root: Path = Path('/')) -> str:
    if (root / 'system-update').is_symlink() or (root / 'system-update').exists():
        return 'Offline update scheduled'
    if (root / 'run/reboot-required').exists():
        return 'Linux requests a restart'
    return 'No Linux restart flag'


def installed(
    hook: Path = Path('/etc/grub.d/98_prism_maintenance'),
    ref: Optional[Path] = None,
) -> str:
    if ref is None:
        ref = Path(__file__).with_name('maintenance.grub')
    try:
        if not hook.exists():
            return 'GRUB without PrismBoot controls'
        data = hook.read_bytes()
        if data.endswith(ref.read_bytes()):
            return 'GRUB maintenance enabled'
        if b'# PrismBoot maintenance v1' in data:
            return 'Older PrismBoot maintenance script'
        return 'Unknown maintenance script'
    except OSError:
        return 'Unverified'


def theme_status(
    theme_dir: Path = Path('/boot/grub/themes/dual-glass'),
    theme_opt: Path = Path('/etc/default/grub.d/zz-prism-theme.cfg'),
) -> str:
    if theme_opt.exists() and (theme_dir / 'theme.txt').is_file():
        return 'dual-glass theme active'
    if (theme_dir / 'theme.txt').is_file():
        return 'dual-glass theme present (inactive)'
    return 'Standard GRUB appearance'


def direct_status(
    opt: Path = Path('/etc/default/grub.d/zzz-prism-direct.cfg'),
    hook: Path = Path('/etc/grub.d/99_prism_trial'),
    legacy_opt: Path = Path('/etc/default/grub.d/zz-prism-direct.cfg'),
) -> str:
    if opt.exists():
        return 'Direct PrismBoot policy active'
    if legacy_opt.exists():
        return 'Legacy direct policy (click Make Default to upgrade)'
    if hook.exists():
        return 'One-shot GRUB skip hook present'
    return 'Standard GRUB startup'


def efi_status(esp: Path = Path('/boot/efi'), root: Optional[Path] = None) -> str:
    candidates = [esp / 'EFI/PrismBoot/Prism.efi', esp / 'EFI/PrismBootTest/Prism.efi']
    found = next((p for p in candidates if p.is_file()), None)
    if found is None:
        return 'Not installed on ESP'
    try:
        manifest = load_manifest(root)
        digest = hashlib.sha256(found.read_bytes()).hexdigest()
        if digest == manifest.get('sha256'):
            return f"Verified ({found.parent.name})"
        if digest in manifest.get('legacy_sha256', ()):
            return f"Legacy build ({found.parent.name})"
        return f"Custom/unverified ({found.parent.name})"
    except (OSError, ValueError, KeyError):
        return 'Unreadable (permission needed)'


def secure_boot_status() -> str:
    out = _read('mokutil', '--sb-state')
    if 'SecureBoot enabled' in out:
        return 'Enabled'
    if 'SecureBoot disabled' in out:
        return 'Disabled'
    return 'Unknown'


def rtc_mode() -> str:
    out = _read('timedatectl', 'show', '-p', 'LocalRTC', '--value')
    if out == 'no':
        return 'UTC (recommended)'
    if out == 'yes':
        return 'Local time (may drift with Windows)'
    return 'Unknown'


def esp_free_mb(esp: Path = Path('/boot/efi')) -> Optional[float]:
    try:
        st = os.statvfs(esp)
        return round((st.f_bavail * st.f_frsize) / (1024 * 1024), 1)
    except OSError:
        return None


def update_session_status(esp: Path = Path('/boot/efi')) -> Dict[str, object]:
    for rel in ('EFI/PrismBoot/state.bin', 'EFI/PrismBootTest/state.bin'):
        state_path = esp / rel
        if state_path.exists() or state_path.with_suffix('.bak').exists():
            state, source = load_state_with_fallback(state_path)
            if state is None:
                return {'source': source, 'summary': 'Update session corrupt — recovery paused'}
            d = state.to_dict()
            d['source'] = source
            if state.active:
                d['summary'] = f"{state.os_name.title()} · {state.attempts_left} auto-boots left"
            elif d['recovery_paused']:
                d['summary'] = 'Paused for recovery'
            elif d['complete']:
                d['summary'] = f"{state.os_name.title()} update complete"
            else:
                d['summary'] = 'Idle'
            return d
    return {'source': 'absent', 'summary': 'No active session'}


def sanitize_report(data: Dict[str, object]) -> Dict[str, object]:
    """Return a diagnostic snapshot stripped of sensitive/identifying details."""
    safe_entries = [
        {
            'label': e.get('label', ''),
            'active': bool(e.get('active')),
            'verified': bool(e.get('verified')),
            'current': bool(e.get('current')),
            'first': bool(e.get('first')),
            'once': bool(e.get('once')),
        }
        for e in (data.get('entries') or [])  # type: ignore[union-attr]
        if isinstance(e, dict)
    ]
    return {
        'entries': safe_entries,
        'sync': data.get('sync', 'Unknown'),
        'rtc_mode': data.get('rtc_mode', 'Unknown'),
        'secure_boot': data.get('secure_boot', 'Unknown'),
        'theme': data.get('theme', 'Unknown'),
        'maintenance': data.get('maintenance', 'Unknown'),
        'direct': data.get('direct', 'Unknown'),
        'efi_status': data.get('efi_status', 'Unknown'),
        'esp_free_mb': data.get('esp_free_mb'),
        'boot': data.get('boot', 'Unknown'),
        'updates': data.get('updates', 'Unknown'),
        'session': (data.get('session') or {}).get('summary', 'No active session') if isinstance(data.get('session'), dict) else 'No active session',
    }
