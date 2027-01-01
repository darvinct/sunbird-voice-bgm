// ARM64 JNI adapter for the existing Voice BGM 0.6 module. No network access.
#include <jni.h>
#include <stddef.h>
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
static int count,live;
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
 if(!start||!mixer||!shutdownMixer)return 14;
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
JNIEXPORT void JNICALL Java_id_darvinct_bgm_NativeAudio_finishAudio(JNIEnv *e,jobject c){
 if(!live)return;
 live=0;shutdownMixer();
 while(count)detach(installed[--count]);
 // Keep code mapped for already registered AAudio callbacks.
}
