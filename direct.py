"""Direct UEFI startup for an already installed PrismBoot test image."""
import hashlib,os,re,subprocess,sys,tempfile
from pathlib import Path
ESP=Path('/boot/efi')
EFI=ESP/'EFI/PrismBootTest/Prism.efi'
CFG=Path('/boot/grub/grub.cfg')
OPT=Path('/etc/default/grub.d/zz-prism-direct.cfg')
POLICY=b'# PrismBoot direct v1\nGRUB_DEFAULT=0\nGRUB_TIMEOUT_STYLE=hidden\nGRUB_TIMEOUT=2\nGRUB_RECORDFAIL_TIMEOUT=-1\n'
DIGEST='da0dea3c90d0cda7d9cec3fd8d948aee5583f601a237e1d4d2a9c45deea9fa3c'
OLD='1d6241cc68e061b7262ab50dfbba93f649ff5e670a81e76162a02cc110a34ef5'
def run(*args):
    return subprocess.run(args,check=True,stdout=subprocess.PIPE,text=True).stdout.strip()
def require(ok,message):
    if not ok:raise RuntimeError(message)
def parse(text,uuid):
    fields=dict(re.findall(r'^(BootCurrent|BootNext|BootOrder): ([0-9A-F,]+)',text,re.M))
    order=fields.get('BootOrder','').split(',')
    require(all(re.fullmatch('[0-9A-F]{4}',n) for n in order),'Unknown firmware order')
    matches=[line[4:8] for line in text.splitlines() if re.match(r'^Boot[0-9A-F]{4}\* PrismBoot\s',line) and uuid.lower() in line.lower() and r'\efi\prismboottest\prism.efi' in line.lower()]
    require(len(matches)<=1,'Duplicate PrismBoot entries. Check firmware first.')
    return order,fields.get('BootCurrent'),fields.get('BootNext'),next(iter(matches),None)
def reorder(order,key,enable):
    rest=[n for n in order if n!=key]
    require(rest,'No fallback boot option')
    return ([key] if enable else [])+rest
def main(action):
    require(action in ('trial','enable','undo'),'Unknown action')
    require(os.geteuid()==0,'Ubuntu administrator approval required.')
    os.environ.update(PATH='/usr/sbin:/usr/bin:/sbin:/bin',LC_ALL='C')
    dev=run('findmnt','-no','SOURCE','-M',str(ESP))
    parent,part,uuid=run('lsblk','-no','PKNAME,PARTN,PARTUUID',dev).split()
    def state():return parse(run('efibootmgr'),uuid)
    order,current,pending,key=state()
    if action!='undo':
        require(not pending,'Existing one-time boot request. Finish it first.')
        require('SecureBoot disabled' in run('mokutil','--sb-state'),'Unsigned firmware unsupported here.')
        prior=EFI.read_bytes()
        if action=='trial' and hashlib.sha256(prior).hexdigest()==OLD:
            require(key not in order,'Restore normal startup before testing a new image')
            image=(Path(__file__).parent/'firmware/target/Prism.efi').read_bytes()
            require(hashlib.sha256(image).hexdigest()==DIGEST,'Replacement failed integrity check')
            folder=Path(tempfile.mkdtemp(prefix='prism-image-',dir='/var/backups'))
            (folder/'previous.efi').write_bytes(prior)
            with tempfile.NamedTemporaryFile(dir=EFI.parent,delete=False) as tmp:
                tmp.write(image)
                tmp.flush()
                os.fsync(tmp.fileno())
            candidate=Path(tmp.name)
            require(candidate.read_bytes()==image,'Copy failed')
            candidate.replace(EFI)
            os.sync()
        require(hashlib.sha256(EFI.read_bytes()).hexdigest()==DIGEST,'Unexpected PrismBoot image')
        for f in ('ubuntu/shimx64.efi','Microsoft/Boot/bootmgfw.efi'):
            require((ESP/'EFI'/f).is_file(),'Missing '+f)
        require(not re.search(r'^(recordfail|next_entry|prism_left)=[^0\n]',run('grub-editenv','list'),re.M),'Pending boot override or recovery')
    if action=='trial':
        if not key:
            run('efibootmgr','-C','-d','/dev/'+parent,'-p',part,'-L','PrismBoot','-l',r'\EFI\PrismBootTest\Prism.efi')
            now,_,_,key=state()
            require(key and now==order,'Firmware entry not verified. Check firmware order.')
        run('efibootmgr','-n',key)
        require(state()[2]==key,'One-time boot not verified')
        print('Next restart only: PrismBoot. Choose Ubuntu, then Ubuntu in GRUB. After login choose Make PrismBoot first.')
        return
    if action=='enable':
        require(key and key==current,'Choose Try PrismBoot once and boot Ubuntu through it first.')
        require(next((s for s in CFG.read_text().splitlines() if s.startswith('menuentry ')), '').find('Ubuntu')>=0,'Ubuntu must be the first GRUB entry')
    if OPT.exists():require(OPT.read_bytes()==POLICY,'Unexpected configuration. No changes made.')
    new=reorder(order,key,action=='enable')
    backup=Path(tempfile.mkdtemp(prefix='prism-direct-',dir='/var/backups'))
    (backup/'order').write_text(','.join(order))
    (backup/'grub.cfg').write_bytes(CFG.read_bytes())
    before=OPT.read_bytes() if OPT.exists() else None
    changed=False
    try:
        if action=='enable':OPT.write_bytes(POLICY)
        else:OPT.unlink(missing_ok=True)
        run('update-grub')
        run('grub-script-check',str(CFG))
        generated=CFG.read_text()
        require('windows-choice' in generated and 'Ubuntu' in generated,'Missing fallback entries')
        if action=='enable':require('set timeout_style=hidden' in generated and 'set timeout=2\n' in generated,'Hidden menu not verified')
        if new!=order:
            changed=True
            run('efibootmgr','-o',','.join(new))
        require(state()[0]==new,'Boot order not verified')
        if action=='undo' and key and pending==key:run('efibootmgr','-N')
    except Exception:
        if before is None:OPT.unlink(missing_ok=True)
        else:OPT.write_bytes(before)
        CFG.write_bytes((backup/'grub.cfg').read_bytes())
        if changed:run('efibootmgr','-o',','.join(order))
        raise
    print(('PrismBoot first. Hold Shift during Ubuntu handoff for GRUB.' if action=='enable' else 'Normal boot menu restored.')+' Backup: '+str(backup))
if __name__=='__main__':
    try:main(sys.argv[1])
    except Exception as e:sys.exit(str(e))
