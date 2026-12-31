#include <assert.h>
#include <stdio.h>
#include "echo.c"
#define GETTER(n,v) static int n(void*s){return v;}
GETTER(one,1) GETTER(two,2) GETTER(seven,7) GETTER(sample,48000)
static short b[24000];
static float stereo[24000];
int main(void){
 direction=channels=format=one;preset=seven;rate=sample;
 configure(200,50,50);
 b[0]=12000;
 for(int i=0;i<24000;i+=480)mix(b,b+i,480);
 assert(b[0]==12000&&b[9599]==0&&b[9600]==6000&&b[19200]==3000);
 configure(200,0,0);assert(!active&&!filled);
 configure(200,100,50);channels=format=two;
 stereo[0]=.75;stereo[19200]=.75;
 mix(stereo,stereo,12000);
 assert(stereo[19200]==1&&stereo[19201]==0);
 float next[19202]={0};
 mix(b,next,9601);
 for(int i=0;i<19202;i++)assert(next[i]==0);
 next[0]=1;mix(b,next,1);last-=501;mix(b,next+2,9600);
 assert(next[19200]==0);
 sunbird_native_unload();assert(!active&&line[0]==0);
 puts("PASS DSP");
}
