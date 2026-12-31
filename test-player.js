const fs=require('fs'),vm=require('vm'),assert=require('assert'),crypto=require("crypto");
const code=fs.readFileSync('voice-bgm.js','utf8');
const sha=crypto.createHash('sha256').update(fs.readFileSync('libbgm-v06.so')).digest('hex');
const tick=()=>new Promise(r=>setImmediate(r));
let cfg,ui,head,dock,sheet,slider,dismiss,unload,events=[],timers=[],live=1,play=0,ms=0;
const phoenix={settings:{define(spec){ui=spec;cfg=Object.fromEntries(Object.entries(spec).map(([k,v])=>[k,v.default]));cfg.url="https://example.org/libbgm-v04.so";return cfg;}},
 native:{async load(url,h){assert.equal(h,sha);assert(url.endsWith("libbgm-v06.so"));return 0;},
 call(id,key,arg){
  if(arg==="Q")return ms+",180000,"+(live+2*play);
  events.push(arg);
  if(arg.startsWith("J"))ms=Number(arg.slice(1));
  if(arg==="P")play=1;
  if(arg==="H")play=0;
  if(arg==="T")return "off";
  return "ok";
 }},
 ui:{toast(){},root(){return 1},addHeaderButton(o){head=o;return ()=>head=null;},
 mount(root,v){dock=v;return ()=>dock=null;},
 openSheet(v,o){sheet=v;dismiss=o.onDismiss;const r=()=>sheet=null;r.update=x=>sheet=x;return r;},
 onEvent(type,handler){assert.equal(type,"change");slider=handler;return ()=>slider=null;}},
 sleep(n){return new Promise(r=>timers.push([n,r]))},onUnload(fn){unload=fn;}};
const run=async()=>{const list=timers;timers=[];for(const [n,r] of list)r();await tick()};
const fire=(value,node=0x58000101)=>slider({node,payload:{value}});
const press=(r,k)=>sheet.children[r].children[k].onPress();
(async()=>{
 vm.runInNewContext(code,{phoenix});await tick();await run();
 assert(dock&&head);dock.onPress();assert(sheet&&slider);
 fire(750,14);assert.equal(ms,0);fire(750);assert.equal(ms,135000);
 press(4,0);assert.equal(ms,125000);press(4,2);assert.equal(ms,135000);
 press(1,1);fire(100);assert.equal(events.at(-1),"V100");
 press(6,0);assert.equal(events.at(-1),"V0");fire(75);assert.equal(events.at(-1),"V0");
 press(6,0);assert.equal(events.at(-1),"V75");
 press(1,2);fire(50);assert.equal(events.at(-1),"GU");
 press(5,2);assert.equal(events.at(-1),"L1");
 dismiss();assert(!slider);assert.equal(cfg.level,75);assert.equal(cfg.localLevel,50);
 live=0;await run();assert(!dock);
 head.onPress();assert(slider);unload();assert(!slider&&!head&&!sheet);
 console.log("PASS Android panel simulation: mic dock, seek, level, mute, loop, dismissal, persistence");
})().catch(e=>{console.error(e);process.exitCode=1});
