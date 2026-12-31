#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
typedef size_t Z;
typedef unsigned char Byte;
typedef struct {unsigned version; Z ctx; void (*log)(Z,unsigned,const Byte*,Z);
 int (*hook)(Z,void*,void*,void**);} Api;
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
static _Atomic int busy;
static int lock(void){return !__c11_atomic_exchange(&busy,1,5);}
static void unlock(void){busy=0;}
#define MAX (16*1024*1024)
#define SAMPLES (48000*480)
static Byte raw[MAX];
static short pcm[SAMPLES];
static mp3dec_t dec;
static int used,offset,total,hz,playing,volume=15,repeat;
static double cursor;
static void *stream;
static long last;
static void mix(void *s,void *out,int n){
 if(!active||!out||n<=0||n>32768||direction(s)!=1||preset(s)!=7)return;
 int r=rate(s),ch=channels(s),fmt=format(s);
 if(r<8000||r>192000||ch<1||ch>2||(fmt!=1&&fmt!=2)||!lock())return;
 long t=now();
 if(!active){unlock();return;}
 if(stream!=s||t-last>650){stream=s;playing=0;}
 last=t;
 for(int i=0;playing&&i<n;i++){
  if(cursor>=total){cursor=0;if(!repeat){playing=0;break;}}
  int j=(int)cursor;
  float x=pcm[j]+(pcm[j+1<total?j+1:j]-pcm[j])*(cursor-j);
  x*=volume*0.01f;
  for(int c=0;c<ch;c++){
   int k=i*ch+c;
   if(fmt==1){int v=((short*)out)[k]+(int)x;
    ((short*)out)[k]=v>32767?32767:v< -32768?-32768:v;}
   else {float v=((float*)out)[k]+x/32768.f;
    ((float*)out)[k]=v>1?1:v< -1?-1:v;}
  }
  cursor+=(double)hz/r;
 }
 unlock();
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
  if(targets[i]==f||__c11_atomic_compare_exchange_strong(&targets[i],&empty,f,5,5)){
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
 active=ok;return ok?0:4;
}
EXPORT void sunbird_native_unload(void){
 active=0;while(!lock()){}
 playing=total=used=offset=hz=0;cursor=last=0;stream=0;unlock();
}
static const char* decode(void){
 for(int i=0;i<64&&offset<used;i++){
  short buf[2304];mp3dec_frame_info_t info={0};
  int n=mp3dec_decode_frame(&dec,raw+offset,used-offset,buf,&info);
  if(info.frame_bytes<=0){offset=used;break;}
  offset+=info.frame_bytes;
  if(!n)continue;
  if((hz&&hz!=info.hz)||info.hz<8000||info.hz>48000||info.channels<1||info.channels>2||total+n>info.hz*480){
   total=0;return "MP3 berubah format atau lebih dari 8 menit";}
  hz=info.hz;
  for(int j=0;j<n;j++)pcm[total++]=info.channels==1?buf[j]:(buf[2*j]+buf[2*j+1])/2;
 }
 if(offset<used)return "more";
 return total?"ok":"MP3 tidak terbaca";
}
static int hex(Byte b){return b>='0'&&b<='9'?b-48:b>='a'&&b<='f'?b-87:-1;}
static const char* command(const Byte*p,Z len){
 if(!len)return "Data kosong";
 int live=stream&&now()-last<650;
 switch(p[0]){
 case 'B':playing=total=used=offset=hz=0;cursor=0;mp3dec_init(&dec);break;
 case 'D':
  if((len-1)%2||(len-1)/2>MAX-used)return "File terlalu besar";
  for(Z i=1;i<len;i+=2){int a=hex(p[i]),b=hex(p[i+1]);if(a<0||b<0)return "Data salah";raw[used++]=a*16+b;}break;
 case 'F':return decode();
 case 'V':if(len==2&&p[1]>=40&&p[1]<=90)volume=p[1]-40;break;
 case 'L':repeat=len==2&&p[1]=='1';break;
 case 'P':if(!live)return "Input AAudio belum terdeteksi. Coba masuk ulang VC.";
  if(!total||offset<used)return "Pilih MP3 dulu";
  playing=1;return "BGM berjalan";
 case 'H':playing=0;return "Dijeda";
 case 'S':playing=0;cursor=0;return "Berhenti";
 case '?':return !live?"Input AAudio komunikasi tidak terdeteksi":playing?"Mic + BGM sedang dicampur":"Input terdeteksi, BGM diam";
 }
 return "ok";
}
EXPORT void bgm(const Byte*p,Z len,Reply reply,void*slot){
 while(!lock()){}
 const char*msg=command(p,len);unlock();reply(slot,(const Byte*)msg,strlen(msg));
}
