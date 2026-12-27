const $=id=>document.getElementById(id), area=document.querySelector('section')
let previous='',idx=0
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
 const name=e=>/^ubuntu$/i.test(e.label)?'Ubuntu':e.label.replace(' Boot Manager','')
 $('headline').textContent=current?'Running '+name(current):'Firmware overview'
 $('detail').textContent=next?'Firmware starts '+name(next)+' first'+(next.once?' on the next restart.':'.')+(next&&/^ubuntu$/i.test(next.label)?' GRUB then controls the menu.':''):'Boot priority unavailable'
 if(previous!==JSON.stringify(s.entries)){
 previous=JSON.stringify(s.entries);area.replaceChildren()
 s.entries.forEach((e,i)=>{
 const b=node(area,'button',''),type=/windows/i.test(e.label)?1:/ubuntu/i.test(e.label)?0:-1
 if(type>=0){let img=node(b,'img','');img.src=logos[type];img.alt=''}else node(b,'i',name(e)[0])
 b.style.setProperty('--t',type===1?'#218aff68':'#ee784658')
 node(b,'b',name(e));node(b,'span',e.current?'Active now':e.verified?'Boot file found':'Unverified')
 b.title=name(e)+' · UEFI '+e.id+' · '+(e.verified?'Boot file found':'File could not be verified')+(e.active?'':' · Disabled')
 b.onclick=()=>select(i)
 })
 select(0);if(!s.entries.length)$('choice').textContent='No readable UEFI entries. No changes made.'
 }
 $('health').replaceChildren()
 for(const [label,value] of Object.entries({'Local time':s.clock,'Network time':s.sync,'Wi-Fi':s.wifi,'Bluetooth':s.bluetooth,'Login retries':s.retry,'Boot files':s.theme,'Startup policy':s.boot})){
 const block=node($('health'),'div','');node(block,'small',label);node(block,'div',value)}
 $('stamp').textContent=s.updates+' · Checked '+new Date(s.time*1000).toLocaleTimeString()+' · Windows update status unavailable from Linux'
 }catch{$('headline').textContent='Live check unavailable';$('detail').textContent='Previous readings may be stale.'}
}
document.onkeydown=e=>{if(area.children.length&&['ArrowLeft','ArrowRight'].includes(e.key)){select((idx+area.children.length+(e.key==='ArrowLeft'?-1:1))%area.children.length);area.children[idx].focus()}}
$('refresh').onclick=refresh;refresh();setInterval(refresh,5000)
