const fs=require("fs"),vm=require("vm"),assert=require("assert");
let ui,received="",events=[],messages=[];
const bytes=Buffer.alloc(17001,211);
const phoenix={settings:{define(s){ui=s;return {level:15,monitor:true,localLevel:25,loop:false,url:"https://example.org/libbgm.so"}}},
 ui:{toast(t){messages.push(t)}},native:{async load(){return 0},call(id,name,arg){
 if(arg==="T")return "off";if(arg.startsWith("D"))received+=arg.slice(1);else events.push(arg);return "ok"}},
 async pickFile(){return {filename:"test.mp3",data:bytes}},async sleep(){}};
vm.runInNewContext(fs.readFileSync("voice-bgm.js","utf8"),{phoenix});
ui.file.onPress();
setImmediate(()=>{assert.equal(received,bytes.toString("hex"));assert(messages.includes("Siap • test.mp3"));
 assert.equal(ui.level.max,100);ui.level.onChange(100);ui.monitor.onChange(false);ui.localLevel.onChange(10);ui.monitor.onChange(true);ui.play.onPress();ui.pause.onPress();ui.stop.onPress();
 setImmediate(()=>{assert.deepEqual(events,["G<","M1","V15","L0","B","F","V100","M0","G-","M1","P","H","S"]);console.log("PASS")})});

async function retryTest(cancel,limit){
 let cfg,tries=0,notices=[];
 const mock={settings:{define(s){cfg=s;return {early:true,url:"https://example.org/libbgm-v02.so",level:15,localLevel:25}}},
  ui:{toast(s){notices.push(s)}},native:{async load(){return 1},call(id,name,key){
    if(key==="P")return ++tries<=limit?"waiting":"BGM berjalan";
    if(key==="T")return "off";
    if(key==="?")return "diagnostic";
    return "ok";
  }},async sleep(ms){if(cancel&&ms===250){cfg.stop.onPress();await new Promise(r=>setImmediate(r));}}};
 vm.runInNewContext(fs.readFileSync("voice-bgm.js","utf8"),{phoenix:mock});
 await new Promise(r=>setImmediate(r));cfg.play.onPress();
 for(let i=0;i<3;i++)await new Promise(r=>setImmediate(r));
 assert.equal(tries,cancel?1:Math.min(limit+1,17));
 assert.equal(notices.includes("BGM berjalan"),!cancel&&limit<17);
 if(limit>=17)assert(notices.includes("diagnostic"));
}
Promise.all([retryTest(false,3),retryTest(true,3),retryTest(false,99)]).then(()=>console.log("Retry, cancel, timeout PASS"));
