#include <assert.h>
#include <stdio.h>
#include "mixer.c"
static int one(void*s){return 1;}
static int comm(void*s){return 7;}
static int sample(void*s){return 48000;}
static int two(void*s){return 2;}
#define send(x) command((const Byte*)x,sizeof(x)-1)
int main(int argc,char**argv){
 assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);
 send("B");used=fread(raw,1,MAX,f);fclose(f);
 while(!strcmp(send("F"),"more")){}
 assert(total>10000&&hz==44100);
 active=1;rate=sample;channels=format=direction=one;preset=comm;
 short buf[480]={0};void*s=&buf;
 send("P");assert(!playing);
 mix(s,buf,480);send("P");assert(playing);
 int changed=0;
 for(int i=0;i<25;i++){memset(buf,0,sizeof buf);mix(s,buf,480);for(int j=0;j<480;j++)changed+=buf[j]!=0;}
 assert(changed>2000);send("H");double pos=cursor;mix(s,buf,480);assert(cursor==pos);
 send("S");assert(cursor==0);send("L1");send("P");cursor=total;mix(s,buf,480);assert(playing&&cursor>0);
 pcm[0]=32767;cursor=0;buf[0]=32600;mix(s,buf,1);assert(buf[0]==32767);
 float pair[2]={0};channels=format=two;cursor=0;mix(s,pair,1);assert(pair[0]==pair[1]&&pair[0]>0.14);
 preset=one;pos=cursor;mix(s,pair,1);assert(cursor==pos);
 preset=comm;last-=1000;mix(s,pair,1);assert(!playing);
 sunbird_native_unload();assert(!active);
 puts("PASS");
}
