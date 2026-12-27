// Headless checks for the offline player's own script. Media decoding and
// seek metadata are checked independently against real files in ensemble_gbc.
'use strict'
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm')
const path=require('node:path')
const root=path.resolve(__dirname,'..')
const archive=process.env.IW_ARCHIVE||path.resolve(root,'..','IslandWalker64-Archive')
const hasPreview=fs.existsSync(path.join(archive,'preview','Music','Arranged','index.html'))
const base=(process.env.IW_ARCHIVE||hasPreview)?archive:root
const album=path.join(base,'preview','Music','Arranged')+path.sep
const source=fs.readFileSync(album+'index.html','utf8')
const script=source.match(/<script>([^]*?)<\/script>/)[1]
class Element {
  constructor(){
    Object.assign(this,{children:[],handlers:{},dataset:{},style:{setProperty(){}},paused:true,
      loop:false,value:'',attrs:{},clientHeight:100,scrollTop:0,currentTime:0,readyState:0})
  }
  setAttribute(n,v){this.attrs[n]=String(v)}
  addEventListener(n,fn){this.handlers[n]=fn}
  append(...args){this.children.push(...args)}
  get firstChild(){return this.children[0]}
  replaceChildren(){this.children=[]}
  getBoundingClientRect(){return {top:0,height:44,bottom:44}}
  set src(name){this.url=name;this.currentTime=0;this.readyState=0;this.paused=true}
  get src(){return this.url}
  metadata(){this.readyState=1;this.onloadedmetadata()}
  play(){this.paused=false;this.onplay();return Promise.resolve()}
  pause(){this.paused=true;this.onpause()}
}
const ui=Object.fromEntries(Array.from(source.matchAll(/<(\w+)[^>]*?id="([^"]+)"/g),m=>[m[2],new Element()]))
ui.volume.value='85'
const window=new Element(),location={hash:'#03'},history={replaceState:(a,b,h)=>location.hash=h}
const document={getElementById:(id)=>{assert(ui[id],id);return ui[id]},
    createElement:()=>new Element(),documentElement:new Element()}
vm.runInNewContext(script,{window,location,document,history})
const {audio,play,seek,tracks,repeat,auto,find,filters,prev,next,n64,gbc,cuts,pair}=ui
const total=tracks.children.length
assert.equal(total,82)
assert.equal(audio.src,'Route-49-Night-Ensemble.wav')
assert.equal(audio.paused,true)
play.onclick()
let count=0,soloCount=0,comparisons=0
for(let i=0;i<total;i++){
  const wav=audio.src
  assert.equal(ui.download.href,wav)
  assert(fs.existsSync(album+wav))
  assert.equal(ui.glyph.attrs.d.startsWith('M5'),true)
  assert.equal(ui.sound.attrs.d.split('M').length,153)
  audio.metadata()
  const t=Number(seek.max)*.62
  seek.value=t;seek.oninput()
  gbc.onclick()
  assert(!audio.paused)
  audio.metadata()
  const mp3=audio.src
  if(wav==='Soaring-Ensemble.wav'){
    assert(gbc.hidden&&pair.hidden&&ui.swap.hidden&&!ui.solo.hidden)
    assert.equal(mp3,wav)
    assert.equal(cuts.children.length,3)
    for(const button of cuts.children){
      button.onclick()
      audio.metadata()
      const start=audio.currentTime
      assert(!audio.paused)
      audio.currentTime=start+7;audio.ontimeupdate()
      assert.equal(audio.src,wav)
      assert.equal(audio.currentTime,start+7)
      assert(!audio.paused)
      soloCount++
    }
    next.onclick()
    continue
  }
  assert(!gbc.hidden&&!pair.hidden&&!ui.swap.hidden&&ui.solo.hidden)
  if(wav==='Dive-Ensemble.wav')assert.equal(cuts.children.length,3)
  comparisons++
  assert.equal(mp3,'GBC/'+wav.replace('-Ensemble.wav','.mp3'))
  if(wav==='Falling-Stars-Ensemble.wav'){
    assert.equal(ui.parts.textContent,'Pulse 1 · Pulse 2 · Wave')
    assert.equal(cuts.children.length,3)
  }
  if(wav==='Mikan-Ranch-Ensemble.wav')assert.equal(ui.parts.textContent,'Pulse 1 · Pulse 2')
  if(wav==='Heal-Ensemble.wav'){
    assert.equal(ui.phrase.textContent,'Fanfare · 2.26s')
    assert.equal(cuts.children.length,1)
  }
  if(wav==='Medal-Bronze-Ensemble.wav'){
    assert.equal(ui.phrase.textContent,'Fanfare · 1.13s')
    assert.equal(cuts.children.length,1)
  }
  if(wav==='Orange-Encounter-Ensemble.wav')assert.equal(cuts.children.length,2)
  if(wav==='Leaders-Last-Stand-Ensemble.wav')assert.equal(cuts.children.length,3)
  assert(fs.existsSync(album+mp3))
  assert(Math.abs(audio.currentTime-t)<.11)
  assert(audio.volume<=.85)
  audio.pause()
  n64.onclick()
  audio.metadata()
  assert(audio.paused)
  assert(Math.abs(audio.currentTime-t)<.001)
  // Repeated A/B seeks should round-trip even where the timing correction
  // tapers to zero at the end of each capture.
  for(const remaining of [1.01,.5,.05]){
    const end=Number(seek.max)-remaining
    seek.value=end;seek.oninput()
    gbc.onclick();audio.metadata()
    n64.onclick();audio.metadata()
    assert(Math.abs(audio.currentTime-end)<.00001,wav)
  }
  assert.equal(cuts.children.length>0,true)
  for(const button of cuts.children){
    count++
    button.onclick()
    audio.metadata()
    const at=audio.currentTime
    const [start,end]=button.children[0].textContent.split('–').map(stamp=>{
      const [min,sec]=stamp.split(':').map(Number)
      return min*60+sec
    })
    assert.equal(at,start)
    assert(!audio.paused)
    audio.currentTime=end-.001;audio.ontimeupdate()
    assert.equal(audio.src,wav)
    audio.currentTime=end;audio.ontimeupdate()
    audio.metadata()
    assert(!audio.paused)
    assert.equal(audio.src,mp3)
    assert(Math.abs(audio.currentTime-at)<.11)
    audio.currentTime=at+9;audio.ontimeupdate()
    audio.metadata()
    assert(audio.paused)
    assert.equal(audio.src,wav)
    assert.equal(audio.currentTime,at)
  }
  next.onclick()
}
assert.equal(count,182)
assert.equal(soloCount,3)
assert.equal(comparisons,81)
assert.equal(audio.src,'Route-49-Night-Ensemble.wav')
prev.onclick();assert.equal(audio.src,'Route-49-Ensemble.wav')
repeat.onclick();audio.onended();assert.equal(audio.src,'Route-49-Ensemble.wav')
repeat.onclick();audio.onended();assert.equal(audio.src,'Route-49-Night-Ensemble.wav')
auto.onclick();audio.onended();assert.equal(audio.src,'Route-49-Night-Ensemble.wav')
find.value='Suicune';find.oninput();assert.equal(tracks.children.length,1)
tracks.children[0].handlers.click();assert.equal(audio.src,'Suicune-Ensemble.wav')
find.value='';find.oninput()
filters.children[4].handlers.click();assert.equal(tracks.children.length,10)
next.onclick();assert.equal(audio.src,'Team-Rocket-Ensemble.wav')
location.hash='#Rocket-Admins';window.handlers.hashchange()
pair.onclick()
cuts.children[0].onclick();audio.metadata()
assert.equal(audio.currentTime,26)
audio.currentTime=32;audio.ontimeupdate()
assert.equal(audio.src,'Rocket-Admins-Ensemble.wav')
const key=code=>window.handlers.keydown({code,preventDefault(){},target:{matches(){return false}}})
key('KeyB');audio.metadata()
assert.equal(audio.src,'GBC/Rocket-Admins.mp3')
key('KeyA');audio.metadata()
assert(Math.abs(audio.currentTime-32)<.001)
location.hash='#Falling-Stars';window.handlers.hashchange()
assert.equal(audio.src,'Falling-Stars-Ensemble.wav')
filters.children.at(-1).handlers.click()
assert.equal(tracks.children.length,2)
location.hash='#Dive';window.handlers.hashchange()
key('KeyB');audio.metadata()
assert.equal(audio.src,'GBC/Dive.mp3')
location.hash='#Soaring';window.handlers.hashchange()
key('KeyB');audio.metadata()
assert.equal(audio.src,'Soaring-Ensemble.wav')
location.hash='#Dive';window.handlers.hashchange()
assert.equal(audio.src,'GBC/Dive.mp3')
console.log('Verified '+total+' WAVs, '+comparisons+' MP3s, '+count+' paired and '+soloCount+' solo passages, hotkeys, seeking, queue and deep links.')
