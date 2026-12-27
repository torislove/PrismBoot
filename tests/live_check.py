import sys,tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import live
with tempfile.TemporaryDirectory() as t:
    root=Path(t)
    (root/'EFI').mkdir()
    (root/'EFI/test.efi').touch()
    raw=r"""BootCurrent: 0002
BootOrder: 0002,0001,0003
BootNext: 0003
Boot0001* Windows Boot Manager HD(1,GPT,disk,0,1)/\EFI\test.efi
Boot0002* ubuntu HD(1,GPT,disk,0,1)/\EFI\test.efi
Boot0003* Fedora HD(1,GPT,other,0,1)/\EFI\test.efi
Boot0004* USB BBS(1)
Boot0005* Unsafe HD(1,GPT,disk,0,1)/\..\test.efi"""
    a,b,c=live.inventory(raw,root,'disk')
    assert a['verified'] and a['current'] and a['first']
    assert b['verified'] and not b['current']
    assert c['once'] and not c['verified']
    assert live.inventory('') == []
    # Empty BootOrder should not raise IndexError
    assert live.inventory("BootOrder: \nBoot0001* Linux HD(1,GPT,disk,0,1)/File(\\EFI\\test.efi)", root, 'disk')[0]['verified']
    assert b'PrismBoot Live' in live.dashboard()
print('Inventory checks passed')
