const $=id=>document.getElementById(id)
let csrf=''

function showToast(msg,isErr=false){
 const t=$('toast')
 t.textContent=msg
 t.className='show'+(isErr?' err':'')
 clearTimeout(window._tt)
 window._tt=setTimeout(()=>{t.className=''},4500)
}
function showModal(title,body){
 $('modal-title').textContent=title
 $('modal-body').textContent=body
 $('modal-bg').classList.add('open')
}
$('modal-close').onclick=()=>$('modal-bg').classList.remove('open')
$('modal-bg').onclick=e=>{if(e.target===$('modal-bg'))$('modal-bg').classList.remove('open')}

const ICON_MAP=[
 ['windows','windows'],['ubuntu','ubuntu'],['fedora','fedora'],['debian','debian'],
 ['mint','linuxmint'],['opensuse','opensuse'],['suse','opensuse'],['arch','arch'],
 ['manjaro','manjaro'],['pop','pop'],['nixos','nixos'],['kali','kali'],
 ['elementary','elementary'],['rocky','rocky'],['alma','almalinux'],['gentoo','gentoo'],
 ['prismboot','efi'],['linux','linux']
]
function iconFor(label){
 const l=String(label||'').toLowerCase()
 for(const [kw,ic] of ICON_MAP)if(l.includes(kw))return ic
 return 'linux'
}
function el(tag,cls,text){
 const n=document.createElement(tag)
 if(cls)n.className=cls
 if(text!==undefined)n.textContent=text
 return n
}

async function loadStatus(){
 try{
  const s=await (await fetch('/status')).json()
  if(!s.entries)return
  const first=s.entries.find(e=>e.first)
  const nxt=s.entries.find(e=>e.once)||first
  const clean=e=>e.label.replace(' Boot Manager','').replace(/^ubuntu$/i,'Ubuntu')
  const prismFirst=first&&/prismboot/i.test(first.label)
  $('hero-title').textContent=prismFirst
    ?'PrismBoot 3D is your DEFAULT bootloader!'
    :`Default bootloader right now: ${first?clean(first):'Unknown'}`
  $('hero-sub').textContent=prismFirst
    ?'Every restart will show the 3D Liquid-Glass PrismBoot screen.'
    :'Click "Make PrismBoot Default" in Card 1 below to see the 3D Glass screen on every restart.'
  const hb=$('hero-badge')
  hb.textContent=prismFirst?'PRISMBOOT FIRST':'GRUB IS FIRST'
  hb.className='badge '+(prismFirst?'b-safe':'b-real')

  const row=$('os-row');row.replaceChildren()
  s.entries.forEach(e=>{
    const chip=el('div','os-chip'+(e.first?' first':''))
    const img=el('img');img.src='/icons/'+iconFor(e.label)+'.png';img.alt=''
    const info=el('div')
    info.append(el('b','',clean(e)))
    const tag=e.once?'Starts next (once)':e.first?'STARTS FIRST':e.current?'Booted this session':e.verified?'Ready':'Unverified'
    info.append(el('span','',tag))
    chip.append(img,info);row.append(chip)
  })

  const strip=$('stats-strip');strip.replaceChildren()
  const addPill=(label,cls='')=>strip.append(el('span','stat-pill'+(cls?' '+cls:''),label))
  if(s.browser_isolation)addPill(`Browsers: ${s.browser_isolation}`,'good')
  if(s.reconnect_service)addPill(`Auto-Reconnect: ${s.reconnect_service}`,s.reconnect_service==='Enabled'?'good':'')
  if(s.version)addPill(`Version: v${s.version}`)
  addPill(`Prism.efi: ${s.efi_status}`,/Verified/.test(s.efi_status)?'good':'warn')
  addPill(`GRUB Theme: ${s.theme}`,/active/.test(s.theme)?'good':'warn')
  addPill(`Secure Boot: ${s.secure_boot}`,s.secure_boot==='Disabled'?'good':'warn')
  addPill(`Clock: ${s.sync}`,s.sync==='Synced'?'good':'warn')
  addPill(`Wi-Fi: ${s.wifi}`,s.wifi==='Connected'?'good':'')
  addPill(`Bluetooth: ${s.bluetooth}`)
  if(typeof s.esp_free_mb==='number')addPill(`EFI Space: ${s.esp_free_mb} MB free`,s.esp_free_mb>50?'good':'warn')
 }catch{
  $('hero-title').textContent='Reconnecting to PrismBoot…'
 }
}

async function initToken(){
 try{
  const j=await (await fetch('/api/token')).json()
  csrf=j.token||''
 }catch{}
}

const CONFIRM_TEXT={
 'efi-enable':'Install the latest adaptive 60 Hz PrismBoot 3D Glass screen, put it FIRST in UEFI, and hide the duplicate Linux GRUB menu?\n(Hold Shift/Esc after selecting Linux for recovery GRUB. Windows & Linux stay safe.)',
 'clock-utc':'Set your Linux hardware clock to UTC (recommended for Windows + Linux dual boot so time stops drifting)?',
 'efi-trial':'Install the latest verified PrismBoot 3D Glass screen and try it ONCE on your next restart?',
 'efi-update':'Update the Prism.efi file on disk to the latest verified 3D Liquid-Glass build?',
 'once-win':'Restart into Windows ONE time on your next reboot?',
 'once-lin':'Restart into Linux ONE time on your next reboot?',
 'theme-default':'Install the Standard Glass GRUB theme with gfxterm graphics & visible wait menu?',
 'theme-4k':'Install the 4K Glass GRUB theme with gfxterm graphics & visible wait menu?',
 'theme-compact':'Install the Compact Glass GRUB theme with gfxterm graphics & visible wait menu?',
 'theme-hc':'Install the High Contrast GRUB theme with gfxterm graphics & visible wait menu?',
 'theme-restore':'Remove the PrismBoot GRUB theme and restore your previous look?',
 'timeout-wait':'Set GRUB to wait forever until you choose an OS?',
 'restore-grub':'Put standard GRUB back first in UEFI boot order? Windows and Linux will NOT be deleted.',
}

async function runAction(action,btn){
 if(CONFIRM_TEXT[action]&&!confirm(CONFIRM_TEXT[action]))return
 if(btn)btn.disabled=true
 try{
  if(!csrf)await initToken()
  const res=await fetch('/action',{
    method:'POST',
    headers:{'Content-Type':'application/json','X-Prism-CSRF':csrf},
    body:JSON.stringify({action})
  })
  const data=await res.json()
  if(data.modal_title && (data.output || !data.ok)){
    showModal(data.modal_title,data.output||data.message||'Done.')
  }else if(data.ok){
    showToast(data.message||'Done!')
  }else{
    showToast(data.message||'Action did not finish.',true)
  }
  setTimeout(loadStatus,600)
 }catch{
  showToast('Could not reach PrismBoot service.',true)
 }finally{
  if(btn)btn.disabled=false
 }
}

document.querySelectorAll('[data-act]').forEach(btn=>{
 btn.onclick=()=>runAction(btn.dataset.act,btn)
})
$('btn-refresh').onclick=()=>{loadStatus();showToast('Refreshed!')}
initToken()
loadStatus()
setInterval(loadStatus,5000)
