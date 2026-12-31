// @description Voice Echo • Gema untuk suara mic di VC
// @author Voice Echo
// @version 0.1.0
// @platform android-arm64
// @permissions native hooks

const url="https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/voice-echo/libecho-v01.so";
const digest="08fa57e5a3ba3ab61657e4483df3001aaf5a139e48adcd5ba40cf9a089d8dfe0";
const toast=t=>phoenix.ui.toast(String(t));
let id,pending,closed=false;
const call=s=>phoenix.native.call(id,"echo",s);
const field=n=>String(Math.round(n)).padStart(3,"0");
function apply(){
  if(closed||id===undefined)return;
  const args=field(cfg.delay)+field(cfg.on?cfg.level:0)+field(cfg.repeat);
  if(call(args)!=="ok")throw Error("Cek pengaturan gema.");
}
function status(){
  if(!cfg.on)return toast("Echo mati. Pilih preset untuk mulai.");
  if(id===undefined)return toast("Tekan Siapkan ulang sebelum masuk VC.");
  const state=call("?");
  toast(state==="live"?"Echo aktif di input mic":state==="off"?"Echo mati":"Mic belum terdeteksi. Coba masuk ulang VC.");
}
async function start(){
  if(!phoenix.native){toast("Izinkan Native lalu aktifkan ulang plugin.");return;}
  try{
    if(id===undefined){
      if(!pending)pending=phoenix.native.load(url,digest).finally(()=>{pending=undefined;});
      id=await pending;
    }
    if(closed)return;
    apply();
    if(cfg.on)toast(call("?")==="live"?"Gema diterapkan":"Echo siap. Masuk VC lalu cek mic.");
  }catch(e){
    if(!closed)toast("Cek izin Native, matikan Voice BGM, lalu restart. "+String(e.message||e));
  }
}
function preset(delay,level,repeat){
  return ()=>{cfg.delay=delay;cfg.level=level;cfg.repeat=repeat;cfg.on=true;start();};
}
const cfg=phoenix.settings.define({
  on:{type:"switch",title:"Aktifkan gema",description:"Matikan plugin Voice BGM dan restart Discord dulu. Pilih preset sebelum masuk VC.",default:false,onChange(v){if(v)start();else apply();}},
  light:{type:"button",title:"Ringan • 100 ms",onPress:preset(100,22,15)},
  sing:{type:"button",title:"Karaoke • 200 ms",onPress:preset(200,40,30)},
  far:{type:"button",title:"Gua • 350 ms",onPress:preset(350,55,55)},
  check:{type:"button",title:"Cek mic",onPress:status},
  level:{type:"slider",title:"Volume gema (%)",min:1,max:100,step:1,default:40,onChange:apply},
  delay:{type:"slider",title:"Jeda pantulan (ms)",min:50,max:500,step:10,default:200,onChange:apply},
  repeat:{type:"slider",title:"Sisa volume tiap pantulan (%)",description:"0 untuk satu pantulan.",min:0,max:70,step:1,default:30,onChange:apply},
  retry:{type:"button",title:"Siapkan ulang sebelum masuk VC",onPress:()=>{cfg.on=true;start();}}
});
phoenix.onUnload(()=>{closed=true;});
if(cfg.on)start();
