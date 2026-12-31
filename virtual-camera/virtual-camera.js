// @description Virtual Camera • MP4 lokal untuk kamera NDK Android 11+ (eksperimen)
// @author Virtual Camera
// @version 0.4.0
// @platform android-arm64
// @permissions native file-picker
const sha="83faabafff96c91c213f82841648cbe781ae3525067d6f5a5628c817dd3e107a";
let handle, pending, loading=false, selected="";
const notify=s=>phoenix.ui.toast(String(s));
const call=arg=>phoenix.native.call(handle,"vcam",arg);
const hex=Array.from({length:256},(_,n)=>n.toString(16).padStart(2,"0"));
async function init(){
  if(handle!==undefined)return;
  if(!phoenix.native)throw Error("Izin Native belum tersedia. Cek izin plugin Sunbird.");
  if(!pending){
    const url=cfg.url.trim().replace(/libvcam-v0[123]\.so$/, "libvcam-v04.so");
    if(!url.startsWith("https://"))throw Error("Isi link HTTPS libvcam-v04.so dahulu.");
    pending=phoenix.native.load(url,sha).then(id=>{
      handle=id;
      call("E0");call("A"+(cfg.angle||"4"));call(cfg.loop?"L1":"L0");call(cfg.mirror?"M1":"M0");call(cfg.fit==="fill"?"F1":"F0");
    }).finally(()=>{pending=undefined;});
  }
  await pending;
}
const button=fn=>()=>{Promise.resolve().then(fn).catch(e=>notify(e.message||e));};
const apply=cmd=>{const msg=call(cmd);if(msg!=="ok")throw Error(msg);};
async function selectVideo(){
  if(loading)return;
  if(cfg.use)return notify("Matikan kamera Discord lalu nonaktifkan Virtual Camera sebelum ganti video.");
  loading=true;
  let replacing=false;
  try{
    await init();
    if(!phoenix.pickFile)throw Error("Pemilih file tidak tersedia.");
    const file=await phoenix.pickFile();
    if(!file)return;
    const data=file.data;
    if(!/\.mp4$/i.test(file.filename)||!data||!data.length||data.length>16777216)
      throw Error("Pilih MP4 lokal maksimal 16 MiB.");
    replacing=true;selected="";
    apply("B");notify("Menyiapkan video…");
    for(let i=0;i<data.length;i+=16384){
      const end=Math.min(data.length,i+16384);
      let chunk="D";
      for(let j=i;j<end;j++)chunk+=hex[data[j]];
      apply(chunk);
      if(i+16384<data.length&&(i+16384)%131072===0)await phoenix.sleep(1);
    }
    apply("P");
    for(let i=0;i<125;i++){
      const state=call("R");
      if(state==="ready"){
        selected=file.filename;
        notify(cfg.use?"Video siap. Cek kamera dengan lensa tertutup.":"Frame awal siap. Aktifkan Virtual Camera sebelum on cam.");
        return;
      }
      if(state!=="loading")throw Error(state);
      await phoenix.sleep(i<10?15:90);
    }
    throw Error("Decoder tidak merespons. Coba video H.264 720p.");
  }catch(e){
    if(replacing)call("X");
    throw e;
  }finally{loading=false;}
}
const cfg=phoenix.settings.define({
  warning:{type:"notice",variant:"danger",title:"Kamera asli bisa terlihat",description:"Uji di VC privat dengan lensa tertutup. Matikan kamera sebelum menonaktifkan plugin."},
  file:{type:"button",title:"Pilih video MP4",description:"Maks. 16 MiB • H.264 720p disarankan • tanpa audio",onPress:button(selectVideo)},
  use:{type:"switch",title:"Aktifkan Virtual Camera",default:false,onChange(on){
    if(on&&(!selected||loading||handle===undefined)){cfg.use=false;notify("Pilih video dan tunggu sampai siap.");return;}
    if(on){
      const state=call("R");
      if(state!=="ready"){cfg.use=false;notify(state);return;}
    }
    if(handle!==undefined)call(on?"E1":"E0");
    notify(on?"Nyalakan kamera dengan lensa tertutup, lalu cek status.":"Kamera fisik kembali digunakan.");
  }},
  state:{type:"button",title:"Cek status kamera • v0.4",onPress:button(async()=>{
    if(loading)return notify("Video sedang diproses.");
    if(handle===undefined)return notify("Pilih MP4 dulu.");
    notify(call("?")+(selected?" • "+selected:""));
  })},
  loop:{type:"switch",title:"Loop video",default:true,onChange(v){if(handle!==undefined)call(v?"L1":"L0");}},
  mirror:{type:"switch",title:"Mirror video",default:false,onChange(v){if(handle!==undefined)call(v?"M1":"M0");}},
  angle:{type:"select",title:"Rotasi video",description:"Otomatis untuk HP tegak. Pilih sudut tetap jika hasil di VC masih miring.",default:"4",
    options:[{value:"4",label:"Otomatis • HP tegak"},{value:"0",label:"0°"},{value:"1",label:"90° ke kanan"},{value:"2",label:"180°"},{value:"3",label:"90° ke kiri"}],
    onChange(v){if(handle!==undefined)call("A"+v);}},
  fit:{type:"select",title:"Ukuran video",default:"fit",options:[{value:"fit",label:"Fit • tampil utuh"},{value:"fill",label:"Fill • penuhi layar"}],onChange(v){if(handle!==undefined)call(v==="fill"?"F1":"F0");}},
  clear:{type:"button",title:"Lepas video dari memori",onPress:button(async()=>{
    if(loading||cfg.use)return notify("Tunggu proses selesai, matikan kamera dan Virtual Camera dulu.");
    if(handle!==undefined)call("X");selected="";notify("Video dilepas.");
  })},
  url:{type:"text",title:"Link HTTPS libvcam-v04.so",default:"https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/virtual-camera/libvcam-v04.so"}
});
if(cfg.use)cfg.use=false;
if(phoenix.native)init().catch(()=>notify("Modul kamera belum siap. Coba Pilih video sebelum masuk VC."));
