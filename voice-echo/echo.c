#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
typedef size_t Z;
typedef unsigned char Byte;
typedef struct {unsigned version; Z ctx; void (*log)(Z,unsigned,const Byte*,Z);
 int (*hook)(Z,void*,void*,void**);
 int (*unhook)(Z,void*);
 int (*query)(Z,const Byte*,Z,void(*)(void*,const Byte*,Z),void*);} Api;
typedef void (*Reply)(void*,const Byte*,Z);
typedef int (*Callback)(void*,void*,void*,int);
typedef int (*Get)(void*);
extern void *dlopen(const char*,int);
extern void *dlsym(void*,const char*);
struct Stamp {long sec,ns;};
extern int clock_gettime(int,struct Stamp*);
static long now(void){struct Stamp t={0};clock_gettime(1,&t);return t.sec*1000+t.ns/1000000;}
static Get rate,channels,format,direction,preset;
static int (*read0)(void*,void*,int,int64_t);
static void (*set0)(void*,Callback,void*);
static _Atomic(Callback) targets[8];
static _Atomic int active;
static atomic_flag busy=ATOMIC_FLAG_INIT;
static _Atomic long last;
static float line[192000]; // 500 ms, stereo
static int pos,filled,ms=200,wet=40,feedback=30,hz,count,kind;
static void *stream;
static void reset(void){
 pos=filled=0;last=0;stream=NULL;
}
static float clamp(float v){
 return v>1?1:v< -1?-1:v;
}
static void mix(void *s,void *out,int n){
 if(!active||!out||n<=0||n>32768||direction(s)!=1||preset(s)!=7)return;
 int r=rate(s),ch=channels(s),fmt=format(s);
 if(r<8000||r>192000||ch<1||ch>2||(fmt!=1&&fmt!=2))return;
 if(atomic_flag_test_and_set(&busy))return;
 if(active){
  long t=now();
  if(stream!=s||t-last>=500||hz!=r||count!=ch||kind!=fmt)reset();
  last=t;stream=s;hz=r;count=ch;kind=fmt;
  int len=((ms*r+500)/1000)*ch;
  float amount=wet*.01f,decay=feedback*.01f;
  for(int i=0;i<n*ch;i++){
   float x=fmt==1?((short*)out)[i]/32768.f:((float*)out)[i];
   float tail=filled<len?0:line[pos];
   line[pos]=clamp(x+decay*tail);
   if(filled<len)filled++;
   if(++pos==len)pos=0;
   float y=clamp(x+amount*tail);
   if(fmt==1)((short*)out)[i]=y>=1?32767:(int)(32768*y);
   else ((float*)out)[i]=y;
  }
 }
 atomic_flag_clear(&busy);
}
static int reading(void*s,void*b,int n,int64_t timeout){
 int got=read0(s,b,n,timeout);
 if(got>0&&got<=n)mix(s,b,got);
 return got;
}
// Sunbird keeps the module mapped. Existing callbacks forward unchanged after unload.
#define WRAP(i) static int cb##i(void*s,void*u,void*b,int n){mix(s,b,n);Callback f=targets[i];return f(s,u,b,n);}
WRAP(0) WRAP(1) WRAP(2) WRAP(3) WRAP(4) WRAP(5) WRAP(6) WRAP(7)
static Callback wrappers[]={cb0,cb1,cb2,cb3,cb4,cb5,cb6,cb7};
static void setting(void*builder,Callback f,void*u){
 if(f)for(int i=0;i<8;i++){
  Callback empty=0;
  if(targets[i]==f||atomic_compare_exchange_strong(&targets[i],&empty,f)){
   f=wrappers[i];break;
  }
 }
 set0(builder,f,u);
}
#define EXPORT __attribute__((visibility("default")))
EXPORT int sunbird_native_init(const Api*a){
 if(!a||a->version!=1)return 1;
 void*h=dlopen("libaaudio.so",2);if(!h)return 2;
 #define GET(v,name) if(!(v=dlsym(h,"AAudioStream_get" #name)))return 3
 GET(rate,SampleRate);GET(channels,ChannelCount);GET(direction,Direction);
 GET(preset,InputPreset);GET(format,Format);
 void *rd=dlsym(h,"AAudioStream_read"),*cb=dlsym(h,"AAudioStreamBuilder_setDataCallback");
 int ok=rd&&!a->hook(a->ctx,rd,reading,(void**)&read0);
 if(cb&&!a->hook(a->ctx,cb,setting,(void**)&set0))ok=1;
 return ok?0:4;
}
static void configure(int delay,int level,int decay){
 while(atomic_flag_test_and_set(&busy)){}
 if(!level||ms!=delay)reset();
 ms=delay;wet=level;feedback=decay;active=level>0;
 if(!level){
  volatile float *p=line;
  for(int i=0;i<192000;i++)p[i]=0;
 }
 atomic_flag_clear(&busy);
}
EXPORT void sunbird_native_unload(void){configure(200,0,0);}
// Three fixed-width decimal fields: delay in ms, wet %, feedback %.
EXPORT void echo(const Byte*p,Z n,Reply reply,void*slot){
 #define SAY(s) do{reply(slot,(const Byte*)(s),sizeof(s)-1);return;}while(0)
 if(n==1&&p[0]=='?'){
  if(!active)SAY("off");
  long t=last;
  if(t&&now()-t<650)SAY("live");
  SAY("waiting");
 }
 if(n!=9)SAY("error");
 int v[3]={0};
 for(int i=0;i<9;i++){
  if(p[i]<'0'||p[i]>'9')SAY("error");
  v[i/3]=v[i/3]*10+p[i]-'0';
 }
 if(v[0]<50||v[0]>500||v[1]>100||v[2]>70)SAY("error");
 configure(v[0],v[1],v[2]);
 SAY("ok");
}
