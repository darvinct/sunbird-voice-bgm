const fs=require("fs"),vm=require("vm"),assert=require("assert"),crypto=require("crypto");
const sha=crypto.createHash("sha256").update(fs.readFileSync("libvcam-v04.so")).digest("hex");
const tick=()=>new Promise(r=>setImmediate(r));
let ui,settings,data="",messages=[],events=[],ready=true;
let file={filename:"local.mp4",data:Buffer.alloc(32769,134)};
const phoenix={settings:{define(s){ui=s;return settings={url:"https://example.org/virtual-camera/libvcam-v01.so",loop:true,mirror:false,fit:"fit",use:true};}},
 ui:{toast(m){messages.push(m)}},native:{async load(url,h){assert.equal(h,sha);assert(url.endsWith("libvcam-v04.so"));return 0;},
 call(id,key,arg){assert.equal(key,"vcam");if(arg[0]==="D")data+=arg.slice(1);else events.push(arg);
 if(arg==="R")return ready?"ready":"Error";return "ok";}},
 async pickFile(){return file;},async sleep(){}};
vm.runInNewContext(fs.readFileSync("virtual-camera.js","utf8"),{phoenix});
(async()=>{
 assert(!settings.use);
 ui.file.onPress();await tick();assert.equal(data,file.data.toString("hex"));
 ui.use.onChange(true);ui.loop.onChange(false);ui.mirror.onChange(true);ui.fit.onChange("fill");
 assert.deepEqual(events,["E0","A4","L1","M0","F0","B","P","R","R","E1","L0","M1","F1"]);
 ready=false;ui.use.onChange(true);assert(!settings.use);assert.equal(events.pop(),"R");ready=true;
 ui.angle.onChange("3");assert.equal(events.pop(),"A3");file.filename="bad.txt";ui.file.onPress();await tick();assert(messages.pop().includes("MP4"));
 file.filename="new.mp4";ready=false;ui.file.onPress();await tick();assert.equal(events.pop(),"X");
 console.log("PASS: settings, digest, MP4 chunks, invalid input, decoder error");
})().catch(e=>{console.error(e);process.exitCode=1});
