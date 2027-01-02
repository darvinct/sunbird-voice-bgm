// Host checks for horizontal reflection in the receiver's coordinate system.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "camera.c"
#define cmd(x) command((const U*)(x),sizeof(x)-1)
#define ok(x) assert(!strcmp(cmd(x),"ok"))
#define SIDE 96
#define COUNT (SIDE*SIDE)
static U a[COUNT*3/2],b[COUNT*3/2],ra[COUNT],rb[COUNT];
static int dim(P img,int*n){*n=SIDE;return 0;}
static int stride(P img,int k,int*n){*n=k?SIDE/2:SIDE;return 0;}
static int pix(P img,int k,int*n){*n=1;return 0;}
static int fmt(P img,int*n){*n=35;return 0;}
static void render(int s,U *buf){
 assert(!vcam_render(SIDE,SIDE,s,buf,COUNT,SIDE,buf+COUNT,COUNT/4,SIDE/2,1,
         buf+COUNT+COUNT/4,COUNT/4,SIDE/2,1));
}
static void ndk(int s,U*buf){
 sensorTurns=s;
 Frame f={.image=buf,.flip=mirror,.crop=fill};
 assert(build(&f));
 for(int k=0;k<3;k++){
  memcpy(buf+(k?COUNT+(k-1)*COUNT/4:0),f.data[k],f.size[k]);
  allocated-=f.size[k];free(f.data[k]);
 }
}
static void verify(int appRot){
 for(int k=0;k<3;k++){
  int d=k?SIDE/2:SIDE,off=k?COUNT+(k-1)*COUNT/4:0;
  scale(ra,d,1,d,d,a+off,d,d,k,0,0,appRot,0);
  scale(rb,d,1,d,d,b+off,d,d,k,0,0,appRot,0);
  for(int y=0;y<d;y++)for(int x=0;x<d;x++)assert(ra[y*d+x]==rb[y*d+d-1-x]);
 }
}
int main(void){
 assert(strcmp(cmd("T1"),"ok")&&strcmp(cmd("O4"),"ok")&&strcmp(cmd("I2"),"ok"));
 width=height=dim;row=stride;step=pix;format=fmt;
 initialW=initialH=sw=sh=SIDE;status=ready=1;
 for(int i=0;i<COUNT*3/2;i++)frames[0][i]=21+(i*17+i/SIDE*7)%190;
 ok("E1");
 int tests=0;
 for(int sensor=0;sensor<4;sensor++)for(int screen=0;screen<4;screen++){
  U msg[]={'O','0'+screen};assert(!strcmp(command(msg,2),"ok"));
  for(int file=0;file<4;file++)for(int manual=-1;manual<4;manual++){
   videoTurns=file;manualTurns=manual;
   ok("M0");render(sensor,a);ok("M1");render(sensor,b);
   verify((sensor+screen)%4);verify((sensor+4-screen)%4);
   ok("M0");ndk(sensor,a);ok("M1");ndk(sensor,b);
   verify((sensor+screen)%4);verify((sensor+4-screen)%4);
   tests+=4;
  }
 }
 assert(!allocated);
 ok("O0");ok("A4");ok("M0");videoTurns=0;
 memset(frames[0],91,COUNT*3/2);
 render(0,a);ok("J1");ok("T1");assert(guideUntil>now());
 render(0,a);assert(a[47*SIDE+31]==235&&a[47*SIDE+55]==235&&a[47*SIDE+67]==235);
 ok("M1");render(0,b);verify(0);
 assert(frames[0][47*SIDE+31]==91);
 ok("I1");render(0,b);verify(1);ok("I0");
 guideUntil=now()-1;render(0,b);
 for(int i=0;i<COUNT*3/2;i++)assert(b[i]==91);
 ok("T1");ok("T0");assert(guideUntil==0);
 ok("T1");ok("J0");assert(guideUntil==0);ok("E0");
 printf("PASS %d mirror checks across NDK, Camera2, metadata, manual rotation, display and sensor. Guide follows mirror and expires.\n",tests);
}
