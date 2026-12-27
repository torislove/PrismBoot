const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm')
const el=()=>({style:{},setAttribute(){},focus(){}})
const cards=[el(),el(),el()],ids={}
cards[2].hidden=true
let tick
const doc={querySelectorAll:()=>cards,querySelector:key=>ids[key]??=el(),getElementById:id=>doc.querySelector('#'+id),body:{classList:{add(){},remove(){}}}}
vm.runInNewContext(fs.readFileSync('index.html','utf8').split('<script>')[1].split('</script>')[0],{document:doc,setInterval:f=>tick=f,clearInterval:()=>tick=null})
const get=id=>doc.getElementById(id)
for(const [i,os] of ['Ubuntu','Windows','Fedora'].entries()){
 if(i===2)get('third').onclick()
 cards[i].onclick()
 get('update').onclick()
 for(let j=1;j<=3;j++){tick();assert.equal(get('headline').textContent,'Restart '+j+' · Returning to '+os);assert(cards.every(c=>c.disabled))}
 tick();assert.equal(tick,null);assert(!cards[0].disabled);assert(get('headline').textContent.includes('completion'))
}
get('update').onclick();tick();get('fail').onclick();assert.equal(tick,null);assert.match(get('headline').textContent,/unknown/)
get('reset').onclick();assert.equal(get('headline').textContent,'Choose your operating system')
