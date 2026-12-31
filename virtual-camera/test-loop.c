// Simulated NDK decoder emits two frames followed by EOS per playback.
#define main checkRouting
#include "test.c"
#undef main
static U fake[12];
static int rounds,images,limit,idx;
static P newEx(void){rounds++;idx=0;return fake;}
static int ok(P p){return 0;}
static int source(P p,int file,I off,I size){return 0;}
static Z count(P p){return 1;}
static P fmt(P p,Z track){return fake;}
static _Bool mime(P p,const char*k,const char**out){*out="video/avc";return 1;}
static _Bool sizeOf(P p,const char*k,int*v){*v=k[0]=='w'?4:2;return 1;}
static int selectT(P p,Z i){return 0;}
static P codec(const char*name){return fake;}
static int create(int w,int h,int f,int n,P*r){*r=fake;return 0;}
static int config(P p,P f,P win,P crypto,unsigned flags){return 0;}
static I giveInput(P p,I t){return -1;}
static I giveOutput(P p,Info*i,I t){i->size=idx<2?12:0;i->pts=idx*1000;i->flags=idx==2?4:0;idx++;return 0;}
static int releaseFrame(P p,Z i,_Bool show){return 0;}
static int take(P r,P*out){images++;*out=fake;return 0;}
static void noOp(P p){}
static int getPixels(P p,int k,U**data,int*n){*data=fake;*n=12;return 0;}
static int onePixel(P p,int k,int*x){*x=1;return 0;}
static void runTest(int repeat){
 loop=repeat;stop=0;enabled=1;seen=now();ready=0;status=0;rounds=images=0;
 unsigned long t;assert(!pthread_create(&t,0,decode,0));
 for(int i=0;i<500;i++){if(!repeat&&status==6)break;usleep(1000);if(repeat&&i>60)break;}
 stop=1;pthread_join(t,0);
 if(repeat){assert(rounds>=2&&images>=4);}
 else assert(images==2&&rounds==1&&status==6);
}
static int oldLoop(void){
 exNew=newEx;exDelete=fmtDelete=begin=end=destroy=ok;setFd=source;
 tracks=count;trackFormat=fmt;getString=mime;getInt=sizeOf;selectTrack=selectT;
 decoder=codec;readerNew=create;getWin=window;configure=config;input=giveInput;output=giveOutput;release=releaseFrame;
 next=take;dropReader=dropImage=noOp;width=w;height=h;row=rs;step=onePixel;plane=getPixels;
 runTest(1);runTest(0);puts("PASS: simulated EOS replay and hold-last-frame");return 0;
}

#ifndef START_TEST
int main(void){return oldLoop();}
#endif
