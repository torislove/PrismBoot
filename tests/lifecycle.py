"""Simulated firmware and disk tests for direct.py. Never invokes real boot tools."""
import hashlib
import sys
import tempfile
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import direct as d

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    d.ESP = root
    d.EFI = root / 'EFI/PrismBoot/Prism.efi'
    d.LEGACY_EFI = root / 'EFI/PrismBootTest/Prism.efi'
    d.OPT = root / 'settings'
    d.HOOK = root / 'hook'
    d.CFG = root / 'grub.cfg'
    d.CFG.write_text('set timeout_style=hidden\nset timeout=0\n')

    fake_img = (Path(__file__).resolve().parents[1] / 'firmware/target/Prism.efi').read_bytes()
    assert hashlib.sha256(fake_img).hexdigest() == d.DIGEST

    state = dict(order='0004,0000', current='0004', pending='', entry='')

    def run(*args):
        if args == ('efibootmgr',):
            return (
                'BootCurrent: {current}\nBootOrder: {order}\nBootNext: {pending}\n'
                'Boot0000* Windows Boot Manager HD(1,GPT,disk,0,1)/\\EFI\\Microsoft\\Boot\\bootmgfw.efi\n'
                'Boot0004* ubuntu HD(1,GPT,disk,0,1)/\\EFI\\ubuntu\\shimx64.efi\n'
                '{entry}'
            ).format(**state)
        if args[0] == 'efibootmgr':
            if args[1] == '-C':
                state['entry'] = r'Boot0001* PrismBoot HD(1,GPT,disk,0,1)/\EFI\PrismBoot\Prism.efi'
            elif args[1] == '-n':
                state['pending'] = args[2]
            elif args[1] == '-N':
                state['pending'] = ''
            elif args[1] == '-o':
                state['order'] = args[2]
            else:
                raise AssertionError(args)
            return ''
        return {'findmnt': 'dev', 'lsblk': 'sda 1 disk', 'mokutil': 'SecureBoot disabled', 'grub-editenv': '', 'update-grub': ''}[args[0]]

    with patch.object(d, 'run', run), patch.object(d.os, 'geteuid', return_value=0), patch.object(d.os, 'sync'), patch('shutil.which', return_value=None):
        d.main('trial')
        assert d.EFI.exists() and state['pending'] == '0001' and state['order'] == '0004,0000'
        d.main('enable')
        assert state['order'] == '0001,0004,0000'
        d.main('once-win')
        assert state['pending'] == '0000'
        d.main('once-lin')
        assert state['pending'] == '0004'
        d.main('undo')
        assert state['order'] == '0004,0000'

print('Trial, enable, one-time boot, and undo passed')
