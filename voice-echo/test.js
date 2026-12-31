const fs=require("fs"),vm=require("vm"),assert=require("assert"),crypto=require("crypto");
let spec,cfg,events=[],loads=0;
const phoenix={
 settings:{define(s){spec=s;return cfg=Object.fromEntries(Object.entries(s).map(([k,v])=>[k,v.default]));}},
 native:{async load(url,digest){
   loads++;
   assert.equal(digest,crypto.createHash("sha256").update(fs.readFileSync("libecho-v01.so")).digest("hex"));
   return 0;
 },call(id,n,s){assert.equal(n,"echo");events.push(s);return s==="?"?"live":"ok"}},
 ui:{toast(){}},onUnload(){}
};
vm.runInNewContext(fs.readFileSync("voice-echo.js","utf8"),{phoenix});
assert.equal(loads,0);
spec.sing.onPress();
setImmediate(()=>{
 assert.equal(events[0],"200040030");
 cfg.level=65;spec.level.onChange(65);
 assert.equal(events.at(-1),"200065030");
 cfg.on=false;spec.on.onChange(false);
 assert.equal(events.at(-1),"200000030");
 spec.far.onPress();
 assert.equal(events.at(-2),"350055055");
 assert.equal(loads,1);
 console.log("PASS UI");
});
