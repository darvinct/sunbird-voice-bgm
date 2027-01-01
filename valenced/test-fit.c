// Linux host test. Build with clang -O2 test-fit.c -ldl -pthread.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "camera.c"
static U pixels[PIX],canvas[PIX*2];
static int dims(P image,int *v){*v=8;return 0;}
static int stride(P image,int k,int *v){*v=k?4:8;return 0;}
static int pixel(P image,int k,int *v){*v=1;return 0;}
static int data(P image,int k,U **addr,int *n){*addr=pixels;*n=k?16:64;return 0;}
static int rect(P image,Rect *r){*r=(Rect){2,2,6,6};return 0;}
static int badRect(P image,Rect *r){*r=(Rect){2,2,10,6};return 0;}
static void receive(P user,const U *s,Z n){assert(n==29);memcpy(user,s,n);}
int main(void){
 int w,h;
 width=height=dims;row=stride;step=pixel;plane=data;cropRect=rect;
 for(int i=0;i<64;i++)pixels[i]=i;
 assert(unpack(pixels,0,&w,&h)&&w==4&&h==4);
 assert(frames[0][0]==18&&frames[0][15]==45&&frames[0][16]==5);
 cropRect=badRect;assert(!unpack(pixels,0,&w,&h));
 for(int i=0;i<16;i++)pixels[i]=(i+i/4)%2?255:0;
 scale(canvas,2,1,2,2,pixels,4,4,0,0,0,0,0);
 for(int i=0;i<4;i++)assert(canvas[i]==128);
 scale(canvas,8,1,8,8,pixels,4,4,0,0,0,0,0);
 assert(canvas[0]==0&&canvas[1]==64&&canvas[2]==191&&canvas[7]==255);
 memset(pixels,90,PIX);
 sarW=16;sarH=15;
 scale(canvas,640,1,640,480,pixels,720,576,0,0,0,0,0);
 assert(viewW==640&&viewH==480&&canvas[0]==90&&canvas[640*480-1]==90);
 sarW=sarH=1;
 int shapes[][2]={{1920,1080},{1080,1920},{640,480},{720,720}};
 int passes=0;
 for(int i=0;i<4;i++)for(int j=0;j<4;j++)for(int r=0;r<4;r++)for(int m=0;m<=3;m++){
  int a=shapes[i][0],b=shapes[i][1];
  int rw=shapes[j][0]/4,rh=shapes[j][1]/4;
  scale(canvas,rw,1,rw,rh,pixels,a,b,0,0,m,r,r&1);
  if(m==1){assert(viewW==outWidth&&viewH==outHeight);}
  else{
   int delta=viewW*b-viewH*a;
   assert(delta<=a+b&&delta>=-a-b);
   assert(viewW<=outWidth&&viewH<=outHeight);
   if(m==2)assert(viewW*9<=outHeight*16+9&&viewH*16<=outWidth*9+16);
   if(m==3)assert(viewW<=outHeight&&viewH<=outWidth);
  }
  int count=0;
  for(int k=0;k<rw*rh;k++){assert(canvas[k]==90||canvas[k]==16);count+=canvas[k]==90;}
  assert(count==viewW*viewH);passes++;
 }
 scale(canvas,640,1,640,480,pixels,1920,1080,0,0,0,0,0);
 char report[30]={0};enabled=1;seen=now();initialW=1920;initialH=1080;
 vcam((const U*)"Z",1,receive,report);
 assert(!strcmp(report,"1920,1080,0640,0480,0640,0360"));
 for(int i=0;i<4;i++){
  scale(canvas,1920,1,1920,1080,pixels,1920,2,0,0,1,i,0);
  scale(canvas,1920,1,1920,1080,pixels,2,1920,0,0,1,i,0);
 }
 printf("PASS %d layout/rotation combinations, padded decoder, SAR, checkerboard, interpolation, extreme crops and size report\n",passes);
 return 0;
}
