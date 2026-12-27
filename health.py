from pathlib import Path
def boot_status(env=Path('/boot/grub/grubenv')):
    try:
        fields=dict(line.split('=',1) for line in env.read_bytes().decode('ascii','ignore').splitlines() if line.startswith(('prism_left=','prism_os=','recordfail=','next_entry=')))
    except OSError:return 'GRUB state unavailable'
    if fields.get('recordfail')=='1' or fields.get('next_entry'):return 'Recovery or one-time override'
    n=fields.get('prism_left','0')
    if n=='0':return 'Normal menu · no override'
    osname=fields.get('prism_os')
    if n not in ('1','2','3') or osname not in ('windows','ubuntu'):return 'Unknown override'
    return f'{osname.title()} · {n} GRUB visits left'
def updates(root=Path('/')):
    if (root/'system-update').is_symlink() or (root/'system-update').exists():return 'Offline update scheduled'
    if (root/'run/reboot-required').exists():return 'Ubuntu requests a restart'
    return 'No Ubuntu restart flag'
def installed():
    try:
        path=Path(__file__).parent
        same=all((path/'theme'/f).read_bytes()==(Path('/boot/grub/themes/dual-glass')/f).read_bytes() for f in ('theme.txt','sky.png'))
        hook=Path('/etc/grub.d/98_prism_maintenance').read_bytes().endswith((path/'maintenance.grub').read_bytes())
        return 'Static GRUB theme + controls' if same and hook else 'Files differ'
    except OSError:return 'Unverified'
