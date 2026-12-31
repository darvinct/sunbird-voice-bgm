#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "mixer.c"
static int one(void*s){return 1;}
static int comm(void*s){return 7;}
static int sample(void*s){return 48000;}
static int two(void*s){return 2;}
#define send(x) command((const Byte*)x,sizeof(x)-1)
static char snap[16];
static void capture(void*s,const Byte*b,Z n){assert(n==15);memcpy(snap,b,n);snap[n]=0;}
int main(int argc,char**argv){
 assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);
 send("B");used=fread(raw,1,MAX,f);fclose(f);
 while(!strcmp(send("F"),"more")){}
 assert(total>10000&&hz==44100);
 active=1;rate=sample;channels=format=direction=one;preset=comm;
 short buf[480]={0};void*s=&buf;
 send("P");assert(!playing);
 mix(s,buf,480);send("P");assert(playing);
 short local[480]={0};
 pcm[0]=16000;buf[0]=10000;mix(s,buf,1);render(0,0,local,1);
 assert(local[0]==4000&&buf[0]==12400);
 send("M0");cursor=0;buf[0]=10000;mix(s,buf,1);render(0,0,local,1);
 assert(!local[0]&&buf[0]==12400);
 send("M1");send("G-");send("V0");cursor=0;buf[0]=10000;
 mix(s,buf,1);render(0,0,local,1);assert(local[0]==1600&&buf[0]==10000);
 send("V100");cursor=0;buf[0]=0;mix(s,buf,1);assert(buf[0]==16000);
 send("V101");assert(volume==100);send("V99");assert(volume==99);
 send("V50");cursor=0;buf[0]=0;mix(s,buf,1);assert(buf[0]==8000);
 send("V15");mix(s,buf,480);send("H");render(0,0,local,480);
 for(int i=0;i<480;i++)assert(!local[i]);
 send("P");mix(s,buf,480);send("S");assert(put==take);send("P");
 send("H");assert(!strcmp(send("J100"),"ok")&&cursor==4410&&!playing&&put==take);
 bgm((const Byte*)"Q",1,capture,0);assert(!strncmp(snap,"000100,",7)&&snap[14]=='1');
 send("P");mix(s,buf,480);assert(put>take);
 send("J200");assert(cursor==8820&&playing&&put==take);send("Jx");assert(cursor==8820);
 send("J999999");assert(cursor==total-1);send("J0");assert(cursor==0&&playing);
 int changed=0;
 for(int i=0;i<25;i++){memset(buf,0,sizeof buf);mix(s,buf,480);for(int j=0;j<480;j++)changed+=buf[j]!=0;}
 assert(changed>2000);send("H");double pos=cursor;mix(s,buf,480);assert(cursor==pos);
 send("S");assert(cursor==0);send("L1");send("P");cursor=total;mix(s,buf,480);assert(playing&&cursor>0);
 pcm[0]=32767;cursor=0;buf[0]=32600;mix(s,buf,1);assert(buf[0]==32767);
 float pair[2]={0};channels=format=two;cursor=0;mix(s,pair,1);assert(pair[0]==pair[1]&&pair[0]>0.14);
 preset=one;pos=cursor;mix(s,pair,1);assert(cursor==pos);
 preset=comm;last-=1000;assert(!strcmp(send("T"),"on"));
 mix(s,pair,1);assert(playing&&cursor>pos);
 last-=3200;assert(!strcmp(send("T"),"paused"));assert(!playing);
 assert(!strcmp(send("P"),"waiting"));
 mix(s,pair,1);assert(!playing);send("P");assert(playing);
 mix(&pair,pair,1);assert(!playing);assert(!strcmp(send("T"),"paused"));
 send("S");assert(!strcmp(send("T"),"off"));
 preset=one;last-=5000;mix(s,pair,1);assert(strstr(send("?"),"preset"));
 sunbird_native_unload();assert(!active);
 puts("PASS");
}
