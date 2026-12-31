#define main test_main
#include "test.c"
#undef main
static int released;
static void counted(P img){released++;}
static void countedAsync(P img,int fence){assert(fence==7);released++;}
int main(){
 int reader,imgs[17];P win,x;U *ptr=0;int n=0;
 width=w;height=h;format=yuv;step=ps;row=rs;plane=passthrough;
 getWin=window;capture=sharedOutput=cameraTarget=target;dropImage=counted;dropAsync=countedAsync;
 windowHook(&reader,&win);send("E1");ready=1;status=1;sw=4;sh=2;
 assert(strstr(send("?"),"C01"));
 assert(cameraHook(imgs,&x)!=0&&!x&&strstr(send("?"),"C03"));
 send("E0");send("E1");assert(!sharedHook(win,&x));assert(!targetHook(win,&x));
 assert(strstr(send("?"),"C02"));
 for(int i=0;i<16;i++)assert(mark(&reader,imgs+i));
 x=imgs+16;assert(acquired(0,&reader,&x,0)==-20001&&!x&&released==1);
 int fence=7;x=imgs+16;assert(acquired(0,&reader,&x,&fence)==-20001&&!x&&released==2&&fence==-1);
 assert(strstr(send("?"),"C05"));
 for(int i=0;i<16;i++)forget(imgs+i);
 problem=0;replaced=0;mark(&reader,imgs);
 assert(strstr(send("?"),"C06"));
 assert(!dataHook(imgs,0,&ptr,&n)&&!replaced&&strstr(send("?"),"C07"));
 assert(!dataHook(imgs,2,&ptr,&n)&&!replaced);
 assert(!dataHook(imgs,1,&ptr,&n)&&replaced);
 assert(hardwareHook(imgs,&x)!=0&&!x&&strstr(send("?"),"C04"));
 forget(imgs);
 mark(&reader,imgs);mark(&reader,imgs+1);forget(imgs);mark(&reader,imgs+1);
 int count=0;for(int i=0;i<16;i++)if(slots[i].image==imgs+1)count++;
 assert(count==1);forget(imgs+1);assert(!allocated);
 puts("PASS: 17th frame dropped, async cleanup, no duplicate, partial and full YUV, GPU and unknown targets");
 return 0;
}
