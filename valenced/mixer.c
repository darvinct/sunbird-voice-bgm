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
static _Atomic int busy;
static int lock(void){return !__c11_atomic_exchange(&busy,1,5);}
static void unlock(void){busy=0;}
#define MAX (16*1024*1024)
#define SAMPLES (48000*480)
static Byte raw[MAX];
// Exactly one worker writes the spare deck. Only the audio thread reads
// the outgoing deck while blending. A swap moves pointers, never PCM data.
static short banks[2][SAMPLES],*pcm=banks[0],*spare=banks[1];
static int prepared,preparedHz,staging,queued,changed,fadeSecs=2;
static double oldAt,blend=1,blendRate;
static int oldLength,oldHz;
static mp3dec_t dec;
static int used,offset,total,hz,playing,volume=15,repeat;
static double cursor;
static void *stream;
static int isJava,readInstalled,callbackInstalled;
static _Atomic long lastAA;

static _Atomic int callbackSet;

static long last;
#define FRESH_MS 650
#define GRACE_MS 3000
static _Atomic long otherInput,badFormat;
static int pausedByInput,canContinue;
// Uncompressed audio stays in memory. Store only the MP3 the user chose.
// All file operations are on the plugin control thread, never the audio callback.
extern int open(const char*,int,...),close(int),fsync(int),unlink(const char*),mkdir(const char*,unsigned),rename(const char*,const char*);
extern long read(int,void*,Z),write(int,const void*,Z);
static char folder[4096];
static Z prefix;
static void setHome(void *slot,const Byte*data,Z n){
 (void)slot;
 const char tail[]="/voice-bgm-tracks";
 prefix=0;
 if(!data||!n||data[0]!='/'||n+sizeof tail+30>=sizeof folder)return;
 memcpy(folder,data,n);memcpy(folder+n,tail,sizeof tail);
 prefix=n+sizeof tail-1;
}
static int keyPath(char *path,const Byte*key,Z n){
 if(!prefix||n!=16)return 0;
 for(Z i=0;i<n;i++)if(!((key[i]>='0'&&key[i]<='9')||(key[i]>='a'&&key[i]<='f')))return 0;
 memcpy(path,folder,prefix);path[prefix]='/';memcpy(path+prefix+1,key,16);
 memcpy(path+prefix+17,".mp3",5);return 1;
}
static void trackKey(char key[17],const Byte*data,int n){
 static const char symbols[]="0123456789abcdef";
 uint64_t v=14695981039346656037ULL;
 for(int i=0;i<n;i++)v=(v^data[i])*1099511628211ULL;
 for(int i=15;i>=0;i--){key[i]=symbols[v&15];v>>=4;}
 key[16]=0;
}
static int equalFile(int fd){
 Byte part[8192];int pos=0;
 while(pos<used){
  long n=read(fd,part,sizeof part);
  if(n<=0||n>used-pos||memcmp(part,raw+pos,n))return 0;
  pos+=n;
 }
 return read(fd,part,1)==0;
}
static const char* saveTrack(char key[17]){
 if(!prefix||!used||!prepared||offset!=used)return "Penyimpanan belum siap";
 char path[4096],tmp[4096];
 trackKey(key,raw,used);keyPath(path,(const Byte*)key,16);
 mkdir(folder,0700);
 int old=open(path,0);
 if(old>=0){
  int same=equalFile(old);close(old);
  return same?key:"Salinan berbeda atau rusak";
 }
 memcpy(tmp,path,prefix+21);memcpy(tmp+prefix+21,".part",6);
 unlink(tmp);
 int fd=open(tmp,1|64|128,0600); // O_WRONLY | O_CREAT | O_EXCL
 if(fd<0)return "Gagal membuat salinan lokal";
 int pos=0;
 while(pos<used){
  long count=write(fd,raw+pos,used-pos);
  if(count<=0)break;
  pos+=count;
 }
 int ok=pos==used&&fsync(fd)==0;
 if(close(fd)||!ok||rename(tmp,path)){unlink(tmp);return "Gagal menyimpan. Cek ruang HP.";}
 return key;
}
static const char* trackFile(const Byte*p,Z n){
 char path[4096],key[17];
 if(!keyPath(path,p+1,n-1))return "ID lagu tidak valid";
 if(*p=='X')return unlink(path)==0?"ok":"Salinan tidak bisa dihapus";
 if(!staging||used)return "Mixer belum siap";
 int fd=open(path,0);
 if(fd<0)return "Salinan lokal hilang";
 int pos=0;
 while(pos<MAX){
  long count=read(fd,raw+pos,MAX-pos);
  if(count<=0)break;
  pos+=count;
 }
 Byte extra;
 int ok=pos>0&&read(fd,&extra,1)==0;
 close(fd);trackKey(key,raw,pos);
 if(!ok||memcmp(key,p+1,16))return "Salinan lokal rusak";
 used=pos;return "ok";
}

static const char *inputStatus(long t){
 if(badFormat && t-badFormat<FRESH_MS)return "AAudio aktif, format mic belum didukung";
 if(otherInput && t-otherInput<FRESH_MS)return "A02 • preset AAudio bukan mic komunikasi";
 if(stream)return "Input VC terhenti. Cek mute atau sambungkan ulang VC.";
 if(!readInstalled||!callbackInstalled)return "A03 • Dukungan AAudio parsial. Cek jalur mic.";
 return "A01 • Mic belum terdeteksi. Masuk ulang VC lalu unmute.";
}
// Local output uses only decoded music, before applying the VC gain.
// Queue is protected by the existing nonblocking audio lock.
#define CAP 8192
static short queue[CAP];
static unsigned put,take;
static int phase,listen=1,localGain=25;
static void *aa,*speaker;
static int (*closeStream)(void*);
static Get stateOf;
static void flushMusic(void){put=take=0;phase=0;}
static void enqueue(float sample,int r){
 phase+=48000;
 while(phase>=r){
  phase-=r;
  if(put-take>=CAP)take=put-2400;
  queue[put++%CAP]=(short)sample;
 }
}
static int render(void*s,void*u,void*b,int n){
 if(n<=0)return 0;
 short *dst=b;
 memset(dst,0,(Z)n*sizeof(short));
 if(!active||!lock())return 0;
 if(listen&&now()-last<FRESH_MS){
  for(int i=0;i<n&&take!=put;i++)dst[i]=(int)queue[take++%CAP]*localGain/100;
 }
 unlock();return 0;
}
// Called on the plugin control thread, never from either audio callback.
static void closeOutput(void){
 if(speaker){closeStream(speaker);speaker=0;}
}
static int openOutput(void){
 if(speaker&&stateOf(speaker)!=13)return 1;
 closeOutput();
 if(!aa)return 0;
 int (*create)(void**)=dlsym(aa,"AAudio_createStreamBuilder");
 int (*destroy)(void*)=dlsym(aa,"AAudioStreamBuilder_delete");
 int (*open)(void*,void**)=dlsym(aa,"AAudioStreamBuilder_openStream");
 int (*start)(void*)=dlsym(aa,"AAudioStream_requestStart");
 closeStream=dlsym(aa,"AAudioStream_close");
 stateOf=dlsym(aa,"AAudioStream_getState");
 void (*callback)(void*,Callback,void*)=dlsym(aa,"AAudioStreamBuilder_setDataCallback");
 #define SETTER(prop) void (*set##prop)(void*,int)=dlsym(aa,"AAudioStreamBuilder_set" #prop)
 SETTER(SampleRate);SETTER(ChannelCount);SETTER(Format);SETTER(Usage);
 if(!create||!destroy||!open||!start||!closeStream||!stateOf||!callback||
    !setSampleRate||!setChannelCount||!setFormat||!setUsage)return 0;
 void *builder=0,*out=0;
 if(create(&builder)!=0)return 0;
 setSampleRate(builder,48000);setChannelCount(builder,1);setFormat(builder,1);
 setUsage(builder,2); // VOICE_COMMUNICATION, follow call routing
 callback(builder,render,0);
 int result=open(builder,&out);destroy(builder);
 if(result||!out)return 0;
 speaker=out;
 if(rate(out)!=48000||channels(out)!=1||format(out)!=1||start(out)!=0){
  closeOutput();return 0;
 }
 return 1;
}

static float sample(const short *data,int len,double pos){
 int j=(int)pos;
 float v=data[j];
 return v+(data[j+1<len?j+1:j]-v)*(pos-j);
}
// The transition length is limited by both clips. A smoothstep curve has
// zero slope at both ends and complementary gains sum to one.
static void swapDeck(int resume){
 double seconds=fadeSecs;
 if(hz&&seconds>(total-cursor)/hz)seconds=(total-cursor)/hz;
 if(seconds>0.5*prepared/preparedHz)seconds=0.5*prepared/preparedHz;
 blend=1;
 if(resume&&playing&&seconds>0&&hz){
  oldAt=cursor;oldLength=total;oldHz=hz;blend=0;blendRate=1/seconds;
 }
 short *tmp=pcm;pcm=spare;spare=tmp;
 total=prepared;hz=preparedHz;cursor=0;
 prepared=preparedHz=queued=staging=canContinue=0;
 playing=resume;
 if(!resume)flushMusic();
}
static void interruptPlayback(void){
 playing=canContinue=queued=0;blend=1;flushMusic();
}
static void mixPcm(void *s,void *out,int n,int r,int ch,int fmt,int java){
 if(!active||!s||!out||n<=0||n>32768)return;
 if(r<8000||r>192000||ch<1||ch>2||(fmt!=1&&fmt!=2)){badFormat=now();return;}
 if(!lock())return;
 long t=now();
 if(!active||(java&&lastAA&&t-lastAA<FRESH_MS)){unlock();return;}
 if(!java)lastAA=t;
 if(stream!=s||java!=isJava||t-last>=GRACE_MS){
  isJava=java;
  canContinue=0;
  if(playing)pausedByInput=1;
  stream=s;interruptPlayback();
 }else if(t-last>=FRESH_MS)flushMusic();
 last=t;
 for(int i=0;playing&&i<n;i++){
  if(queued&&!repeat&&total-cursor<=fadeSecs*hz){
   swapDeck(1);changed=1;
  }
  if(cursor>=total){cursor=0;blend=1;if(!repeat){playing=0;break;}}
  float x=sample(pcm,total,cursor);
  if(blend<1&&oldAt<oldLength){
   float u=(float)blend;u=u*u*(3-2*u);
   x=sample(spare,oldLength,oldAt)*(1-u)+x*u;
   oldAt+=(double)oldHz/r;blend+=blendRate/r;
   if(oldAt>=oldLength)blend=1;
  }
  if(listen)enqueue(x,r);
  x=(x*volume)/100.0f;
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
static void mix(void *s,void *out,int n){
 if(!active||!out||n<=0||n>32768||direction(s)!=1)return;
 int source=preset(s);
 if(source!=7){otherInput=now();return;}
 mixPcm(s,out,n,rate(s),channels(s),format(s),0);
}
// Android's communication AudioRecord is a fallback only while AAudio is idle.
__attribute__((visibility("default")))
void bgm_record(int session,void *out,int frames,int r,int ch,int fmt){
 if(session<=0)return;
 mixPcm((void*)(uintptr_t)(unsigned)session,out,frames,r,ch,fmt,1);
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
 if(f&&f!=render)for(int i=0;i<8;i++){
  Callback empty=0;
  if(targets[i]==f||__c11_atomic_compare_exchange_strong(&targets[i],&empty,f,5,5)){
   callbackSet=1;f=wrappers[i];break;
  }
 }
 set0(builder,f,u);
}
#define EXPORT __attribute__((visibility("default")))
EXPORT int sunbird_native_init(const Api*a){
 if(!a||a->version!=1)return 1;
 prefix=0;
 if(a->query)a->query(a->ctx,(const Byte*)"home",4,setHome,0);
 void*h=dlopen("libaaudio.so",2);if(!h)return 2;
 #define GET(v,name) if(!(v=dlsym(h,"AAudioStream_get" #name)))return 3
 GET(rate,SampleRate);GET(channels,ChannelCount);GET(direction,Direction);
 GET(preset,InputPreset);GET(format,Format);
 void *rd=dlsym(h,"AAudioStream_read"),*cb=dlsym(h,"AAudioStreamBuilder_setDataCallback");
 readInstalled=rd&&!a->hook(a->ctx,rd,reading,(void**)&read0);
 callbackInstalled=cb&&!a->hook(a->ctx,cb,setting,(void**)&set0);
 int ok=readInstalled||callbackInstalled;
 aa=h;active=ok;return ok?0:4;
}
EXPORT void sunbird_native_unload(void){
 active=0;closeOutput();while(!lock()){}
 interruptPlayback();changed=staging=prepared=preparedHz=0;
 flushMusic();playing=total=used=offset=hz=0;cursor=last=0;stream=0;lastAA=otherInput=badFormat=pausedByInput=callbackSet=isJava=0;unlock();
}
static const char* decode(void){
 for(int i=0;i<64&&offset<used;i++){
  short buf[2304];mp3dec_frame_info_t info={0};
  int n=mp3dec_decode_frame(&dec,raw+offset,used-offset,buf,&info);
  if(info.frame_bytes<=0){offset=used;break;}
  offset+=info.frame_bytes;
  if(!n)continue;
  if((preparedHz&&preparedHz!=info.hz)||info.hz<8000||info.hz>48000||info.channels<1||info.channels>2||prepared+n>info.hz*480){
   prepared=0;return "MP3 berubah format atau lebih dari 8 menit";}
  preparedHz=info.hz;
  for(int j=0;j<n;j++)spare[prepared++]=info.channels==1?buf[j]:(buf[2*j]+buf[2*j+1])/2;
 }
 if(offset<used)return "more";
 return prepared?"ok":"MP3 tidak terbaca";
}
static int hex(Byte b){return b>='0'&&b<='9'?b-48:b>='a'&&b<='f'?b-87:-1;}
static const char* prepare(const Byte*p,Z len){
 switch(*p){
 case 'D':
  if(!staging)return "Belum siap";
  if((len-1)%2||(len-1)/2>MAX-used)return "File terlalu besar";
  for(Z i=1;i<len;i+=2){int a=hex(p[i]),b=hex(p[i+1]);if(a<0||b<0)return "Data salah";raw[used++]=a*16+b;}break;
 case 'F':return staging?decode():"Belum siap";
 }
 return "ok";
}
static const char* command(const Byte*p,Z len){
 if(!len)return "Data kosong";
 long t=now();
 int live=stream&&t-last<FRESH_MS;
 if(playing&&t-last>=GRACE_MS){interruptPlayback();pausedByInput=1;}
 if(p[0]=='B'||p[0]=='H'||p[0]=='S')pausedByInput=0;
 switch(p[0]){
 case 'M':listen=len==2&&p[1]=='1';flushMusic();break;
 case 'G':if(len==2&&p[1]>=35&&p[1]<=115)localGain=p[1]-35;break;
 case 'T':
  if(pausedByInput)return "paused";
  if(!live)flushMusic();
  return playing||(listen&&take!=put)?"on":"off";
 case 'B':
  if(queued||changed)return "Antrean belum sinkron";
  if(blend<1&&playing&&live){
   if(len==1&&blendRate<12.5)blendRate=12.5;
   return "fade";
  }
  blend=1;
  canContinue=playing&&live;staging=1;
  prepared=preparedHz=used=offset=0;mp3dec_init(&dec);break;
 case 'Z':interruptPlayback();total=hz=0;cursor=0;changed=staging=0;break;
 case 'C':case 'Y':
  if(*p=='C')queued=0;
  if(changed){changed=0;return "changed";}
  return queued?"queued":"none";
 case 'W':
  if(len!=2||p[1]<'0'||p[1]>'3')return "Durasi tidak valid";
  fadeSecs=p[1]-'0';break;
 case 'U':
  if(!staging||!prepared||offset!=used||!canContinue||!playing||!live||repeat)return "skip";
  staging=0;queued=1;return "queued";
 case 'J':{
  if(!total||!hz)return "Pilih MP3 dulu";
  if(len<2||len>7)return "Posisi tidak valid";
  long ms=0;
  for(Z i=1;i<len;i++){
   if(p[i]<'0'||p[i]>'9')return "Posisi tidak valid";
   ms=ms*10+p[i]-'0';
  }
  long frame=ms*hz/1000;
  cursor=frame>=total?total-1:frame;blend=1;
  flushMusic();break;
 }
 case 'V':{
  if(len<2||len>4)return "Volume tidak valid";
  int pct=0;
  for(Z i=1;i<len;i++){
   if(p[i]<'0'||p[i]>'9')return "Volume tidak valid";
   pct=pct*10+p[i]-'0';
  }
  if(pct>100)return "Volume di atas 100%";
  volume=pct;break;
 }
 case 'L':repeat=len==2&&p[1]=='1';if(repeat)queued=0;break;
 case 'N':
  if(!staging||!prepared||offset!=used)return "Lagu belum siap";
  swapDeck(canContinue&&live);
  return playing?"BGM berjalan":"Siap";
 case 'P':
  canContinue=0;
  if(!total)return "Pilih MP3 dulu";
  if(!live)return "waiting";
  pausedByInput=0;
  if(!playing)flushMusic();
  playing=1;return "BGM berjalan";
 case 'H':queued=0;canContinue=0;flushMusic();playing=0;return "Dijeda";
 case 'S':interruptPlayback();cursor=0;return "Berhenti";
 case 'I':
  if(live)return isJava?"AudioRecord":"AAudio";
  return !callbackInstalled?"A03 • callback tidak terpasang":!readInstalled?"A03 • read tidak terpasang":callbackSet?"A01 • callback terdaftar, mic belum aktif":"A01 • belum ada frame mic";
 case '?':return !live?inputStatus(t):pausedByInput?"Mic kembali. Tekan Putar / lanjut.":playing?"Mic + BGM sedang dicampur":"Input terdeteksi, BGM diam";
 }
 return "ok";
}
EXPORT void bgm(const Byte*p,Z len,Reply reply,void*slot){
 // D/F are serialized on the loader worker. They access only staging
 // memory, so neither file conversion nor MP3 decoding holds the audio lock.
 if(len&&(*p=='D'||*p=='F')){
  const char *msg=prepare(p,len);reply(slot,(const Byte*)msg,strlen(msg));return;
 }
 if(len&&(p[0]=='K'||p[0]=='R'||p[0]=='X')){
  char key[17];
  const char *result=p[0]=='K'?saveTrack(key):trackFile(p,len);
  reply(slot,(const Byte*)result,strlen(result));return;
 }
 while(!lock()){}
 // Snapshot under the same lock as mixing. No allocation on the audio thread.
 if(len==1&&p[0]=='Q'){
  int valid=total>0&&hz>0;
  long elapsed=valid?(long)(cursor*1000/hz):0;
  long duration=valid?((long)total*1000+hz-1)/hz:0;
  int live=stream&&now()-last<FRESH_MS,playingNow=playing;
  unlock();
  Byte answer[15]="000000,000000,0";
  for(int i=5;i>=0;i--){answer[i]='0'+elapsed%10;answer[i+7]='0'+duration%10;elapsed/=10;duration/=10;}
  answer[14]='0'+live+2*playingNow;
  reply(slot,answer,sizeof answer);return;
 }
 const char*msg=command(p,len);
 int want=listen&&(playing||take!=put);
 int manage=len&&(p[0]=='P'||p[0]=='N'||p[0]=='M'||p[0]=='Z'||p[0]=='S'||p[0]=='H'||p[0]=='T');
 unlock();
 if(manage){
  if(!want)closeOutput();
  else if(p[0]=='P'||p[0]=='N'||p[0]=='M'){
   if(!openOutput())msg="BGM VC aktif, output HP gagal. Coba nyalakan ulang Dengar BGM.";
  }else if(p[0]=='T'&&speaker&&stateOf(speaker)==13){
   closeOutput();msg="disconnected";
  }
 }
 reply(slot,(const Byte*)msg,strlen(msg));
}
