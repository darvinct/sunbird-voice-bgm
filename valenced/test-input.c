#undef NDEBUG
#include <stdio.h>
#include <assert.h>
#include "mixer.c"
#define send(msg) command((const Byte*)msg,sizeof(msg)-1)
int main(void){
 short out[960]={0};active=1;hz=48000;total=4800;listen=0;
 for(int i=0;i<total;i++)pcm[i]=10000;
 assert(!strcmp(send("P"),"waiting"));
 bgm_record(12,out,480,48000,1,1);
 assert(!strcmp(send("I"),"AudioRecord")&&!playing);
 send("P");bgm_record(12,out,480,48000,1,1);
 assert(cursor==480&&out[0]==1500);
 bgm_record(12,out,0,48000,1,1);assert(cursor==480);
 mixPcm(out,out,480,48000,1,1,0);
 assert(!playing&&pausedByInput&&!strcmp(send("I"),"AAudio"));
 send("P");bgm_record(12,out,480,48000,1,1);
 assert(cursor==480&&playing);
 mixPcm(out,out,480,48000,1,1,0);assert(cursor==960);
 lastAA-=1000;bgm_record(12,out,480,48000,1,1);
 assert(!playing&&cursor==960&&pausedByInput);
 send("P");bgm_record(13,out,480,48000,1,1);
 assert(!playing&&cursor==960);
 sunbird_native_unload();bgm_record(12,out,480,48000,1,1);assert(!stream);
 puts("PASS AudioRecord fallback, AAudio priority, session change, unload");
}
