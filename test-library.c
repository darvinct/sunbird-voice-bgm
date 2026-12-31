#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "mixer.c"
static char result[256];
static void receive(void*s,const Byte*p,Z n){assert(n<256);memcpy(result,p,n);result[n]=0;}
static char* send(const char*msg){bgm((const Byte*)msg,strlen(msg),receive,0);return result;}
static void decoded(void){while(!strcmp(send("F"),"more")){}assert(!strcmp(result,"ok"));}
int main(int argc,char**argv){
 assert(argc==3);
 setHome(0,(const Byte*)argv[1],strlen(argv[1]));
 FILE*original=fopen(argv[2],"rb");assert(original);
 send("B");used=fread(raw,1,MAX,original);assert(used>0);
 int bytes=used;decoded();
 char key[17],cmd[18];assert(strlen(send("K"))==16);
 memcpy(key,result,17);assert(!strcmp(send("K"),key));
 assert(strcmp(send("X../../not-a-file"),"ok"));
 sunbird_native_unload();memset(raw,0,bytes);
 setHome(0,(const Byte*)argv[1],strlen(argv[1]));
 cmd[0]='R';memcpy(cmd+1,key,17);
 send("B");assert(!strcmp(send(cmd),"ok")&&used==bytes);decoded();
 assert(!strcmp(send("N"),"Siap")&&!playing);
 stream=raw;last=now();listen=0;
 send("P");assert(playing);send("B");send(cmd);decoded();last=now();send("N");assert(playing);
 send("B");send("S");send(cmd);decoded();send("N");assert(!playing);
 cmd[0]='X';assert(!strcmp(send(cmd),"ok"));
 send("B");cmd[0]='R';assert(strcmp(send(cmd),"ok"));
 rewind(original);assert(fread(raw,1,MAX,original)==bytes);fclose(original);
 puts("PASS import, duplicate, reload, resume, cancel, delete local copy");
}
