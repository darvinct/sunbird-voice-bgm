#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "mixer.c"
#define cmd(x) command((const Byte*)x,sizeof(x)-1)
static int mic;
static short block[480];
static void stepBlock(void){
 memset(block,0,sizeof block);
 mixPcm(&mic,block,480,48000,1,1,0);
}
static void stage(int value,int rateIn,int seconds){
 assert(!strcmp(cmd("B"),"ok"));
 preparedHz=rateIn;prepared=rateIn*seconds;
 for(int i=0;i<prepared;i++)spare[i]=value;
}
int main(void){
 active=1;listen=0;volume=100;
 stepBlock();stage(8000,44100,6);cmd("N");assert(!playing);
 cmd("P");stepBlock();assert(block[0]==8000);
 stage(16000,48000,8);stepBlock();assert(block[479]==8000&&playing);
 cmd("W2");cmd("N");assert(playing&&blend==0);
 int prev=8000;
 for(int i=0;i<201;i++){
  stepBlock();
  if(!i)assert(block[0]==8000);
  if(i==100)assert(block[0]>=11999&&block[0]<=12001);
  for(int j=0;j<480;j++){int value=block[j];assert(value>=prev-1&&value<=prev+2);prev=value;}
 }
 assert(prev==16000&&blend>=1);
 stage(4000,32000,6);assert(!strcmp(cmd("U"),"queued"));
 cmd("J5990");stepBlock();assert(!strcmp(cmd("Y"),"queued"));
 stepBlock();assert(!strcmp(cmd("Y"),"changed")&&block[0]==16000);
 for(int i=0;i<201;i++)stepBlock();
 assert(block[479]==4000);
 stage(19000,44100,6);cmd("U");cmd("H");
 assert(!queued&&!playing);cmd("P");stepBlock();assert(block[0]==4000);
 stage(7000,44100,4);cmd("N");stepBlock();
 assert(!strcmp(cmd("B"),"fade"));
 for(int i=0;i<10;i++)stepBlock();
 stage(13000,48000,4);cmd("N");cmd("S");stepBlock();
 assert(!playing&&cursor==0&&block[479]==0);
 cmd("P");cmd("W0");stage(5000,24000,3);cmd("N");stepBlock();
 assert(block[0]==5000);
 cmd("W3");stage(2000,32000,1);cmd("N");stepBlock();
 assert(block[0]==5000&&blendRate>=1);
 cmd("Z");assert(!total&&!playing&&!queued);
 puts("PASS manual/automatic crossfade, continuity, rate conversion, skip, pause, stop, off, short tracks");
}
