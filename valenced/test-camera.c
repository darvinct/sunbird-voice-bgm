// Standalone host checks, compile with clang -O2 test-camera.c -ldl -pthread.
#undef NDEBUG
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "camera.c"
#define cmd(x) command((const U*)(x),sizeof(x)-1)
#define expect(x,y) assert(!strcmp(cmd(x),y))
static int w(P p,int*x){*x=4;return 0;}
static int h(P p,int*x){*x=2;return 0;}
static int yuv(P p,int*x){*x=35;return 0;}
static int rs(P p,int k,int*x){*x=k?2:4;return 0;}
static int ps(P p,int k,int*x){*x=1;return 0;}
static void drop(P p){}
int main(void){
 U in[12]={1,2,3,4,5,6,7,8,31,32,41,42};
 int n,r,image,other;U *out;
 width=w;height=h;format=yuv;row=rs;step=ps;dropReader=drop;
 expect("V","off");expect("E1","Video belum siap");
 assert(vcam_append(in,12)<0);expect("B","ok");
 assert(vcam_append(in,12)==0&&bytes==12);
 assert(vcam_append(in,MAXBYTES)<0&&bytes==12);expect("X","ok");
 routes[0]=(Route){&r,&r,1};
 status=ready=1;initialW=4;initialH=2;memcpy(frames[0],in,12);
 expect("A0","ok");mark(&r,&image);expect("G","active");
 assert(strcmp(cmd("E1"),"ok"));observed=0;expect("E1","ok");expect("V","idle");
 assert(mark(&r,&image));expect("V","waiting");expect("G","active");
 assert(strcmp(cmd("E0"),"ok")&&strcmp(cmd("X"),"ok")&&strcmp(cmd("B"),"ok"));
 assert(!dataHook(&image,0,&out,&n)&&n==8&&!memcmp(out,in,n));
 assert(!dataHook(&image,1,&out,&n)&&n==2&&out[0]==31);expect("V","waiting");
 assert(!dataHook(&image,2,&out,&n)&&out[0]==41);expect("V","video");
 readerGone(&r);expect("V","idle");expect("G","idle");
 routes[0]=(Route){&r,&r,1};assert(mark(&r,&other));
 assert(!dataHook(&image,2,&out,&n));expect("V","waiting");
 problem=4;expect("V","error");forget(&image);forget(&other);assert(!allocated);
 readerGone(&r);expect("E0","ok");expect("V","off");expect("X","ok");
 // Camera2 should never confirm the frame until it has been posted to Discord.
 ready=status=initialW=initialH=1;initialW=4;initialH=2;
 memcpy(frames[0],in,12);
 U y[10]={0},uv[4]={0},rgba[32]={0};
 expect("E1","ok");
 assert(vcam_render(4,2,0,y,9,6,uv,4,4,2,uv+1,3,4,2)<0);
 assert(vcam_render(4,2,0,y,10,6,uv,4,4,2,uv+1,2,4,2)<0);
 assert(!vcam_render(4,2,0,y,10,6,uv,4,4,2,uv+1,3,4,2));
 assert(!memcmp(y,in,4)&&!memcmp(y+6,in+4,4)&&y[4]==0&&y[5]==0);
 assert(uv[0]==31&&uv[1]==41&&uv[2]==32&&uv[3]==42);
 expect("V","waiting");expect("J1","ok");expect("V","video");
 expect("J0","ok");expect("V","idle");expect("J1","ok");expect("V","idle");
 memset(frames[0],235,8);memset(frames[0]+8,128,4);frames[0][0]=16;
 assert(vcam_render(4,2,0,rgba,31,0,0,0,0,0,0,0,0,0)<0);
 assert(!vcam_render(4,2,0,rgba,32,0,0,0,0,0,0,0,0,0));
 assert(!memcmp(rgba,(U[]){0,0,0,255,255,255,255,255},8));
 expect("J1","ok");assert(strstr(cmd("?"),"Camera2"));expect("J0","ok");
 expect("E0","ok");assert(vcam_render(4,2,0,rgba,32,0,0,0,0,0,0,0,0,0)<0);
 puts("PASS: Camera2 YUV interleaving, stride, RGBA conversion, bounds, explicit post and stop");
 puts("PASS: camera arming guard, chunk bounds, full YUV, stale frames, errors and cleanup");
}
