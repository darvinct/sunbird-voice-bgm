#undef NDEBUG
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include "camera.c"
static int w(P p,int*x){*x=4;return 0;}
static int h(P p,int*x){*x=2;return 0;}
static int yuv(P p,int*x){*x=35;return 0;}
static int rs(P p,int k,int*x){*x=4;return 0;}
static int ps(P p,int k,int*x){*x=k?2:1;return 0;}
static int passthrough(P p,int k,U**ptr,int*n){return 99;}
static int window(P r,P*win){*win=r;return 0;}
static int target(P r,P*unused){return 0;}
#define send(s) command((const U*)s,sizeof(s)-1)
int main(){
 U in[]={1,2,3,4,5,6,7,8},out[16];
 scale(out,4,1,4,4,in,4,2,0,0,0,0,0);
 assert(out[0]==16&&out[15]==16&&!memcmp(out+4,in,8));
 scale(out,2,1,2,2,in,4,2,0,1,1,0,0);
 assert(!memcmp(out,(U[]){3,2,7,6},4));
 width=w;height=h;format=yuv;step=ps;row=rs;plane=passthrough;
 getWin=window;capture=target;
 P win;int n;U*ptr=0;
 windowHook(in,&win);cameraHook(win,0);
 mark(in,out);assert(dataHook(out,0,&ptr,&n)==99);
 send("A0");send("E1");mark(&win,out);assert(dataHook(out,0,&ptr,&n)==99);
 mark(in,out);assert(!dataHook(out,0,&ptr,&n)&&ptr[0]==16);forget(out);
 ready=1;sw=4;sh=2;memcpy(frames[0],in,8);
 frames[0][8]=42;frames[0][9]=83;
 mark(in,out);assert(!dataHook(out,0,&ptr,&n)&&n==8&&!memcmp(in,ptr,8));
 assert(!dataHook(out,1,&ptr,&n)&&n==3&&ptr[0]==42&&ptr[2]==83);
 forget(out);send("M1");mark(in,out);assert(!dataHook(out,0,&ptr,&n)&&ptr[0]==4);
 forget(out);send("L0");assert(!loop);send("L1");assert(loop);
 send("E0");mark(in,out);assert(dataHook(out,0,&ptr,&n)==99);
 assert(!strcmp(send("B"),"ok"));assert(!strcmp(send("D0af1"),"ok")&&bytes==2);
 assert(strcmp(send("Dxx"),"ok"));send("X");assert(fd==-1&&!ready);
 puts("PASS: mock camera routing, YUV, mirror, fit, fill, cleanup");
 return 0;
}
