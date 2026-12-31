const assert=require("assert"),fs=require("fs"),vm=require("vm");
const src=fs.readFileSync("voice-bgm.js","utf8");
const records=new Map(),files=new Set(),sleep=()=>new Promise(r=>setImmediate(r));
let picks=0,fileNumber=1;
const storage={get:k=>structuredClone(records.get(k)),set:(k,v)=>records.set(k,structuredClone(v))};
function boot(){
 let on=false,had=false,ui,view,ready=false;
 const phoenix={storage,settings:{define(s){ui=s;return Object.fromEntries(Object.entries(s).map(([k,x])=>[k,x.default]));}},
 async pickFile(){picks++;return {filename:fileNumber+".mp3",data:Buffer.from([fileNumber])};},
 native:{async load(){return 1;},call(i,name,key){
  const id=key.slice(1);
  if(key==="B"){had=on;on=ready=false;}
  if(key==="K"){const v=fileNumber.toString(16).padStart(16,"0");files.add(v);return v;}
  if(key==="F")ready=true;
  if(key[0]==="R")assert(files.has(id));
  if(key[0]==="X")assert(files.delete(id));
  if(key==="P")on=true;
  if(key==="N")on=had;
  if(key==="Q")return "000000,"+(ready?"120000":"000000")+","+(on?3:1);
  if(key==="T")return "off";
  return "ok";
 }},
 async sleep(n){if(n>1)await new Promise(()=>{});},
 ui:{onEvent(){return ()=>{};},toast(){},openSheet(v){view=v;const fn=()=>{};fn.update=x=>view=x;return fn;}},
 onUnload(){}};
 const ctx=vm.createContext({phoenix});
 vm.runInContext(src,ctx);
 return {ui,playing:()=>on,eval:t=>vm.runInContext(t,ctx),click:async(r,b)=>{view.children[r].children[b].onPress();await sleep();}};
}
(async()=>{
 let p=boot();
 for(fileNumber of [1,2,1,3,4,5]){p.ui.file.onPress();await sleep();}
 assert.equal(files.size,5);assert.equal(p.eval("tracks.length"),5);assert(!p.playing());
 p=boot();await sleep();assert(!p.playing());assert.equal(p.eval("remembered().name"),"5.mp3");
 p.ui.play.onPress();await sleep();assert(p.playing());assert.equal(p.eval("song"),"5.mp3");
 p.ui.panel.onPress();await p.click(7,2);assert.equal(p.eval("song"),"1.mp3");assert(p.playing());
 await p.click(7,0);assert.equal(p.eval("song"),"5.mp3");
 await p.click(7,1);await p.click(2,0);assert.equal(p.eval("song"),"5.mp3");
 await p.click(7,1);await p.click(2,1);assert.equal(files.size,5);await p.click(2,1);
 assert.equal(files.size,4);assert(!p.playing());assert.equal(picks,6);
 assert.equal(boot().eval("tracks.length"),4);
 console.log("PASS saved list after restart, duplicate imports, playback switch, wrapping, confirmation and deletion");
})().catch(e=>{console.error(e);process.exitCode=1});
