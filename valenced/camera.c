// Valenced Android ARM64, API 30+. Derived from Virtual Camera 0.4.0.
#include <stdint.h>
#include <stddef.h>
extern void *memcpy(void*,const void*,size_t),*memset(void*,int,size_t);
extern size_t strlen(const char*);
typedef unsigned char U;
typedef size_t Z;
typedef void *P;
typedef long I;
typedef struct{unsigned version; Z ctx;void(*log)(Z,unsigned,const U*,Z);int(*hook)(Z,P,P,P*);} Api;
typedef void (*Reply)(P,const U*,Z);
extern P dlopen(const char*,int),dlsym(P,const char*);
extern int memfd_create(const char*,unsigned),close(int),usleep(unsigned),pthread_join(unsigned long,P*);
extern int pthread_create(unsigned long*,P,P(*)(P),P);
extern I write(int,const void*,Z);
extern P malloc(Z);
extern void free(P);
extern int strncmp(const char*,const char*,Z);
struct Stamp{I s,n;};
extern int clock_gettime(int,struct Stamp*);
static I now(void){struct Stamp t={0};clock_gettime(1,&t);return t.s*1000000+t.n/1000;}
#define EXPORT __attribute__((visibility("default")))
#define MAXBYTES (16*1024*1024)
#define PIX (1920*1080)
static _Atomic int enabled,loop=1,mirror,fill,stop,status,ready,guard;
static _Atomic I seen,replaced,observed;
static _Atomic int generation;
static int lock(void){return !__c11_atomic_exchange(&guard,1,5);}
static void enter(void){while(!lock())usleep(100);}
static void leave(void){guard=0;}
static U frames[3][PIX*3/2];
// Slot 0 stays immutable until the user releases the file.
static int current,sw,sh,initialW,initialH;
static _Atomic I started;
static P activeReader;
static int (*seekTo)(P,I,int),(*flushCodec)(P);
typedef struct {int offset,size;I pts;unsigned flags;} Info;
static P (*exNew)(void),(*trackFormat)(P,Z),(*decoder)(const char*);
static int (*exDelete)(P),(*setFd)(P,int,I,I),(*selectTrack)(P,Z);
static Z (*tracks)(P);
static I (*readSample)(P,U*,Z),(*sampleTime)(P),(*input)(P,I),(*output)(P,Info*,I);
static _Bool (*advance)(P),(*getString)(P,const char*,const char**),(*getInt)(P,const char*,int*);
static int (*fmtDelete)(P),(*configure)(P,P,P,P,unsigned),(*begin)(P),(*end)(P),(*destroy)(P);
static U *(*buffer)(P,Z,Z*);
static int (*queue)(P,Z,I,Z,uint64_t,unsigned),(*release)(P,Z,_Bool);
static int (*readerNew)(int,int,int,int,P*),(*getWin)(P,P*),(*capture)(P,P*);
static void (*dropReader)(P),(*dropImage)(P);
typedef int (*Acquire)(P,P*);
typedef int (*Async)(P,P*,int*);
static Acquire latest,next;
static Async latestAsync,nextAsync;
static int (*width)(P,int*),(*height)(P,int*),(*format)(P,int*),(*row)(P,int,int*),(*step)(P,int,int*),(*plane)(P,int,U**,int*);
static int fd=-1,bytes;
static _Atomic int running;
static unsigned long worker;
static int valid(int w,int h){return w>0&&h>0&&w<=1920&&h<=1920&&w*h<=PIX&&!(w%2||h%2);}
typedef struct {int left,top,right,bottom;} Rect;
static int (*cropRect)(P,Rect*);
// Copy the decoder surface into packed I420. Never read physical camera pixels.
static int unpack(P image,int slot,int *pw,int *ph){
 int w=0,h=0;
 if(width(image,&w)||height(image,&h)||w<=0||h<=0||w>4096||h>4096)return 0;
 Rect r={0,0,w,h};
 if(cropRect&&cropRect(image,&r))r=(Rect){0,0,w,h};
 if(r.left<0||r.top<0||r.right>w||r.bottom>h||r.right<=r.left||r.bottom<=r.top)return 0;
 w=r.right-r.left;h=r.bottom-r.top;
 if(!valid(w,h))return 0;

 U *dst=frames[slot];
 for(int k=0;k<3;k++){
  int a=k?w/2:w,b=k?h/2:h,rs=0,ps=0,n=0;U *src=0;
  int x0=r.left>>!!k,y0=r.top>>!!k;
  if(row(image,k,&rs)||step(image,k,&ps)||plane(image,k,&src,&n)||!src||rs<=0||ps<=0||
     (I)(y0+b-1)*rs+(I)(x0+a-1)*ps>=n)return 0;
  src+=(I)y0*rs+(I)x0*ps;
  for(int y=0;y<b;y++){
   if(ps==1)memcpy(dst,src+(I)y*rs,a);
   else for(int x=0;x<a;x++)dst[x]=src[(I)y*rs+(I)x*ps];
   dst+=a;
  }
 }
 *pw=w;*ph=h;return 1;
}
// Quarter turns clockwise. Frame coordinates precede Discord's portrait correction.
static _Atomic int sensorTurns=-1,manualTurns=-1,videoTurns=0;
typedef struct {uint32_t tag;uint8_t type;uint32_t count;const int32_t *values;} Entry;
static _Atomic int ndkOpened;
static int (*cameraOpen)(P,const char*,P,P*);
static int (*characteristics)(P,const char*,P*);
static int (*entryFor)(P,uint32_t,Entry*);
static void (*releaseMetadata)(P),(*setInt)(P,const char*,int32_t);
static int turns(int degrees){
 return degrees%90?0:((degrees/90)%4+4)%4;
}
static int opened(P manager,const char*id,P callbacks,P *device){
 int sensor=-1;P metadata=0;
 if(manager&&id&&!characteristics(manager,id,&metadata)&&metadata){
  Entry e={0};
  // ACAMERA_SENSOR_ORIENTATION, ACAMERA_TYPE_INT32
  if(!entryFor(metadata,(14u<<16)+14u,&e)&&e.type==1&&e.count==1&&e.values&&*e.values%90==0)
   sensor=turns(*e.values);
  releaseMetadata(metadata);
 }
 int rc=cameraOpen(manager,id,callbacks,device);
 if(!rc){sensorTurns=sensor;if(enabled)ndkOpened=1;}
 return rc;
}
static int correction(int w,int h){
 int m=manualTurns,s=sensorTurns;
 if(m>=0)return m;
 if(s>=0)return (4-s)%4;
 // Most front cameras have a 270-degree sensor. No change on upright buffers.
 return w>h?1:0;
}
// The pixel axis for a horizontal reflection in the call depends on camera
// and screen coordinates. The MP4's rotation and user rotation are independent.
enum { FLIP_X=2, FLIP_Y=3 };
static _Atomic int screenTurns,alternate;
static I guideUntil;
static int outputFlip(int on,int sensor,int fallback){
 if(!on)return 0;
 int orientation=sensor<0?fallback:sensor;
 return ((orientation^screenTurns^alternate)&1)?FLIP_Y:FLIP_X;
}
// Opt-in, temporary visual check. One white dot at the left of the video,
// two at the right. Draw only in generated output, never in the stored MP4.
static void directionGuide(U *data,int rs,int ps,int w,int h,int k,int fix,int flip){
 int tw=(fix&1)?h:w,th=(fix&1)?w:h;
 int r=(tw<th?tw:th)/22;
 if(r<1)return;
 int cx=(tw-1)/2,cy=(th-1)/2;
 for(int y=-2*r;y<=2*r;y++)for(int x=-7*r;x<=7*r;x++){
  int a=cx+x,b=cy+y,u,v;
  switch(fix){
   case 1:u=w-1-b;v=a;break;
   case 2:u=w-1-a;v=h-1-b;break;
   case 3:u=b;v=h-1-a;break;
   default:u=a;v=b;break;
  }
  if(flip==FLIP_X)u=w-1-u;
  if(flip==FLIP_Y)v=h-1-v;
  int dx=x<0?x+4*r:x<4*r?x-2*r:x-5*r;
  if(u>=0&&v>=0&&u<w&&v<h)data[v*rs+u*ps]=k?128:dx*dx+y*y<=r*r?235:16;
 }
}
// Scale in display coordinates, after file rotation and before Discord's camera
// correction. Fit is the default. Mode 2 targets a centered desktop tile.
static _Atomic int sarW=1,sarH=1;
static int outWidth,outHeight,viewW,viewH;
typedef struct {int lo,hi,lw,hw,sum;} Span;
// One pass per axis. Integrate the covered area when shrinking; interpolate
// adjacent centers when enlarging. All workspaces are protected by guard.
static Span spans[1920];
static U scaled[1920*1920];
static void axis(int count,int start,int length,int source){
 for(int i=0;i<count;i++){
  int j=i-start;
  Span *s=spans+i;
  if(j<0||j>=length){s->sum=0;continue;}
  if(length<=source){
   int l=j*source,r=l+source;
   s->lo=l/length;s->hi=(r-1)/length;
   s->lw=(s->lo+1)*length-l;s->hw=r-s->hi*length;s->sum=source;
  }else{
   I d=length*2,p=(2L*j+1)*source-length;
   if(p<0)p=0;
   s->lo=p/d;s->hi=s->lo+1<source?s->lo+1:s->lo;
   s->hw=(int)(((p%d)*1024+d/2)/d);s->lw=1024-s->hw;s->sum=1024;
  }
 }
}
static inline U filter(const U *src,int stride,const Span *s,int unit,U black){
 if(!s->sum)return black;
 if(s->lo==s->hi)return src[s->lo*stride];
 int value=src[s->lo*stride]*s->lw+src[s->hi*stride]*s->hw;
 for(int i=s->lo+1;i<s->hi;i++)value+=src[i*stride]*unit;
 return (value+s->sum/2)/s->sum;
}
// Restrained luma enhancement after downsampling. Do not boost noise, include
// black bars in the neighborhood or create extrema outside nearby samples.
static _Atomic int detail=1;
static U lines[3][1920];
static void sharpen(U *dst,int rs,int w,int h){
 if(w<3||h<3)return;
 memcpy(lines[0],dst,w);memcpy(lines[1],dst+rs,w);
 for(int j=1;j<h-1;j++){
  U *above=lines[(j-1)%3],*mid=lines[j%3],*below=lines[(j+1)%3],*out=dst+j*rs;
  memcpy(below,out+rs,w);
  for(int i=1;i<w-1;i++){
   int center=mid[i],a=mid[i-1],b=mid[i+1],c=above[i],d=below[i];
   int low=a<b?a:b,high=a>b?a:b;
   if(c<low)low=c;
   if(d<low)low=d;
   if(c>high)high=c;
   if(d>high)high=d;
   if(low>=center||high<=center||high-low<12)continue;
   int lift=(4*center-a-b-c-d)/8;
   int value=center+(lift>8?8:lift< -8?-8:lift);
   out[i]=value<low?low:value>high?high:value;
  }
 }
}
static void scale(U *dst,int rs,int ps,int w,int h,const U *src,int a,int b,int chroma,int flip,int mode,int rot,int vertical){
 const int rw=(rot&1)?b:a,rh=(rot&1)?a:b;
 const int swidth=sarW,sheight=sarH;
 const double aspect=(double)swidth/sheight;
 double worldW=(rot&1)?b:a*aspect,worldH=(rot&1)?a*aspect:b;
 double limitW=w,limitH=h;
 // Opt-in for a landscape buffer displayed as a portrait tile without
 // rotating its pixels. Invert the nonuniform display transform once.
 // A 1280x720 frame displayed as 720x1280 needs 3.16x wider stored pixels.
 if((mode==4||mode==5)&&!vertical&&w>h){
  double ratio=(double)w/h;
  worldW*=ratio*ratio;
  // Center-crop from a 9:16 tile to a 9:20 phone consumes 20% horizontally.
  if(mode==5)limitW*=0.8;
 }
 if(mode==2||mode==3){
  double ratio=mode==3?1.0:vertical?9.0/16:16.0/9;
  if(w>h*ratio)limitW=h*ratio;else limitH=w/ratio;
 }
 double sx=limitW/worldW,sy=limitH/worldH;
 double factor=mode==1?(sx>sy?sx:sy):(sx<sy?sx:sy);
 int dw=(int)(worldW*factor+0.5),dh=(int)(worldH*factor+0.5);
 if(dw<1)dw=1;
 if(dh<1)dh=1;
 int x0=(w-dw)/2,y0=(h-dh)/2;
 if(!chroma){outWidth=vertical?h:w;outHeight=vertical?w:h;
  int aw=dw>w?w:dw,ah=dh>h?h:dh;viewW=vertical?ah:aw;viewH=vertical?aw:ah;}
 U black=chroma?128:16;
 int strideX=1,strideY=a;
 switch(rot){
  case 1:src+=(b-1)*a;strideX=-a;strideY=1;break;
  case 2:src+=a*b-1;strideX=-1;strideY=-a;break;
  case 3:src+=a-1;strideX=a;strideY=-1;break;
 }
 if(flip){
  if(flip==FLIP_Y||(flip==1&&vertical)){src+=(rh-1)*strideY;strideY=-strideY;}
  else{src+=(rw-1)*strideX;strideX=-strideX;}
 }
 if(rw==dw&&rh==dh&&dw==w&&dh==h){
  for(int y=0;y<h;y++){
   const U *row=src+y*strideY;
   if(ps==1&&strideX==1)memcpy(dst+y*rs,row,w);
   else for(int x=0;x<w;x++)dst[y*rs+x*ps]=row[x*strideX];
  }
  return;
 }
 // Fill can exceed the output by a large factor for narrow videos.
 // Use 64-bit coordinates for interpolation in very wide virtual images.
 int xFirst=x0>0?x0:0,xEnd=x0+dw<w?x0+dw:w;
 int yFirst=y0>0?y0:0,yEnd=y0+dh<h?y0+dh:h;
 int active=xEnd-xFirst;
 // Scale only the picture. For portrait clips, padding can be most of the surface.
 if(active<w||yEnd-yFirst<h){
  for(int y=0;y<h;y++){
   U *line=dst+y*rs;
   if(ps==1)memset(line,black,w);
   else for(int x=0;x<w;x++)line[x*ps]=black;
  }
 }
 axis(w,x0,dw,rw);
 for(int y=0;y<rh;y++){
  const U *row=src+y*strideY;
  U *line=scaled+y*active;
  if(strideX==1&&dw==rw)memcpy(line,row+xFirst-x0,active);
  else if(rw==dw*2&&strideX==1){
   const U *r=row+(xFirst-x0)*2;
   for(int x=0;x<active;x++)line[x]=(r[x*2]+r[x*2+1]+1)>>1;
  }else if(rw==dw*3&&strideX==1){
   const U *r=row+(xFirst-x0)*3;
   for(int x=0;x<active;x++)line[x]=(r[x*3]+r[x*3+1]+r[x*3+2]+1)/3;
  }else for(int x=0;x<active;x++)line[x]=filter(row,strideX,spans+x+xFirst,dw,black);
 }
 axis(h,y0,dh,rh);
 for(int y=yFirst;y<yEnd;y++){
  const Span *s=spans+y;
  U *line=dst+y*rs+xFirst*ps;
  const U *row=scaled+s->lo*active;
  if(ps==1&&s->lo==s->hi){memcpy(line,row,active);continue;}
  if(ps==1&&rh==dh*2){
   for(int x=0;x<active;x++)line[x]=(row[x]+row[x+active]+1)>>1;
  }else if(ps==1&&rh==dh*3){
   for(int x=0;x<active;x++)line[x]=(row[x]+row[x+active]+row[x+active*2]+1)/3;
  }else for(int x=0;x<active;x++)line[x*ps]=filter(scaled+x,active,s,dh,black);
 }
 if(!chroma&&ps==1&&detail&&rw>=dw&&rh>=dh&&(rw*5>=dw*6||rh*5>=dh*6))
  sharpen(dst+yFirst*rs+xFirst,rs,active,yEnd-yFirst);
}
// Match only a reader whose surface was submitted as an NDK camera output.
typedef struct {P reader,window;int camera;} Route;
static Route routes[32];
static _Atomic int problem,matched,partial;
static int (*sharedOutput)(P,P*),(*cameraTarget)(P,P*),(*hardware)(P,P*);
static int (*physicalOutput)(P,const char*,P*);
static int windowHook(P reader,P *out){
 int rc=getWin(reader,out);
 if(!rc&&out&&*out){
  enter();int slot=-1;
  for(int i=0;i<32;i++){
   if(routes[i].reader==reader){
    if(routes[i].window!=*out)routes[i]=(Route){reader,*out,0};
    leave();return rc;
   }
   if(!routes[i].reader)slot=i;
  }
  if(slot>=0)routes[slot]=(Route){reader,*out,0};
  leave();
 }
 return rc;
}
static int routeCamera(P win){
 int found=0;
 enter();
 for(int i=0;i<32;i++)if(win&&routes[i].window==win&&routes[i].reader){
  routes[i].camera=1;found=1;
 }
 leave();
 if(enabled){
  if(!found){problem=3;return 0;}
  matched=1;
 }
 return 1;
}
static int reject(P*out){if(out)*out=0;return -10001;}
static int cameraHook(P win,P *out){return routeCamera(win)?capture(win,out):reject(out);}
static int sharedHook(P win,P *out){return routeCamera(win)?sharedOutput(win,out):reject(out);}
static int targetHook(P win,P *out){return routeCamera(win)?cameraTarget(win,out):reject(out);}
static int physicalHook(P win,const char*id,P*out){
 return routeCamera(win)?physicalOutput(win,id,out):reject(out);
}
static void readerGone(P r){
 enter();
 if(activeReader==r){guideUntil=0;observed=0;seen=started=replaced=0;activeReader=0;partial=matched=0;}
 for(int i=0;i<32;i++)if(routes[i].reader==r)routes[i]=(Route){0};leave();dropReader(r);
}
typedef struct {P image;U *data[3];int size[3],made,flip,crop,mask,video,sessionId;} Frame;
static Frame slots[16];
static int allocated;
#define BUDGET (48*1024*1024)
static int mark(P reader,P image){
 if(!image)return 1;
 enter();int camera=0;
 for(int i=0;i<32;i++)if(routes[i].reader==reader&&routes[i].camera)camera=1;
 if(camera){
  I t=now();observed=t;
  if(!enabled){leave();return 1;}
  if(!seen||t-seen>1200000||activeReader!=reader){
   if(problem!=3&&problem!=4)problem=0;
   activeReader=reader;started=t;guideUntil=0;generation++;partial=replaced=0;
   if(ready&&initialW){current=0;sw=initialW;sh=initialH;}
  }
  seen=t;
  int slot=-1;
  for(int i=0;i<16;i++){
   if(slots[i].image==image){leave();return 1;}
   if(!slots[i].image)slot=i;
  }
  if(slot<0){problem=1;leave();return 0;}
  slots[slot]=(Frame){.image=image,.flip=mirror,.crop=fill,.sessionId=generation};
 }
 leave();return 1;
}
// If a matched frame cannot be tracked, return NO_BUFFER_AVAILABLE instead of real pixels.
static void (*dropAsync)(P,int);
static int acquired(int rc,P r,P*out,int*f){
 if(rc||!out||!*out||mark(r,*out))return rc;
 P img=*out;*out=0;
 if(f&&*f>=0){dropAsync(img,*f);*f=-1;}else dropImage(img);
 return -20001;
}
#define ACQ(name,fn) static int name(P r,P *out){int rc=fn(r,out);return acquired(rc,r,out,0);}
#define ACQA(name,fn) static int name(P r,P *out,int*f){int rc=fn(r,out,f);return acquired(rc,r,out,f);}
ACQ(onLatest,latest) ACQ(onNext,next)
ACQA(onLatestAsync,latestAsync) ACQA(onNextAsync,nextAsync)
static void forget(P img){
 enter();for(int i=0;i<16;i++)if(slots[i].image==img){
  for(int k=0;k<3;k++){allocated-=slots[i].size[k];free(slots[i].data[k]);}
  slots[i]=(Frame){0};
 }leave();
}
static void gone(P img){forget(img);dropImage(img);}
static void goneAsync(P img,int fence){forget(img);dropAsync(img,fence);}
static int build(Frame*f){
 int w=0,h=0,fmt=0;
 if(format(f->image,&fmt)||fmt!=35||width(f->image,&w)||height(f->image,&h)||!valid(w,h))return 0;
 int fix=correction(w,h),rot=(videoTurns+fix)%4;
 int flip=outputFlip(f->flip,sensorTurns,fix);
 int guide=guideUntil>now();
 for(int k=0;k<3;k++){
  int rs=0,ps=0,a=k?w/2:w,b=k?h/2:h;
  if(row(f->image,k,&rs)||step(f->image,k,&ps)||rs<=0||rs>16384||ps<=0||ps>4||rs<(a-1)*ps+1)return 0;
  int n=(b-1)*rs+(a-1)*ps+1;
  if(n>PIX*3||allocated>BUDGET-n)return 0;
  U *p=malloc(n);if(!p)return 0;
  f->data[k]=p;f->size[k]=n;allocated+=n;
  if(!ready||ps!=1||rs!=a)memset(p,k?128:16,n);
  if(ready){
   int off=k?sw*sh+(k-1)*sw*sh/4:0;
   scale(p,rs,ps,a,b,frames[current]+off,k?sw/2:sw,k?sh/2:sh,k,flip,f->crop,rot,fix&1);
   if(guide)directionGuide(p,rs,ps,a,b,k,fix,flip);
  }
 }
 f->video=ready;
 return 1;
}
static int hardwareHook(P img,P*out){
 enter();
 for(int i=0;i<16;i++)if(img&&slots[i].image==img){
  problem=4;if(out)*out=0;leave();return -10004;
 }
 leave();return hardware(img,out);
}
static int dataHook(P img,int k,U**p,int*n){
 if(!img||!p||!n||k<0)return -10004;
 enter();
 for(int i=0;i<16;i++)if(slots[i].image==img){
  if(k>2){*p=0;*n=0;leave();return -10004;}
  Frame*f=slots+i;
  if(!f->made)f->made=build(f)?1:-1;
  if(f->made<0){problem=2;*p=0;*n=0;leave();return -10004;}
  if(f->video&&enabled&&f->sessionId==generation){
   f->mask|=1<<k;partial=1;
   if(f->mask==7)replaced=now();
  }
  *p=f->data[k];*n=f->size[k];leave();return 0;
 }
 leave();return plane(img,k,p,n);
}
// Decode only the first video track. MediaCodec owns a separate YUV reader.
static int session(void){
 P ex=exNew(),fmt=0,codec=0,reader=0,win=0;
 int w=0,h=0,live=0,err=2;
 const char*mime=0;
 if(!ex||setFd(ex,fd,0,bytes))goto done;
 Z count=tracks(ex);
 for(Z i=0;i<count;i++){
  fmt=trackFormat(ex,i);if(!fmt)continue;
  if(getString(fmt,"mime",&mime)&&mime&&!strncmp(mime,"video/",6)){
   if(selectTrack(ex,i))goto done;
   break;
  }
  fmtDelete(fmt);fmt=0;
 }
 if(!fmt)goto done;
 err=3;
 if(!getInt(fmt,"width",&w)||!getInt(fmt,"height",&h)||!valid(w,h))goto done;
 int degrees=0,pw=1,ph=1;
 if(!getInt(fmt,"sar-width",&pw)||!getInt(fmt,"sar-height",&ph)||
    pw<=0||ph<=0||pw>65535||ph>65535||pw>16*ph||ph>16*pw)pw=ph=1;
 enter();sarW=pw;sarH=ph;leave();
 if(setInt&&getInt(fmt,"rotation-degrees",&degrees)){
  // Apply file rotation once when rendering, instead of rotating the codec surface.
  setInt(fmt,"rotation-degrees",0);
  if(!getString(fmt,"mime",&mime)||!mime)goto done;
 }
 videoTurns=turns(degrees);
 err=4;
 codec=decoder(mime);
 if(!codec||readerNew(w,h,35,4,&reader)||getWin(reader,&win)||
    configure(codec,fmt,win,0,0)||begin(codec))goto done;
 live=1;
 int eos,gen,reused=0;
 I start,first,progress,interval,previous;
 err=5;
again:
 eos=0;gen=generation;start=0;first=-1;progress=now();interval=33333;previous=-1;
 while(!stop){
  if(start&&(generation!=gen||!enabled||!seen||now()-seen>1200000))goto rewindVideo;
  if(!eos){
   I idx=input(codec,1000);
   if(idx>=0){
    Z cap=0;U*p=buffer(codec,idx,&cap);if(!p)break;
    I size=readSample(ex,p,cap),pts=sampleTime(ex);
    if(size<0||pts<0){eos=1;size=0;pts=0;}
    if((Z)size>cap||queue(codec,idx,0,size,pts,eos?4:0))break;
    if(!eos)advance(ex);
   }else if(idx!= -1)break;
  }
  Info info={0};I ix=output(codec,&info,4000);
  if(ix<0){
   if(ix< -3||now()-progress>4000000)break;
   continue;
  }
  if(info.size>0||!(info.flags&6)){
   int opening=first<0;
   if(info.pts<0||info.pts>86400000000L){release(codec,ix,0);break;}
   if(opening)first=info.pts;
   if(previous>=0&&info.pts>previous&&info.pts-previous<=5000000)interval=info.pts-previous;
   previous=info.pts;
   if(release(codec,ix,1))break;
   P image=0;
   for(int attempt=0;attempt<150&&!stop;attempt++){
    if(!next(reader,&image)&&image)break;
    usleep(2000);
   }
   if(!image){if(stop)err=0;break;}
   int a,b;
   enter();
   int dst=ready?(current==1?2:1):0;
   leave();
   int ok=unpack(image,dst,&a,&b);dropImage(image);if(!ok)break;
   // Stage the second frame before the camera opens. Anchor timestamps
   // to the first camera acquisition, never to the file picker.
   if(!opening&&!start){
    while(!stop&&(!enabled||!seen||now()-seen>1200000))usleep(8000);
    if(stop)break;
    gen=generation;start=started?started:now();
   }
   if(start){
    I target=start+(info.pts-first);
    if(target-now()>5000000)break;
    while(!stop&&generation==gen&&enabled&&seen&&now()-seen<=1200000&&now()<target)usleep(1000);
   }
   if(stop)break;
   enter();
   if(start&&(generation!=gen||!enabled||!seen||now()-seen>1200000)){leave();goto rewindVideo;}
   if(!dst){initialW=a;initialH=b;}
   current=dst;sw=a;sh=b;ready=1;status=1;
   reused=0;
   leave();progress=now();
   if(opening&&enabled&&seen&&now()-seen<=1200000){
    gen=generation;start=now();
   }
  }else if(release(codec,ix,0))break;
  if(info.flags&4){
   if(first<0)break;
   if(!start){
    while(!stop&&(!enabled||!seen||now()-seen>1200000))usleep(8000);
    gen=generation;start=now();
   }
   if(!loop)status=6;
   I until=start+(previous-first)+interval;
   while(!stop&&enabled&&seen&&generation==gen&&now()-seen<=1200000&&(!loop||now()<until)){
    status=loop?1:6;usleep(loop?1000:10000);
   }
   goto rewindVideo;
  }
 }
 if(reused)err=0; // Some codecs accept flush but fail on the next buffer.
 goto done;
rewindVideo:
 // Synchronous MediaCodec can reuse its buffers. Reopen on unsupported seek/flush.
 if(!stop&&seekTo&&flushCodec&&!seekTo(ex,0,0)&&!flushCodec(codec)){reused=1;goto again;}
 err=0;
done:
 if(live)end(codec);
 if(codec)destroy(codec);
 if(reader)dropReader(reader);
 if(fmt)fmtDelete(fmt);
 if(ex)exDelete(ex);
 return err;
}
static void *decode(P unused){
 (void)unused;
 while(!stop){int e=session();if(e){status=e;break;}usleep(10000);}
 return 0;
}
static void reset(void){
 stop=1;
 if(running){pthread_join(worker,0);running=0;}
 if(fd>=0)close(fd);
 fd=-1;bytes=0;enter();guideUntil=0;ready=0;status=0;problem=0;replaced=seen=started=0;activeReader=0;initialW=initialH=current=outWidth=outHeight=viewW=viewH=0;sarW=sarH=1;matched=partial=0;leave();
}
// Worker-only transfer. Complete short writes, reject overflows before touching the fd.
EXPORT int vcam_append(const U*data,Z n){
 if(!data||!n||fd<0||running||enabled||n>MAXBYTES-(Z)bytes)return -1;
 for(Z pos=0;pos<n;){
  I k=write(fd,data+pos,n-pos);
  if(k<=0)return -2;
  pos+=k;bytes+=k;
 }
 return 0;
}
static int hex(U b){return b>='0'&&b<='9'?b-48:b>='a'&&b<='f'?b-87:-1;}
// Camera2 redirects the hardware stream into a private timing reader. Only
// decoded MP4 pixels are ever written to the original application surface.
static int javaReader;
static _Atomic int javaVideo;
static U scratch[PIX*3/2];
static U clamp8(int v){return v<0?0:v>255?255:v;}
EXPORT int vcam_render(int w,int h,int sensor,U *y,Z yc,int yr,U*u,Z uc,int ur,int up,U*v,Z vc,int vr,int vp){
 if(!valid(w,h)||!y||sensor< -1||sensor>3)return -1;
  U *out=y;int rgba=!u&&!v;
 if(rgba){if(yc<(Z)w*h*4)return -1;}
 else if(!u||!v||yr<w||yr>16384||ur>16384||vr>16384||
   up<1||up>4||vp<1||vp>4||ur<1+(w/2-1)*up||vr<1+(w/2-1)*vp||
   yc<(Z)(h-1)*yr+w||uc<(Z)(h/2-1)*ur+(w/2-1)*up+1||
   vc<(Z)(h/2-1)*vr+(w/2-1)*vp+1)return -1;
 enter();
 if(!enabled||!ready||(status!=1&&status!=6)){leave();return -2;}
 I t=now();
 if(activeReader!=&javaReader||!seen||t-seen>1200000){
  activeReader=&javaReader;started=t;guideUntil=0;generation++;replaced=partial=0;
  if(initialW){current=0;sw=initialW;sh=initialH;}
 }
 seen=observed=t;matched=1;
 int a=sw,b=sh,fix=manualTurns,flip=mirror,crop=fill;
 if(!valid(a,b)){leave();return -2;}
 if(fix<0)fix=sensor<0?(w>h?1:0):(4-sensor)%4;
 flip=outputFlip(flip,sensor,fix);
 int rot=(videoTurns+fix)%4;
 if(rgba){y=scratch;u=y+w*h;v=u+w*h/4;yr=w;ur=vr=w/2;up=vp=1;}
 U *src=frames[current];
 scale(y,yr,1,w,h,src,a,b,0,flip,crop,rot,fix&1);
 scale(u,ur,up,w/2,h/2,src+a*b,a/2,b/2,1,flip,crop,rot,fix&1);
 scale(v,vr,vp,w/2,h/2,src+a*b+a*b/4,a/2,b/2,1,flip,crop,rot,fix&1);
 if(guideUntil>t){
  directionGuide(y,yr,1,w,h,0,fix,flip);
  directionGuide(u,ur,up,w/2,h/2,1,fix,flip);
  directionGuide(v,vr,vp,w/2,h/2,2,fix,flip);
 }
 if(rgba){
  U *dst=out;
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   int k=(j/2)*(w/2)+i/2,C=298*(y[j*w+i]-16),D=u[k]-128,E=v[k]-128;
   *dst++=clamp8((C+409*E+128)>>8);
   *dst++=clamp8((C-100*D-208*E+128)>>8);
   *dst++=clamp8((C+516*D+128)>>8);
   *dst++=255;
  }
 }
 leave();return 0;
}
static const char *command(const U*p,Z len){
 if(!len)return "Perintah kosong";
 if(enabled&&(*p=='B'||*p=='D'||*p=='P'||*p=='X'))return "Nonaktifkan kamera virtual dulu";
 switch(*p){
 case 'J':{
  if(len!=2||(p[1]!='0'&&p[1]!='1'))return "Perintah tidak valid";
  enter();
  if(activeReader==&javaReader){
   if(p[1]=='1'&&enabled&&ready){replaced=now();javaVideo=1;}
   if(p[1]=='0'){guideUntil=0;activeReader=0;observed=seen=started=replaced=0;matched=javaVideo=0;generation++;}
  }
  leave();break;
 }
 case 'V':{
  I t=now(),r=replaced,q=seen;
  if(!enabled)return "off";
  if(problem||status==2||status==3||status==4||status==5)return "error";
  if(!q||t-q>1200000)return "idle";
  return r&&t-r<=1200000?"video":"waiting";
 }
 case 'G':return observed&&now()-observed<=1200000?"active":"idle";
 case 'E':
 if(len!=2||(p[1]!='0'&&p[1]!='1'))return "Pilihan kamera tidak valid";
 enter();
 if(p[1]=='1'&&(!ready||(status!=1&&status!=6))){leave();return "Video belum siap";}
 if(observed&&now()-observed<=1200000){leave();return "Matikan kamera Discord dulu";}
 guideUntil=0;outWidth=outHeight=viewW=viewH=0;javaVideo=ndkOpened=0;enabled=p[1]=='1';if(!enabled){seen=started=replaced=0;activeReader=0;problem=matched=partial=0;}leave();break;
 case 'A':
  if(len!=2||p[1]<'0'||p[1]>'4')return "Rotasi tidak valid";
  manualTurns=p[1]=='4'?-1:p[1]-'0';break;
 case 'Q':
  if(len!=2||(p[1]!='0'&&p[1]!='1'))return "Pilihan detail tidak valid";
  detail=p[1]-'0';break;
 case 'O':
  if(len!=2||p[1]<'0'||p[1]>'3')return "Arah layar tidak valid";
  screenTurns=p[1]-'0';break;
 case 'I':case 'M':
  if(len!=2||(p[1]!='0'&&p[1]!='1'))return "Opsi cermin tidak valid";
  if(*p=='I')alternate=p[1]-'0';else mirror=p[1]-'0';
  break;
 case 'T':{
  if(len!=2||(p[1]!='0'&&p[1]!='1'))return "Tes tidak valid";
  enter();
  I t=now();guideUntil=0;
  if(p[1]=='1'){
   if(!enabled||!ready||problem||(status!=1&&status!=6)||!replaced||!seen||
      t-replaced>1200000||t-seen>1200000){leave();return "Tunggu MP4 tampil saat on cam";}
   guideUntil=t+5000000;
  }
  leave();break;
 }
 case 'L':loop=len==2&&p[1]=='1';break;
 case 'F':
  if(len!=2||p[1]<'0'||p[1]>'5')return "Pilihan bingkai tidak valid";
  fill=p[1]-'0';break;
 case 'X':reset();break;
 case 'B':reset();fd=memfd_create("vcam",1);if(fd<0)return "Memori video tidak tersedia";break;
 case 'D':{
  if(fd<0||running||len>32769||(len-1)%2||bytes+(len-1)/2>MAXBYTES)return "Blok video tidak valid";
  U temp[16384];int n=0;
  for(Z i=1;i<len;i+=2){int a=hex(p[i]),b=hex(p[i+1]);if(a<0||b<0)return "Data rusak";temp[n++]=a*16+b;}
  if(vcam_append(temp,n))return "Gagal menyalin video";
  break;
 }
 case 'P':
  if(fd<0||!bytes||running)return "Pilih MP4 dulu";
  stop=0;
  if(pthread_create(&worker,0,decode,0))return "Decoder gagal dimulai";
  running=1;break;
 case 'R':case '?':
  switch(status){
   case 0:return running?"loading":"Pilih video dulu";
   case 2:return "MP4 tidak terbaca atau tanpa video";
   case 3:return "Gunakan video maksimal 1080p, ukuran genap";
   case 4:return "Decoder Android tidak cocok. Coba MP4 H.264 720p.";
   case 5:return "Gagal membaca frame YUV. Coba H.264 720p.";
  }
  if(*p=='R')return "ready";
  if(!enabled)return "Video siap. Virtual Camera nonaktif.";
  if(problem==3)return "C03 • Output kamera NDK tanpa pembaca YUV ditolak. Matikan kamera.";
  if(problem==4)return "C04 • Buffer GPU ditolak. Matikan kamera.";
  if(problem==1)return "C05 • Antrean penuh. Frame dibuang. Matikan kamera.";
  if(!seen||now()-seen>1200000)return matched?"C02 • Kamera NDK tanpa frame aktif. Matikan kamera.":ndkOpened?"C08 • Kamera NDK dibuka tanpa jalur YUV. Matikan kamera.":"C01 • Jalur kamera belum terdeteksi. Matikan jika sudah on cam.";
  if(problem)return "Format kamera tidak cocok. Matikan kamera.";
  if(!replaced||now()-replaced>1200000)return partial?"C07 • Belum ada frame YUV lengkap terbaru. Matikan kamera.":"C06 • Data YUV belum diminta. Matikan kamera.";
  if(javaVideo)return status==6?"Camera2 • Frame terakhir ditahan.":"Camera2 • MP4 ditulis lokal. Cek hasil dari teman.";
  return status==6?"Video selesai. Frame terakhir ditahan.":"YUV lengkap dibaca lokal. Kiriman VC belum terverifikasi.";
 }
 return "ok";
}
EXPORT void vcam(const U*p,Z n,Reply reply,P slot){
 if(n==1&&*p=='Z'){
  // Raw MP4 dimensions after metadata rotation, camera tile and active picture.
  int dims[6];U info[30];
  enter();int swap=videoTurns&1;
  dims[0]=swap?initialH:initialW;dims[1]=swap?initialW:initialH;
  int fresh=enabled&&seen&&now()-seen<=1200000;
  dims[2]=fresh?outWidth:0;dims[3]=fresh?outHeight:0;
  dims[4]=fresh?viewW:0;dims[5]=fresh?viewH:0;leave();
  for(int i=0;i<6;i++){
   for(int j=3;j>=0;j--){info[5*i+j]='0'+dims[i]%10;dims[i]/=10;}
   info[5*i+4]=',';
  }
  reply(slot,info,29);return;
 }
 const char *msg=command(p,n);reply(slot,(const U*)msg,strlen(msg));
}
EXPORT void sunbird_native_unload(void){
 enabled=0;reset();observed=seen=matched=partial=0;enter();memset(routes,0,sizeof routes);leave();
 // Outstanding frame buffers can still be owned by camera consumers.
}
EXPORT int sunbird_native_init(const Api*a){
 if(!a||a->version!=1)return 1;
 P m=dlopen("libmediandk.so",2),c=dlopen("libcamera2ndk.so",2);
 if(!m||!c)return 2;
 #define GET(v,n) if(!(v=dlsym(m,#n)))return 3
 seekTo=dlsym(m,"AMediaExtractor_seekTo");flushCodec=dlsym(m,"AMediaCodec_flush");
 setInt=dlsym(m,"AMediaFormat_setInt32");
 cropRect=dlsym(m,"AImage_getCropRect");
 GET(exNew,AMediaExtractor_new);GET(exDelete,AMediaExtractor_delete);
 GET(setFd,AMediaExtractor_setDataSourceFd);GET(tracks,AMediaExtractor_getTrackCount);
 GET(trackFormat,AMediaExtractor_getTrackFormat);GET(selectTrack,AMediaExtractor_selectTrack);
 GET(readSample,AMediaExtractor_readSampleData);GET(sampleTime,AMediaExtractor_getSampleTime);
 GET(advance,AMediaExtractor_advance);GET(getString,AMediaFormat_getString);
 GET(getInt,AMediaFormat_getInt32);GET(fmtDelete,AMediaFormat_delete);
 GET(decoder,AMediaCodec_createDecoderByType);GET(configure,AMediaCodec_configure);
 GET(begin,AMediaCodec_start);GET(end,AMediaCodec_stop);GET(destroy,AMediaCodec_delete);
 GET(input,AMediaCodec_dequeueInputBuffer);GET(output,AMediaCodec_dequeueOutputBuffer);
 GET(buffer,AMediaCodec_getInputBuffer);GET(queue,AMediaCodec_queueInputBuffer);
 GET(release,AMediaCodec_releaseOutputBuffer);GET(readerNew,AImageReader_new);
 GET(width,AImage_getWidth);GET(height,AImage_getHeight);GET(format,AImage_getFormat);
 GET(row,AImage_getPlaneRowStride);GET(step,AImage_getPlanePixelStride);
 #define HOOK(lib,sym,fn,orig) do{P addr=dlsym(lib,#sym);if(!addr||a->hook(a->ctx,addr,fn,(P*)&orig))return 4;}while(0)
 sensorTurns=-1;
 characteristics=dlsym(c,"ACameraManager_getCameraCharacteristics");
 entryFor=dlsym(c,"ACameraMetadata_getConstEntry");
 releaseMetadata=dlsym(c,"ACameraMetadata_free");
 P openAddr=dlsym(c,"ACameraManager_openCamera");
 if(openAddr&&characteristics&&entryFor&&releaseMetadata)
  a->hook(a->ctx,openAddr,opened,(P*)&cameraOpen);
 HOOK(m,AImageReader_getWindow,windowHook,getWin);
 HOOK(m,AImageReader_delete,readerGone,dropReader);
 HOOK(c,ACaptureSessionOutput_create,cameraHook,capture);
 HOOK(c,ACaptureSessionSharedOutput_create,sharedHook,sharedOutput);
 HOOK(c,ACameraOutputTarget_create,targetHook,cameraTarget);
 HOOK(c,ACaptureSessionPhysicalOutput_create,physicalHook,physicalOutput);
 HOOK(m,AImage_getHardwareBuffer,hardwareHook,hardware);
 HOOK(m,AImage_delete,gone,dropImage);
 HOOK(m,AImage_deleteAsync,goneAsync,dropAsync);
 HOOK(m,AImage_getPlaneData,dataHook,plane);
 HOOK(m,AImageReader_acquireLatestImage,onLatest,latest);
 HOOK(m,AImageReader_acquireNextImage,onNext,next);
 HOOK(m,AImageReader_acquireLatestImageAsync,onLatestAsync,latestAsync);
 HOOK(m,AImageReader_acquireNextImageAsync,onNextAsync,nextAsync);
 return 0;
}
