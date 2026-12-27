"""Simulated firmware and disk. Never invokes boot tools."""
import sys,tempfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import direct as d
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    d.HOOK=root/'hook'
    d.ESP=root
    d.EFI=root/'EFI/PrismBootTest/Prism.efi'
    d.OPT=root/'settings'
    d.CFG=root/'grub.cfg'
    base="menuentry 'Ubuntu'\nmenuentry windows-choice\n"
    d.CFG.write_text(base)
    for path in ['EFI/ubuntu/shimx64.efi','EFI/Microsoft/Boot/bootmgfw.efi']:
        p=root/path;p.parent.mkdir(parents=True);p.touch()
    state=dict(order='0004,0000',current='0004',pending='',entry='',fail=False)
    def run(*args):
        if args==('efibootmgr',):
            return 'BootCurrent: {current}\nBootOrder: {order}\nBootNext: {pending}\n{entry}'.format(**state)
        if args[0]=='efibootmgr':
            if args[1]=='-C':state['entry']=r'Boot0001* PrismBoot HD(1,GPT,disk,0,1)/\EFI\PrismBootTest\Prism.efi'
            elif args[1]=='-n':state['pending']=args[2]
            elif args[1]=='-N':state['pending']=''
            elif args[1]=='-o':state['order']=args[2]
            else:raise AssertionError(args)
            return ''
        if args[0]=='update-grub':
            d.CFG.write_text(base+('save_env prism_skip_once' if d.HOOK.exists() else '')+('set timeout_style=hidden\nset timeout=2\n' if d.OPT.exists() else ''))
            if state['fail']:raise RuntimeError('test failure')
            return ''
        return {'findmnt':'dev','lsblk':'sda 1 disk','mokutil':'SecureBoot disabled','grub-script-check':'','grub-editenv':''}[args[0]]
    mkdir=tempfile.mkdtemp
    with patch.object(d,'run',run),patch.object(d.os,'geteuid',return_value=0),patch.object(d.os,'sync'),patch.object(tempfile,'mkdtemp',side_effect=lambda **kw:mkdir(dir=root)):
        d.main('trial')
        assert d.EFI.exists() and state['pending']=='0001' and state['order']=='0004,0000'
        d.main('undo')
        assert not state['pending']
        d.main('quick')
        assert d.HOOK.exists() and state['pending']=='0001'
        d.main('undo')
        assert not d.HOOK.exists() and d.CFG.read_text()==base
        state.update(current='0001',fail=True)
        try:d.main('enable')
        except RuntimeError as e:assert str(e)=='test failure'
        else:raise AssertionError()
        assert d.CFG.read_text()==base and not d.OPT.exists()
        state['fail']=False
        d.main('enable')
        assert state['order']=='0001,0004,0000'
        d.main('undo')
        assert state['order']=='0004,0000' and d.CFG.read_text()==base
print('Trial, cancellation, rollback and restore passed')
