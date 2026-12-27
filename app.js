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

function switchTab(name){
 document.querySelectorAll('.tab').forEach(b=>b.classList.toggle('active',b.dataset.tab===name))
 document.querySelectorAll('.pane').forEach(p=>p.classList.toggle('active',p.id==='pane-'+name))
 if(name==='bridge'){loadGitHub(false);loadCapsule()}
}
document.querySelectorAll('[data-tab]').forEach(b=>{b.onclick=()=>switchTab(b.dataset.tab)})
document.querySelectorAll('[data-goto]').forEach(b=>{b.onclick=()=>switchTab(b.dataset.goto)})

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
  if(s.version)$('app-title').textContent=`PrismBoot v${s.version}`
  if(!s.entries)return
  const first=s.entries.find(e=>e.first)
  const clean=e=>e.label.replace(' Boot Manager','').replace(/^ubuntu$/i,'Ubuntu')
  const prismFirst=first&&/prismboot/i.test(first.label)
  $('hero-title').textContent=prismFirst
    ?'PrismBoot 3D is your DEFAULT bootloader!'
    :`Default bootloader right now: ${first?clean(first):'Unknown'}`
  $('hero-sub').textContent=prismFirst
    ?'Every restart shows the animated India tricolor & 3D Liquid-Glass PrismBoot screen.'
    :'Click "Make Default" in Card 1 below to show PrismBoot on every restart.'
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
  if(s.boot_theme){
    const names={aurora:'Aurora Glass',cupertino:'Cupertino Pro','glyph-matrix':'Glyph 8-Bit','chomp-arcade':'Chomp Arcade','nebula-warp':'Nebula 3D Warp'}
    addPill(`Boot Theme: ${names[s.boot_theme]||s.boot_theme}`,'good')
    if(!window._themePickedByUser)highlightThemeCard(s.boot_theme)
  }
  addPill(`Prism.efi: ${s.efi_status}`,/Verified/.test(s.efi_status)?'good':'warn')
  addPill(`GRUB Theme: ${s.theme}`,/active/.test(s.theme)?'good':'warn')
  addPill(`Secure Boot: ${s.secure_boot}`,s.secure_boot==='Disabled'?'good':'warn')
  addPill(`Clock: ${s.sync}`,s.sync==='Synced'?'good':'warn')
  addPill(`Wi-Fi: ${s.wifi}`,s.wifi==='Connected'?'good':'')
  addPill(`Bluetooth: ${s.bluetooth}`)
  if(s.doctor)addPill(`Session Doctor: ${s.doctor.healthy?'Healthy':'Check Tips'}`,s.doctor.healthy?'good':'warn')
  if(typeof s.esp_free_mb==='number')addPill(`EFI Space: ${s.esp_free_mb} MB free`,s.esp_free_mb>50?'good':'warn')
 }catch{
  $('hero-title').textContent='Reconnecting to PrismBoot…'
 }
}

async function loadCapsule(){
 try{
  const j=await (await fetch('/api/capsule')).json()
  const c=j.capsule
  if(!c){
    $('cap-status').textContent='No saved PrismCapsule yet. Enter a note or safe links above and click Save!'
    return
  }
  $('cap-status').textContent=`Source: ${j.source}\nLast OS: ${c.last_os||'unknown'}\nURLs: ${(c.urls||[]).length}\nNote: ${c.note||''}`
  if(!$('cap-note').value && c.note)$('cap-note').value=c.note
  if(!$('cap-urls').value && Array.isArray(c.urls) && c.urls.length)$('cap-urls').value=c.urls.join('\n')
 }catch{
  $('cap-status').textContent='Could not load PrismCapsule right now.'
 }
}

async function loadGitHub(force){
 const badge=$('gh-badge'),sum=$('gh-summary'),notes=$('gh-notes'),link=$('gh-link')
 try{
  if(force)badge.textContent='CHECKING…'
  const r=await (await fetch('/api/github'+(force?'?force=1':''))).json()
  if(r.html_url)link.href=r.html_url
  if(!r.ok){
    badge.textContent='OFFLINE'
    badge.className='badge b-india'
    sum.textContent=`Installed: v${r.installed_version||'?'}. Could not reach GitHub right now.`
    notes.textContent=r.error||'Check internet connection and click Check GitHub Now.'
    return
  }
  badge.textContent=r.up_to_date?'UP TO DATE':`UPDATE v${r.latest_version}`
  badge.className='badge '+(r.up_to_date?'b-safe':'b-india')
  sum.textContent=`Installed: v${r.installed_version}  ·  Latest: v${r.latest_version} (${r.published_at||'recent'})`
  const assets=(r.assets||[]).map(a=>`• ${a.name} (${Math.round((a.size||0)/1024)} KB)`).join('\n')
  notes.textContent=(r.title?r.title+'\n\n':'')+(r.notes||'(No release notes)')+(assets?`\n\nAssets:\n${assets}`:'')
 }catch{
  badge.textContent='ERROR'
  notes.textContent='Could not query local PrismBoot GitHub proxy.'
 }
}

async function initToken(){
 try{
  const j=await (await fetch('/api/token')).json()
  csrf=j.token||''
 }catch{}
}

const CONFIRM_TEXT={
 'efi-enable':'Install the latest adaptive 60 Hz PrismBoot 3D Glass screen (animated India tricolor), put it FIRST in UEFI, and hide duplicate GRUB?\n(Hold Shift/Esc after selecting Linux for recovery GRUB. Windows & Linux stay safe.)',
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

async function runAction(action,btn,extra){
 if(CONFIRM_TEXT[action]&&!confirm(CONFIRM_TEXT[action]))return
 if(btn)btn.disabled=true
 try{
  if(!csrf)await initToken()
  const res=await fetch('/action',{
    method:'POST',
    headers:{'Content-Type':'application/json','X-Prism-CSRF':csrf},
    body:JSON.stringify({action,...(extra||{})})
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

let selectedTheme='aurora'
window._themePickedByUser=false
function highlightThemeCard(t){
 selectedTheme=t||'aurora'
 document.querySelectorAll('[data-pick-theme]').forEach(el=>{
  el.classList.toggle('active',el.dataset.pickTheme===selectedTheme)
 })
}
function applyUiTheme(t){
 document.body.dataset.theme=t||'aurora'
 highlightThemeCard(t||'aurora')
 try{localStorage.setItem('prism-ui-theme',t||'aurora')}catch{}
}
try{applyUiTheme(localStorage.getItem('prism-ui-theme')||'aurora')}catch{}
document.querySelectorAll('[data-pick-theme]').forEach(card=>{
 const pick=()=>{
  window._themePickedByUser=true
  applyUiTheme(card.dataset.pickTheme)
  showToast(`Previewing ${card.querySelector('b').textContent}! Click "Apply Theme to Bootloader" to save.`)
 }
 card.onclick=pick
 card.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();pick()}}
})
if($('btn-apply-theme')){
 $('btn-apply-theme').onclick=function(){
  const acts={aurora:'set-theme-aurora',cupertino:'set-theme-cupertino','glyph-matrix':'set-theme-glyph','chomp-arcade':'set-theme-chomp','nebula-warp':'set-theme-nebula'}
  runAction(acts[selectedTheme]||'set-theme-aurora',this)
 }
}

document.querySelectorAll('[data-act]').forEach(btn=>{
 btn.onclick=()=>runAction(btn.dataset.act,btn)
})
$('btn-cap-save').onclick=async function(){
 await runAction('capsule-save',this,{
  note:$('cap-note').value,
  urls:$('cap-urls').value
 })
 loadCapsule()
}
$('btn-gh-refresh').onclick=()=>loadGitHub(true)
if($('btn-copy-win')){
 $('btn-copy-win').onclick=async()=>{
  const cmd=$('win-cmd').textContent.trim()
  try{await navigator.clipboard.writeText(cmd);showToast('Copied! Paste into Windows PowerShell.')}
  catch{showModal('Copy Windows Installer Command',cmd)}
 }
}
$('btn-refresh').onclick=()=>{loadStatus();showToast('Refreshed!')}
initToken()
loadStatus()
setInterval(loadStatus,5000)