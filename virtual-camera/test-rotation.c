#undef NDEBUG
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include "camera.c"
#define send(s) command((const U*)s,sizeof(s)-1)
static int sensor;
static int get(P m,const char*id,P*out){*out=m;return 0;}
static int readEntry(P p,uint32_t key,Entry*e){
 assert(key==0xe000e);*e=(Entry){key,1,1,&sensor};return 0;
}
static void drop(P p){}
static int openCamera(P m,const char*id,P cb,P*out){return 0;}
int main(){
 U in[]={1,2,3,4,5,6,7,8},buf[8],out[8];
 U expected[4][8]={{1,2,3,4,5,6,7,8},{5,1,6,2,7,3,8,4},{8,7,6,5,4,3,2,1},{4,8,3,7,2,6,1,5}};
 characteristics=get;entryFor=readEntry;releaseMetadata=drop;cameraOpen=openCamera;
 send("A4");assert(correction(4,2)==1&&correction(2,4)==0);
 for(int s=0;s<4;s++){
  sensor=s*90;opened(in,"0",0,0);assert(correction(4,2)==(4-s)%4);
  for(int file=0;file<4;file++)for(int flip=0;flip<2;flip++){
   int fix=correction(4,2),q=(file+fix)%4;
   int w=q%2?2:4,h=8/w;
   scale(buf,w,1,w,h,in,4,2,0,flip,0,q,fix&1);
   int rw=file%2?2:4;
   scale(out,rw,1,rw,8/rw,buf,w,h,0,0,0,s,0);
   for(int i=0;i<8;i++)assert(out[i]==expected[file][flip?(i/rw)*rw+rw-1-i%rw:i]);
  }
 }
 assert(turns(-90)==3&&turns(450)==1);
 send("A0");assert(correction(4,2)==0);
 send("A3");assert(correction(2,4)==3);
 puts("PASS 32 rotation and mirror cases, fallback and override");
}
