// Verify pre-roll, immediate camera restart and decoder reuse independently of Android.
#define START_TEST
#include "test-loop.c"
#undef main
static _Atomic int flushes,staged;
static int rewindMock(P p,I us,int mode){assert(!us&&!mode);idx=0;return 0;}
static int flushMock(P p){flushes++;return 0;}
static int pixels(P p,int k,U**data,int*n){
 memset(fake,idx==1?41:92,sizeof fake);
 if(k==2&&idx==2)staged++;
 return getPixels(p,k,data,n);
}
static I timedOutput(P p,Info*i,I t){
 I result=giveOutput(p,i,t);i->pts*=40;return result;
}
static void expectFrame(P r,int value){
 int image,n=0;U*ptr=0;
 assert(mark(r,&image));
 assert(!dataHook(&image,0,&ptr,&n)&&n==8&&ptr[0]==value);
 forget(&image);
}
int main(void){
 oldLoop();
 int r;P win;
 enabled=0;seen=started=0;ready=status=stop=0;rounds=0;loop=0;
 seekTo=rewindMock;flushCodec=flushMock;plane=pixels;output=timedOutput;
 format=yuv;capture=target;send("A0");
 windowHook(&r,&win);cameraHook(win,0);
 unsigned long t;assert(!pthread_create(&t,0,decode,0));
 for(int i=0;i<500&&!staged;i++)usleep(1000);
 assert(staged==1&&ready&&status==1);
 send("E1");expectFrame(&r,41);
 for(int i=0;i<500&&status!=6;i++)usleep(1000);
 assert(status==6);expectFrame(&r,92);
 readerGone(&r);windowHook(&r,&win);cameraHook(win,0);
 expectFrame(&r,41);
 send("L1");
 for(int i=0;i<500&&flushes<3;i++)usleep(1000);
 stop=1;pthread_join(t,0);
 assert(flushes>=3&&rounds==1);
 puts("PASS: staged second frame, first frame on restart, seek and flush without reopening");
 return 0;
}
