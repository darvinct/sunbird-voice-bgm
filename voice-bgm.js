// @description Voice BGM • MP3 lokal untuk input komunikasi AAudio (uji coba)
// @author Voice BGM
// @version 0.3.0
// @platform android-arm64
// @permissions native file-picker

const digest = "85ed871be363d3a8f768111426549d4f334dcfc7896a6552e6808373a2202dbc";
let id, pending, loading=false, song="";
const toast = text => phoenix.ui.toast(String(text));
const call = arg => phoenix.native.call(id, "bgm", arg);
const hex = Array.from({length:256},(_,n)=>n.toString(16).padStart(2,"0"));
const volume = n => "V"+String.fromCharCode(40+Math.round(n));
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
    const url=cfg.url.trim().replace("/darvinct/sunbird-voice-bgm/main/libbgm-v02.so","/darvinct/sunbird-voice-bgm/main/libbgm-v03.so").replace("/darvinct/sunbird-voice-bgm/main/libbgm.so","/darvinct/sunbird-voice-bgm/main/libbgm-v03.so");
    if(!url.startsWith("https://"))throw Error("Isi link HTTPS libbgm.so dulu.");
    pending=phoenix.native.load(url,digest).then(handle=>{
      id=handle;
      call(gain(cfg.localLevel));call(cfg.monitor?"M1":"M0");call(volume(cfg.level));call(cfg.loop?"L1":"L0");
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
const cfg=phoenix.settings.define({
  url:{type:"text",title:"Link HTTPS libbgm.so",default:"https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/libbgm-v03.so"},
  early:{type:"switch",title:"Siapkan mixer otomatis",description:"Aktif saat plugin dimuat, sebelum kamu masuk VC. Lagu tetap diputar manual.",default:true},
  init:{type:"button",title:"Aktifkan mixer sebelum masuk VC",onPress:run(async()=>{await start();toast("Mixer siap. Masuk VC lalu cek input.");})},
  check:{type:"button",title:"Cek input & lagu",onPress:control("?")},
  file:{type:"button",title:"Pilih MP3",description:"Maks. 16 MiB dan 8 menit • hanya di HP",onPress:run(choose)},
  monitor:{type:"switch",title:"Dengar BGM di HP",description:"Gunakan headset agar lagu tidak tertangkap mic.",default:true,onChange(v){
    if(id!==undefined){const result=call(v?"M1":"M0");if(result!=="ok")toast(result);}
  }},
  localLevel:{type:"slider",title:"Volume BGM di HP (%)",min:0,max:80,step:1,default:25,onChange(n){if(id!==undefined)call(gain(n));}},
  level:{type:"slider",title:"Volume BGM ke VC (%)",min:0,max:50,step:1,default:15,onChange(n){if(id!==undefined)call(volume(n));}},
  loop:{type:"switch",title:"Ulangi lagu",default:false,onChange(v){if(id!==undefined)call(v?"L1":"L0");}},
  play:{type:"button",title:"Putar / lanjut",onPress:control("P")},
  pause:{type:"button",title:"Jeda",onPress:control("H")},
  stop:{type:"button",title:"Stop & kembali ke awal",onPress:control("S")}
});
if(cfg.early&&phoenix.native)start().catch(()=>toast("Mixer belum siap. Tekan Aktifkan mixer sebelum masuk VC."));
