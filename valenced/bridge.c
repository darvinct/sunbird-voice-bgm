// ARM64 JNI adapter for the existing Voice BGM 0.6 module. No network access.
#include <jni.h>
#include <stddef.h>
#include <stdint.h>
typedef size_t Z;
typedef unsigned char Byte;
typedef void (*Reply)(void*,const Byte*,Z);
typedef struct {
 unsigned version; Z ctx; void (*log)(Z,unsigned,const Byte*,Z);
 int (*hook)(Z,void*,void*,void**);
 int (*unhook)(Z,void*);
 int (*query)(Z,const Byte*,Z,Reply,void*);
} Api;
extern void *dlopen(const char*,int),*dlsym(void*,const char*);
extern Z strlen(const char*);
static void (*mixer)(const Byte*,Z,Reply,void*);
static void (*shutdownMixer)(void);
static void *(*attach)(void*,void*,void**);
static int (*detach)(void*);
static void *installed[2];
static int count;
static _Atomic int live;
static void (*recordPcm)(int,void*,int,int,int,int);
static int bindAudio(Z ctx,void *target,void *replacement,void **original){
 if(count>=2)return -1;
 void *token=attach(target,replacement,original);
 if(!token)return -1;
 installed[count++]=token;
 return 0;
}
static int home(Z ctx,const Byte*key,Z n,Reply reply,void*slot){
 if(n!=4||key[0]!='h'||key[1]!='o'||key[2]!='m'||key[3]!='e')return -1;
 reply(slot,(const Byte*)ctx,strlen((const char*)ctx));return 0;
}
static void *openPath(JNIEnv *e,jstring path){
 const char *p=(*e)->GetStringUTFChars(e,path,0);
 if(!p)return 0;
 void *handle=dlopen(p,2);
 (*e)->ReleaseStringUTFChars(e,path,p);
 return handle;
}
JNIEXPORT jint JNICALL Java_id_darvinct_bgm_NativeAudio_boot(JNIEnv*e,jobject c,jstring sh,jstring audio,jstring dir){
 if(live)return 0;
 static void *lib;
 if(!lib)lib=openPath(e,sh);
 if(!lib)return 11;
 int (*init)(int,_Bool)=dlsym(lib,"shadowhook_init");
 int (*mode)(void)=dlsym(lib,"shadowhook_get_mode");
 attach=dlsym(lib,"shadowhook_hook_func_addr");
 detach=dlsym(lib,"shadowhook_unhook");
 if(!init||!mode||!attach||!detach)return 20;
 int result=init(1,0);
 if(result!=0)return 100+result;
 if(mode()!=1)return 21;
 static void *a;
 if(!a)a=openPath(e,audio);
 if(!a)return 13;
 int (*start)(const Api*)=dlsym(a,"sunbird_native_init");
 shutdownMixer=dlsym(a,"sunbird_native_unload");
 mixer=dlsym(a,"bgm");
 recordPcm=dlsym(a,"bgm_record");
 if(!start||!mixer||!shutdownMixer||!recordPcm)return 14;
 const char *base=(*e)->GetStringUTFChars(e,dir,0);
 if(!base)return 15;
 Api api={1,(Z)base,0,bindAudio,0,home};
 int rc=start(&api);
 (*e)->ReleaseStringUTFChars(e,dir,base);
 live=rc==0;return rc;
}
static void answer(void *slot,const Byte *text,Z n){
 char *out=slot;
 if(n>511)n=511;
 for(Z i=0;i<n;i++)out[i]=text[i];
 out[n]=0;
}
JNIEXPORT jstring JNICALL Java_id_darvinct_bgm_NativeAudio_send(JNIEnv *e,jobject c,jstring arg){
 char result[512]={0};
 if(!live)return (*e)->NewStringUTF(e,"Mixer nonaktif");
 const char *cmd=(*e)->GetStringUTFChars(e,arg,0);
 if(!cmd)return 0;
 mixer((const Byte*)cmd,strlen(cmd),answer,result);
 (*e)->ReleaseStringUTFChars(e,arg,cmd);
 return (*e)->NewStringUTF(e,result);
}
static void closeCamera(void);
JNIEXPORT void JNICALL Java_id_darvinct_bgm_NativeAudio_finishAudio(JNIEnv *e,jobject c){
 if(!live)return;
 live=0;shutdownMixer();closeCamera();
 while(count)detach(installed[--count]);
 // Keep code mapped for already registered AAudio callbacks.
}

// Android AudioRecord.read returns bytes for direct buffers/byte[],
// elements for short[]/float[]. No recording is retained.
JNIEXPORT void JNICALL Java_id_darvinct_bgm_NativeAudio_record(JNIEnv*e,jobject self,
 jobject data,jint unit,jint offset,jint countIn,jint session,jint rate,jint ch,jint format){
 if(!live||!data||session<=0||rate<8000||rate>192000||ch<1||ch>2||
    countIn<=0||offset<0||(format!=1&&format!=2))return;
 int width=format==1?2:4;
 if(unit!=0&&unit!=1&&unit!=width)return;
 int bytes=unit?unit:1;
 int frameBytes=ch*width;
 if(countIn>32768*frameBytes||(countIn*bytes)%frameBytes)return;
 int frames=countIn*bytes/frameBytes;
 if(frames<=0||frames>32768)return;
 if(!unit){
  if(offset||(*e)->GetDirectBufferCapacity(e,data)<countIn)return;
  void*buffer=(*e)->GetDirectBufferAddress(e,data);
  if(buffer&&!((uintptr_t)buffer%width))recordPcm(session,buffer,frames,rate,ch,format);
  return;
 }
 jsize size=(*e)->GetArrayLength(e,data);
 if(offset>size-countIn||((Z)offset*unit)%width)return;
 void*base=(*e)->GetPrimitiveArrayCritical(e,data,0);
 if(!base)return;
 recordPcm(session,(Byte*)base+(Z)offset*unit,frames,rate,ch,format);
 (*e)->ReleasePrimitiveArrayCritical(e,data,base,0);
}

// Called by one worker so decoding and filesystem I/O never hold the Java
// control monitor. Only the four staging commands may use this entry point.
JNIEXPORT jstring JNICALL Java_id_darvinct_bgm_NativeAudio_stage(JNIEnv *e,jobject c,jstring arg){
 jchar cmd=0;
 if(!(*e)->GetStringLength(e,arg))return 0;
 (*e)->GetStringRegion(e,arg,0,1,&cmd);
 if(cmd!='D'&&cmd!='F'&&cmd!='K'&&cmd!='R')return 0;
 return Java_id_darvinct_bgm_NativeAudio_send(e,c,arg);
}

// Independent registrations. A failed camera init rolls back only video.
static void *cameraTokens[24];
static int videoCount;
static _Atomic int cameraReady;
static void (*shutdownCamera)(void);
static void (*videoCmd)(const Byte*,Z,Reply,void*);
static int (*renderFrame)(int,int,int,Byte*,Z,int,Byte*,Z,int,int,Byte*,Z,int,int);
static int (*appendVideo)(const Byte*,Z);
static int bindCamera(Z ctx,void *target,void *replacement,void **original){
 if(videoCount>=24)return -1;
 void *token=attach(target,replacement,original);
 if(!token)return -1;
 cameraTokens[videoCount++]=token;
 return 0;
}
static void closeCamera(void){
 if(cameraReady){
  cameraReady=0;
  shutdownCamera();
 }
 while(videoCount)detach(cameraTokens[--videoCount]);
}
JNIEXPORT jint JNICALL Java_id_darvinct_bgm_NativeAudio_cameraBoot(JNIEnv*e,jobject c,jstring path){
 if(cameraReady)return 0;
 if(!live||!attach||!detach)return 10;
 static void *module;
 if(!module)module=openPath(e,path);
 if(!module)return 11;
 int (*start)(const Api*)=dlsym(module,"sunbird_native_init");
 shutdownCamera=dlsym(module,"sunbird_native_unload");
 videoCmd=dlsym(module,"vcam");
 renderFrame=dlsym(module,"vcam_render");
 appendVideo=dlsym(module,"vcam_append");
 if(!start||!shutdownCamera||!videoCmd||!appendVideo||!renderFrame)return 12;
 Api api={1,0,0,bindCamera,0,0};
 int rc=start(&api);
 if(rc){
  int fail=rc==4?100+videoCount:rc;
  closeCamera();return fail;
 }
 cameraReady=1;return 0;
}
JNIEXPORT jstring JNICALL Java_id_darvinct_bgm_NativeAudio_camera(JNIEnv *e,jobject c,jstring arg){
 if(!cameraReady)return (*e)->NewStringUTF(e,"Kamera belum siap");
 char result[512]={0};
 const char *cmd=(*e)->GetStringUTFChars(e,arg,0);
 if(!cmd)return 0;
 videoCmd((const Byte*)cmd,strlen(cmd),answer,result);
 (*e)->ReleaseStringUTFChars(e,arg,cmd);
 return (*e)->NewStringUTF(e,result);
}
JNIEXPORT jint JNICALL Java_id_darvinct_bgm_NativeAudio_appendVideo(JNIEnv*e,jobject c,jbyteArray data,jint n){
 if(!cameraReady||!data||n<=0||n>65536||n>(*e)->GetArrayLength(e,data))return -1;
 jbyte *p=(*e)->GetByteArrayElements(e,data,0);
 if(!p)return -2;
 int rc=appendVideo((Byte*)p,(Z)n);
 (*e)->ReleaseByteArrayElements(e,data,p,JNI_ABORT);
 return rc;
}

JNIEXPORT jint JNICALL Java_id_darvinct_bgm_NativeAudio_renderFrame(JNIEnv *e,jobject self,
 jint w,jint h,jint sensor,jobject y,jint yr,jobject u,jint ur,jint up,jobject v,jint vr,jint vp){
 if(!cameraReady||!renderFrame||!y||(!!u!=!!v))return -1;
 Byte *yp=(*e)->GetDirectBufferAddress(e,y);
 Byte *ub=u?(*e)->GetDirectBufferAddress(e,u):0;
 Byte *vb=v?(*e)->GetDirectBufferAddress(e,v):0;
 jlong yc=(*e)->GetDirectBufferCapacity(e,y);
 jlong uc=u?(*e)->GetDirectBufferCapacity(e,u):0;
 jlong vc=v?(*e)->GetDirectBufferCapacity(e,v):0;
 if(!yp||yc<=0||(u&&(!ub||!vb||uc<=0||vc<=0)))return -1;
 return renderFrame(w,h,sensor,yp,yc,yr,ub,uc,ur,up,vb,vc,vr,vp);
}
