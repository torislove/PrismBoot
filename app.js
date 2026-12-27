const $=id=>document.getElementById(id)
let csrf=''

function showToast(msg,isErr=false){
 const t=$('toast')
 t.textContent=msg
 t.className='show'+(isErr?' err':'')
 clearTimeout(window._tt)
 window._tt=setTimeout(()=>{t.className=''},4200)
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
  const cur=s.entries.find(e=>e.current)
  const nxt=s.entries.find(e=>e.once)||s.entries.find(e=>e.first)
  const clean=e=>e.label.replace(' Boot Manager','').replace(/^ubuntu$/i,'Ubuntu')
  $('hero-title').textContent=cur?`Welcome! Running ${clean(cur)}`:(s.distro||'PrismBoot Ready')
  $('hero-sub').textContent=nxt
    ?`Next restart goes to ${clean(nxt)}${nxt.once?' (one time only)':''}. Nothing changes unless you click a button below.`
    :'Everything below explains what it does before making any change.'
  const row=$('os-row');row.replaceChildren()
  s.entries.forEach(e=>{
    const chip=el('div','os-chip'+(e.current?' current':''))
    const img=el('img');img.src='/icons/'+iconFor(e.label)+'.png';img.alt=''
    const info=el('div')
    info.append(el('b','',clean(e)))
    const tag=e.current?'Active right now':e.once?'Starts next (once)':e.first?'Starts first':e.verified?'Boot file verified':'Unverified'
    info.append(el('span','',tag))
    chip.append(img,info);row.append(chip)
  })
  if(!s.entries.length)row.append(el('div','os-chip','No readable UEFI entries found.'))

  const strip=$('stats-strip');strip.replaceChildren()
  const addPill=(label,cls='')=>strip.append(el('span','stat-pill'+(cls?' '+cls:''),label))
  addPill(`Clock: ${s.sync}`,s.sync==='Synced'?'good':'warn')
  addPill(`RTC: ${String(s.rtc_mode||'Unknown').split(' ')[0]}`,/UTC/.test(s.rtc_mode)?'good':'warn')
  addPill(`Secure Boot: ${s.secure_boot}`,s.secure_boot==='Disabled'?'':'good')
  addPill(`Wi-Fi: ${s.wifi}`,s.wifi==='Connected'?'good':'')
  addPill(`Bluetooth: ${s.bluetooth}`)
  if(typeof s.esp_free_mb==='number')addPill(`Boot Space: ${s.esp_free_mb} MB free`,s.esp_free_mb>50?'good':'warn')
  addPill(`GRUB Theme: ${s.theme}`)
  addPill(`Policy: ${s.boot}`)
 }catch{
  $('hero-title').textContent='Dashboard reconnecting…'
 }
}

async function initToken(){
 try{
  const j=await (await fetch('/api/token')).json()
  csrf=j.token||''
 }catch{}
}

const CONFIRM_TEXT={
 'theme-default':'Install the Standard Glass GRUB theme with 23 icons and crisp fonts? A backup is saved first.',
 'theme-4k':'Install the 4K Big Screen Glass GRUB theme? A backup is saved first.',
 'theme-compact':'Install the Compact Glass GRUB theme? A backup is saved first.',
 'theme-hc':'Install the High Contrast (yellow on black) GRUB theme? A backup is saved first.',
 'theme-restore':'Switch back to your previous GRUB theme?',
 'timeout-wait':'Set GRUB to wait forever until you pick Windows or Linux?',
 'restore-grub':'Go back to normal standard GRUB boot? Windows and Linux will NOT be deleted.',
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
  if(data.modal_title){
    showModal(data.modal_title,data.output||'Done.')
  }else if(data.ok){
    showToast(data.message||'Done!')
  }else{
    showToast(data.message||'Action did not finish.',true)
  }
  setTimeout(loadStatus,800)
 }catch(e){
  showToast('Could not run action — check that PrismBoot service is running.',true)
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
setInterval(loadStatus,6000)
