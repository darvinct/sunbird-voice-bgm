// @description Voice BGM • MP3 lokal untuk input komunikasi AAudio (uji coba)
// @author Voice BGM
// @version 0.5.0
// @platform android-arm64
// @permissions native file-picker hooks

const digest = "d09280a0232e8d5a8ed798d78fd7ed7e21497d7193e3e2780e1525759c8573f0";
let id, pending, loading=false, song="";
const toast = text => phoenix.ui.toast(String(text));
const call = arg => phoenix.native.call(id, "bgm", arg);
const hex = Array.from({length:256},(_,n)=>n.toString(16).padStart(2,"0"));
const volume = n => "V"+Math.max(0,Math.min(100,Math.round(n)));
const gain=n=>"G"+String.fromCharCode(35+Math.round(n));
let watching=false, ticket=0;
async function watch(){
  if(watching)return;
  watching=true;
  try{
    while(true){
      await phoenix.sleep(400);
      const state=call("T");
      if(state==="off")break;
      if(state==="paused"){toast("Input berubah atau terputus. Cek mic lalu tekan Putar / lanjut.");break;}
      if(state==="disconnected")toast("Output HP terputus. Matikan dan nyalakan Dengar BGM.");
    }
  }catch(e){toast(String(e));}finally{watching=false;}
}
async function start(){
  if(id!==undefined)return;
  if(!phoenix.native)throw Error("Izinkan Native lalu aktifkan ulang plugin.");
  if(!pending){
    const url=cfg.url.trim().replace(/\/libbgm(?:-v0[1234])?\.so$/, "/libbgm-v05.so");
    if(!url.startsWith("https://"))throw Error("Isi link HTTPS libbgm.so dulu.");
    pending=phoenix.native.load(url,digest).then(handle=>{
      id=handle;
      call(gain(local));call(cfg.monitor?"M1":"M0");call(volume(muted?0:remote));call(cfg.loop?"L1":"L0");
    }).finally(()=>{pending=undefined;});
  }
  await pending;
}
const run=fn=>()=>{Promise.resolve().then(fn).catch(e=>toast(e.message||e));};
const control=key=>run(async()=>{
  await start();
  if(loading&&key==="P")return toast("Tunggu MP3 selesai diproses.");
  const attempt=key==="?"?ticket:++ticket;
  let result=call(key);
  if(key==="P"&&result==="waiting"){
    toast("Menunggu mic VC hingga 4 detik…");
    for(let i=0;i<16&&result==="waiting";i++){
      await phoenix.sleep(250);
      if(attempt!==ticket||loading)return;
      result=call("P");
    }
    if(result==="waiting")return toast(call("?"));
  }
  toast(result+(key==="?"&&song?" • "+song:""));
  if(key==="P")watch();
  dragAt=0;refresh();
});
async function choose(){
  if(loading)return;
  ticket++;loading=true;
  try{
    await start();
    if(!phoenix.pickFile)throw Error("Pemilih file belum tersedia.");
    const file=await phoenix.pickFile();
    if(!file)return;
    if(!/\.mp3$/i.test(file.filename)||!file.data.length||file.data.length>16777216)
      throw Error("Pilih MP3 maksimal 16 MiB.");
    song="";call("B");toast("Menyiapkan MP3…");
    const data=file.data;
    for(let i=0;i<data.length;i+=16384){
      let chunk="D";
      const end=Math.min(i+16384,data.length);
      for(let j=i;j<end;j++)chunk+=hex[data[j]];
      const result=call(chunk);
      if(result!=="ok")throw Error(result);
      if(i%131072===0)await phoenix.sleep(1);
    }
    let status;
    do {status=call("F");if(status==="more")await phoenix.sleep(1);} while(status==="more");
    if(status!=="ok")throw Error(status);
    song=file.filename;
    toast("Siap • "+song);
  }finally{loading=false;}
}
// Android: one native slider in a modal bottom sheet. Live control is separate
// from settings, which Android renders as numeric fields.
let panel=null, dock=null, removeChange=null, running=true, mode=0;
let dragAt=0, lastThumb=-1, sliderNode=null, dirty=false, saveAt=0;
let remote=15, local=25, muted=false, header=null;
const clamp=(v,m)=>Math.max(0,Math.min(m,Math.round(v)));
const time=ms=>Math.floor(ms/60000)+":"+String(Math.floor(ms/1000)%60).padStart(2,"0");
function snapshot(){
  const wire=id===undefined?"":call("Q");
  const fields=String(wire).split(",").map(Number);
  if(fields.length!==3||!fields.every(Number.isFinite))return {pos:0,dur:0,live:false,play:false};
  return {pos:fields[0],dur:fields[1],live:!!(fields[2]&1),play:!!(fields[2]&2)};
}
function persist(){
  if(!dirty)return;
  dirty=false;
  if(cfg.level!==remote)cfg.level=remote;
  if(cfg.localLevel!==local)cfg.localLevel=local;
}
function seek(ms){
  const s=snapshot();
  if(!s.dur||loading)return;
  const answer=call("J"+clamp(ms,s.dur-1));
  if(answer!=="ok")toast(answer);
}
function setLevel(which,value){
  if(which===1){
    remote=clamp(value,100);
    if(id!==undefined&&!muted)call(volume(remote));
  }else{
    local=clamp(value,80);
    if(id!==undefined)call(gain(local));
  }
  dirty=true;saveAt=Date.now()+350;
}
function switchMode(n){mode=n;dragAt=0;refresh();}
function nudge(delta){
  if(mode===0)seek(snapshot().pos+delta*10000);
  else setLevel(mode,(mode===1?remote:local)+delta*5);
  dragAt=0;refresh();
}
function slide(ev){
  if(!panel||loading)return;
  // Android omits accessibility IDs for some injected views. In that case
  // accept one plugin slider in this modal, never Discord/settings node IDs.
  if(ev.accessibilityId&&ev.accessibilityId!=="bgm.track")return;
  if(!ev.accessibilityId&&(!Number.isInteger(ev.node)||ev.node<0x58000000||ev.node>=0x60000000))return;
  if(sliderNode!==null&&ev.node!==sliderNode)return;
  const value=typeof ev.payload==="number"?ev.payload:ev.payload?.value;
  const max=mode===0?1000:mode===1?100:80;
  if(!Number.isFinite(value)||value<0||value>max||value===lastThumb)return;
  sliderNode=ev.node;dragAt=Date.now();lastThumb=value;
  if(mode===0)seek(snapshot().dur*value/1000);
  else setLevel(mode,value);
}
const textNode=(text,size=14,color=0xfff5f5fc,weight=600)=>({kind:"text",
 props:{text,color,fontSize:size,lineHeight:size+6,fontWeight:weight,maxLines:1}});
const box=(props,children,onPress)=>({kind:"view",props,children,onPress});
const row=(...kids)=>box({direction:"row",width:"fill",gap:7,align:"center"},kids);
function key(label,fn,active=false){
  return box({flex:1,height:42,align:"center",justify:"center",radius:12,
    background:active?0xff6656d9:0xff333642,accessibilityLabel:label},
    [textNode(label,13)],fn);
}
function player(){
  const s=snapshot(),dur=s.dur;
  const title=song?song.replace(/\.mp3$/i,""):"Pilih MP3 untuk mulai";
  const step=mode===0?1000:mode===1?100:80;
  lastThumb=mode===0?(dur?clamp(s.pos*1000/dur,1000):0):mode===1?remote:local;
  const label=mode===0?"Posisi lagu":mode===1?"Volume ke VC":"Volume di HP";
  const caption=loading?"Menyiapkan MP3…":!s.live?"Menunggu mic VC":s.play?"Sedang diputar":dur?"Siap / dijeda":"Mic terhubung";
  return box({direction:"column",width:"fill",background:0xff20222b,radius:18,padding:[15,14,15,20],gap:10},[
    row(box({direction:"column",flex:3,gap:3},[textNode(title,17),textNode(caption,12,0xffc2bafc,500)]),key("Tutup",closePanel)),
    row(key("Durasi",()=>switchMode(0),mode===0),key("VC "+(muted?"mute":remote+"%"),()=>switchMode(1),mode===1),
        key("HP "+local+"%",()=>switchMode(2),mode===2)),
    textNode(time(s.pos)+"  /  "+time(dur)+"     ·     "+label,13,0xffd1d3e2),
    {kind:"slider",props:{accessibilityId:"bgm.track",accessibilityLabel:label,width:"fill",height:42,
       steps:step,value:lastThumb,on:["change"],minTrackTint:0xffaea2ff,maxTrackTint:0xff535569,thumbTint:0xffe0dcff},onPress:()=>{}},
    row(key(mode?"−5%":"−10 dtk",()=>nudge(-1)),key(s.play?"Jeda":"Putar",s.play?control("H"):dur?control("P"):pick,true),
        key(mode?"+5%":"+10 dtk",()=>nudge(1))),
    row(key("MP3",pick),key("Stop",control("S")),key("Loop",()=>{
      cfg.loop=!cfg.loop;if(id!==undefined)call(cfg.loop?"L1":"L0");refresh();
    },cfg.loop)),
    row(key(muted?"Buka mute VC":"Mute BGM VC",()=>{
      muted=!muted;if(id!==undefined)call(volume(muted?0:remote));refresh();
    },muted),key(cfg.monitor?"HP aktif":"HP mati",()=>{
      cfg.monitor=!cfg.monitor;
      if(id!==undefined){const result=call(cfg.monitor?"M1":"M0");if(result!=="ok")toast(result);}
      refresh();
    },cfg.monitor))
  ]);
}
function refresh(){
  if(panel&&Date.now()-dragAt>=250)panel.update?.(player());
}
function detached(){
  panel=null;sliderNode=null;
  if(removeChange){removeChange();removeChange=null;}
  persist();
}
function closePanel(){
  const old=panel;detached();if(old)old();
}
function pick(){closePanel();run(choose)();}
function openPlayer(){
  if(panel)return;
  if(!phoenix.ui.openSheet||!phoenix.ui.onEvent)return toast("Panel perlu izin Hooks dan Sunbird Android yang mendukung openSheet.");
  mode=0;dragAt=0;
  try{
    panel=phoenix.ui.openSheet(player(),{onDismiss:detached});
    removeChange=phoenix.ui.onEvent("change",slide);
    if(id===undefined)run(start)();
  }catch(e){closePanel();toast(String(e));}
}
function showDock(show){
  if(!show&&dock){dock();dock=null;}
  if(!show||dock||!phoenix.ui.mount||!phoenix.ui.root?.())return;
  dock=phoenix.ui.mount("root",box({absolute:true,gravity:"top|end",margin:[0,110,12,0],
    width:68,height:38,radius:19,background:0xff6656d9,align:"center",justify:"center",
    accessibilityLabel:"Buka Voice BGM"},[textNode("♪ BGM",14)],openPlayer));
}
async function updateControls(){
  while(running){
    try{
      if(dirty&&Date.now()>=saveAt)persist();
      if(panel)refresh();
      else showDock(!!cfg.quick&&id!==undefined&&snapshot().live);
    }catch(e){if(panel)closePanel();}
    await phoenix.sleep(panel?300:1100);
  }
}

const cfg=phoenix.settings.define({
  panel:{type:"button",title:"Buka pemutar BGM • v0.5",onPress:openPlayer},
  quick:{type:"switch",title:"Tombol ♪ BGM saat mic VC aktif",default:true,onChange(v){if(!v)showDock(false);}},
  url:{type:"text",title:"Link HTTPS libbgm.so",default:"https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/libbgm-v05.so"},
  early:{type:"switch",title:"Siapkan mixer otomatis",description:"Aktif saat plugin dimuat, sebelum kamu masuk VC. Lagu tetap diputar manual.",default:true},
  init:{type:"button",title:"Aktifkan mixer sebelum masuk VC",onPress:run(async()=>{await start();toast("Mixer siap. Masuk VC lalu cek input.");})},
  check:{type:"button",title:"Cek input & lagu",onPress:control("?")},
  file:{type:"button",title:"Pilih MP3",description:"Maks. 16 MiB dan 8 menit • hanya di HP",onPress:run(choose)},
  monitor:{type:"switch",title:"Dengar BGM di HP",description:"Gunakan headset agar lagu tidak tertangkap mic.",default:true,onChange(v){
    if(id!==undefined){const result=call(v?"M1":"M0");if(result!=="ok")toast(result);}
  }},
  localLevel:{type:"slider",title:"Volume BGM di HP (%)",min:0,max:80,step:1,default:25,onChange(n){local=n;if(id!==undefined)call(gain(n));}},
  level:{type:"slider",title:"Volume BGM ke VC (%)",min:0,max:100,step:1,default:15,onChange(n){remote=n;if(id!==undefined&&!muted)call(volume(n));}},
  loop:{type:"switch",title:"Ulangi lagu",default:false,onChange(v){if(id!==undefined)call(v?"L1":"L0");}},
  play:{type:"button",title:"Putar / lanjut",onPress:control("P")},
  pause:{type:"button",title:"Jeda",onPress:control("H")},
  stop:{type:"button",title:"Stop & kembali ke awal",onPress:control("S")}
});
remote=cfg.level;local=cfg.localLevel;
if(phoenix.ui.openSheet&&phoenix.ui.onEvent){
  try{header=phoenix.ui.addHeaderButton({icon:"res://ic_mana_headphones",label:"Voice BGM",onPress:openPlayer});}catch(e){}
  phoenix.onUnload(()=>{running=false;closePanel();showDock(false);if(header)header();});
  updateControls();
}
if(cfg.early&&phoenix.native)start().catch(()=>toast("Mixer belum siap. Tekan Aktifkan mixer sebelum masuk VC."));
