// Host test for bounded luma correction, black bars and device-sized frame reports.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "camera.c"
#define cmd(x) command((const U*)(x),sizeof(x)-1)
static U sourcePixels[PIX],plain[PIX],enhanced[PIX],chroma[PIX];
int main(void){
 assert(strcmp(cmd("Q2"),"ok"));
 assert(!strcmp(cmd("Q0"),"ok")&&!detail);
 for(int y=0;y<36;y++)for(int x=0;x<64;x++)
   sourcePixels[64*y+x]=x<30?36:x<32?76:x<34?168:208;
 scale(plain,40,1,32,32,sourcePixels,64,36,0,0,0,0,0);
 assert(viewW==32&&viewH==18);
 assert(!strcmp(cmd("Q1"),"ok")&&detail);
 scale(enhanced,40,1,32,32,sourcePixels,64,36,0,0,0,0,0);
 int updates=0;
 for(int y=0;y<32;y++)for(int x=0;x<40;x++){
  int i=y*40+x;
  int delta=enhanced[i]-plain[i];
  assert(delta>=-8&&delta<=8);
  if(delta)updates++;
  if(x>=32)assert(enhanced[i]==0);
  else if(y<7||y>=25)assert(enhanced[i]==16);
  else assert(enhanced[i]>=36&&enhanced[i]<=208);
 }
 assert(updates>0);
 assert(enhanced[16*40+16]-enhanced[16*40+15]>plain[16*40+16]-plain[16*40+15]);
 scale(chroma,40,1,32,32,sourcePixels,64,36,1,0,0,0,0);
 for(int i=7*40;i<25*40;i++)assert(chroma[i]==plain[i]);
 scale(enhanced,64,1,64,36,sourcePixels,64,36,0,0,0,0,0);
 assert(!memcmp(enhanced,sourcePixels,64*36));
 memset(sourcePixels,111,sizeof sourcePixels);
 for(int m=0;m<4;m++)for(int r=0;r<4;r++){
  memset(chroma,222,sizeof chroma);
  scale(chroma,1280,2,640,480,sourcePixels,1920,1080,1,1,m,r,r&1);
  for(int i=0;i<640*480;i++)assert((chroma[2*i]==128||chroma[2*i]==111)&&chroma[2*i+1]==222);
 }
 scale(enhanced,640,1,640,480,sourcePixels,1080,1920,0,0,2,1,1);
 assert(viewW==152&&viewH==270);
 scale(enhanced,640,1,640,480,sourcePixels,1080,1920,0,0,0,1,1);
 assert(viewW==360&&viewH==640);
 puts("PASS: luma edge contrast, max change, 1:1 fidelity, chroma stride, padding and aspect size");
}
