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
 puts("PASS: camera arming guard, chunk bounds, full YUV, stale frames, errors and cleanup");
}
