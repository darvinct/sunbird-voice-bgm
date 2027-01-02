// Simulate a landscape camera surface shown as a portrait tile without rotation.
#undef NDEBUG
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "camera.c"
static U planeData[1280*720*3/2];
#define cmd(t) command((const U*)t,sizeof(t)-1)
static void render(int a,int b,int mode,int sensor){
 int w=1280,h=720;
 initialW=sw=a;initialH=sh=b;status=ready=enabled=1;fill=mode;
 assert(!vcam_render(w,h,sensor,planeData,w*h,w,planeData+w*h,w*h/4,w/2,1,planeData+w*h*5/4,w*h/4,w/2,1));
}
int main(void){
 memset(frames[0],120,sizeof frames[0]);
 assert(!strcmp(cmd("F4"),"ok")&&fill==4);
 assert(!strcmp(cmd("F5"),"ok")&&fill==5);
 assert(strcmp(cmd("F6"),"ok")&&fill==5);
 assert(!strcmp(cmd("A0"),"ok"));
 render(854,480,0,3);assert(viewW==1280&&viewH==719);
 int dims[][2]={{854,480},{1280,720},{720,1280},{480,480}};
 for(int i=0;i<4;i++){
  int a=dims[i][0],b=dims[i][1];
  for(int mode=4;mode<=5;mode++){
   render(a,b,mode,3);
   double observed=(double)viewW*720/1280/(viewH*1280.0/720);
   double ratio=(double)a/b;
   assert(observed/ratio>0.995&&observed/ratio<1.005);
   assert(viewW<=(mode==4?1280:1024));
   if(i<2){
    assert(viewW==(mode==4?1280:1024)&&viewH==(mode==4?228:182));
    assert(planeData[0]==16&&planeData[360*1280+640]==120);
   }
  }
 }
 assert(!strcmp(cmd("A4"),"ok"));
 render(854,480,5,3);assert(viewW==720&&viewH==405);
 puts("PASS portrait compensation 854x480, 1280x720, portrait, square, 20:9 crop and rotation bypass");
 return 0;
}
