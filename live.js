const $=id=>document.getElementById(id), area=document.querySelector('section')
let previous='',idx=0
const ICON_MAP=[
 ['windows','windows'],
 ['ubuntu','ubuntu'],
 ['fedora','fedora'],
 ['debian','debian'],
 ['mint','linuxmint'],
 ['opensuse','opensuse'],
 ['suse','opensuse'],
 ['arch','arch'],
 ['manjaro','manjaro'],
 ['pop','pop'],
 ['nixos','nixos'],
 ['kali','kali'],
 ['elementary','elementary'],
 ['rocky','rocky'],
 ['alma','almalinux'],
 ['gentoo','gentoo'],
 ['prismboot','efi'],
 ['linux','linux']
]
function iconFor(label){
 const l=String(label||'').toLowerCase()
 for(const [kw,icon] of ICON_MAP){if(l.includes(kw))return icon}
 return 'linux'
}
function node(p,tag,t){let e=document.createElement(tag);e.textContent=t;p.append(e);return e}
function select(i){
 const cards=[...area.children];if(!cards[i])return
 idx=i;cards.forEach((c,j)=>c.setAttribute('aria-pressed',i===j))
 $('choice').textContent=cards[i].title
}
async function refresh(){
 try{
  const s=await (await fetch('/status')).json()
  if(!s.entries)return
  if(Date.now()/1000-s.time>45)throw Error()
  const current=s.entries.find(e=>e.current),next=s.entries.find(e=>e.once)||s.entries.find(e=>e.first)
  const name=e=>e.label.replace(' Boot Manager','').replace(/^ubuntu$/i,'Ubuntu')
  $('headline').textContent=current?'Running '+name(current):(s.distro||'Firmware overview')
  const isGrubFirst=next&&/ubuntu|fedora|debian|arch|mint|suse|manjaro|rocky|alma|gentoo|kali|elementary/i.test(next.label)
  $('detail').textContent=next?'Firmware starts '+name(next)+' first'+(next.once?' on the next restart.':'.')+(isGrubFirst?' GRUB then controls the menu.':''):'Boot priority unavailable'
  if(previous!==JSON.stringify(s.entries)){
   previous=JSON.stringify(s.entries);area.replaceChildren()
   s.entries.forEach((e,i)=>{
    const b=node(area,'button',''),icon=iconFor(e.label)
    const img=node(b,'img','');img.src='/icons/'+icon+'.png';img.alt=''
    b.style.setProperty('--t',icon==='windows'?'#218aff68':icon==='efi'?'#38bdf868':'#ee784658')
    node(b,'b',name(e));node(b,'span',e.current?'Active now':e.verified?'Boot file found':'Unverified')
    b.title=name(e)+' · UEFI '+e.id+' · '+(e.verified?'Boot file found':'File could not be verified')+(e.active?'':' · Disabled')
    b.onclick=()=>select(i)
   })
   select(0);if(!s.entries.length)$('choice').textContent='No readable UEFI entries. No changes made.'
  }
  const esp=typeof s.esp_free_mb==='number'?`${s.esp_free_mb} MB free`:'Unknown'
  const session=s.session&&s.session.summary?s.session.summary:'No active session'
  const rows=[
   ['System',s.distro||'Linux'],
   ['Local time',s.clock],
   ['Network time',s.sync],
   ['RTC clock mode',s.rtc_mode||'Unknown'],
   ['Secure Boot',s.secure_boot||'Unknown'],
   ['Wi-Fi',s.wifi],
   ['Bluetooth',s.bluetooth],
   ['Update service',s.update_service||'Manual / inactive'],
   ['GRUB theme',s.theme||'Unknown'],
   ['GRUB controls',s.maintenance||'Unknown'],
   ['Startup policy',s.boot],
   ['Direct UEFI mode',s.direct||'Unknown'],
   ['PrismBoot EFI',s.efi_status||'Unknown'],
   ['ESP free space',esp],
   ['Update session',session]
  ]
  $('health').replaceChildren()
  for(const [label,value] of rows){
   const block=node($('health'),'div','')
   if(/corrupt|drift|Not synced|Paused/i.test(String(value)))block.className='warn'
   node(block,'small',label);node(block,'div',value)
  }
  $('stamp').textContent=s.updates+' · Checked '+new Date(s.time*1000).toLocaleTimeString()+' · Read-only dashboard'
 }catch{$('headline').textContent='Live check unavailable';$('detail').textContent='Previous readings may be stale.'}
}
document.onkeydown=e=>{if(area.children.length&&['ArrowLeft','ArrowRight'].includes(e.key)){select((idx+area.children.length+(e.key==='ArrowLeft'?-1:1))%area.children.length);area.children[idx].focus()}}
$('refresh').onclick=refresh;refresh();setInterval(refresh,5000)
