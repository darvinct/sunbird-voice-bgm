const fs=require("fs"),vm=require("vm"),assert=require("assert");
let ui,received="",events=[],messages=[];
const bytes=Buffer.alloc(17001,211);
const phoenix={settings:{define(s){ui=s;return {level:15,loop:false,url:"https://example.org/libbgm.so"}}},
 ui:{toast(t){messages.push(t)}},native:{async load(){return 0},call(id,name,arg){
 if(arg.startsWith("D"))received+=arg.slice(1);else events.push(arg);return "ok"}},
 async pickFile(){return {filename:"test.mp3",data:bytes}},async sleep(){}};
vm.runInNewContext(fs.readFileSync("voice-bgm.js","utf8"),{phoenix});
ui.file.onPress();
setImmediate(()=>{assert.equal(received,bytes.toString("hex"));assert(messages.includes("Siap • test.mp3"));
 ui.play.onPress();ui.pause.onPress();ui.stop.onPress();
 setImmediate(()=>{assert.deepEqual(events,["V7","L0","B","F","P","H","S"]);console.log("PASS")})});
