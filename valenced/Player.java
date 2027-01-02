package id.darvinct.bgm;

import android.app.*;
import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.os.*;
import android.provider.OpenableColumns;
import android.view.*;
import android.widget.*;
import app.valenced.plugins.*;
import kotlin.Unit;
import de.robv.android.xposed.*;
import java.io.*;
import java.util.*;
import java.lang.reflect.Method;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;

public final class Player implements Application.ActivityLifecycleCallbacks {
    public interface Audio {
        int boot(String hooks,String audio,String directory);
        String send(String command);
        String stage(String command);
        void record(Object data,int unit,int offset,int count,int session,int rate,int channels,int format);
        int cameraBoot(String path);
        String camera(String command);
        int renderFrame(int w,int h,int sensor,java.nio.ByteBuffer y,int yr,java.nio.ByteBuffer u,int ur,int up,java.nio.ByteBuffer v,int vr,int vp);
        int appendVideo(byte[] data,int n);
        void finishAudio();
    }
    private Audio engine;
    private volatile String recordStatus="AudioRecord belum terbaca";
    private volatile long recordAt;
    private Set<XC_MethodHook.Unhook> recordHooks=Collections.emptySet();
    private final MicPolicy micPolicy=new MicPolicy();
    private final Map<android.media.AudioRecord,MicProbe> probes=new WeakHashMap<>();
    private volatile long excludedAt,acceptedAt;
    private volatile int excludedSource;
    private volatile String acceptedStatus="";
    // No binder or device enumeration on the AudioRecord callback thread.
    // A lease is specific to this AudioRecord and expires if checks stall.
    private final class MicProbe implements Runnable {
        final java.lang.ref.WeakReference<android.media.AudioRecord> ref;
        final int session,source;
        volatile long checked;
        volatile boolean pending,allowed;
        volatile String detail="Memeriksa jalur mic…";
        MicProbe(android.media.AudioRecord rec,int id,int src){
            ref=new java.lang.ref.WeakReference<>(rec);session=id;source=src;
        }
        boolean verified(long now){
            if(!pending&&(checked==0||now-checked>=250000000L)){
                pending=true;
                if(!main.post(this))pending=false;
            }
            return MicPolicy.fresh(now,checked)&&allowed;
        }
        public void run(){
            if(dead){pending=false;return;}
            boolean ok=false;
            String result="R05 • Perangkat mic belum terbaca";
            try{
                android.media.AudioRecord rec=ref.get();
                Application application=app;
                if(rec!=null&&application!=null&&rec.getAudioSessionId()==session&&rec.getAudioSource()==source&&
                        rec.getRecordingState()==android.media.AudioRecord.RECORDSTATE_RECORDING){
                    android.media.AudioRecordingConfiguration config=configuration(rec);
                    android.media.AudioDeviceInfo dev=rec.getRoutedDevice();
                    if(dev==null&&config!=null)dev=config.getAudioDevice();
                    android.media.AudioManager manager=(android.media.AudioManager)application.getSystemService(Context.AUDIO_SERVICE);
                    String mic=dev==null||!dev.isSource()?null:MicPolicy.deviceName(dev.getType());
                    if(config!=null&&config.getClientAudioSource()==MicPolicy.REMOTE_SUBMIX)
                        result="R02 • Audio layar dilewati";
                    else if(dev!=null&&mic==null)result="R02 • Input non-mic dilewati (tipe "+dev.getType()+")";
                    else if(mic==null||manager==null)result="R05 • Jalur mic belum diketahui";
                    else if(manager.getMode()!=android.media.AudioManager.MODE_IN_COMMUNICATION)
                        result="R06 • Menunggu mode komunikasi Android";
                    else if(manager.isMicrophoneMute()||silenced(config))
                        result="R07 • Android membisukan mic";
                    else{ok=true;result="Mic aktif • "+mic;}
                }
            }catch(Exception|LinkageError ignored){result="R05 • Jalur mic tidak bisa diperiksa";}
            detail=result+" • "+MicPolicy.sourceName(source);
            allowed=ok;checked=System.nanoTime();pending=false;
        }
    }
    // API 29+ has per-recorder silencing. The build also targets API 28.
    private static android.media.AudioRecordingConfiguration configuration(android.media.AudioRecord rec)throws Exception{
        if(Build.VERSION.SDK_INT<29)return null;
        return (android.media.AudioRecordingConfiguration)android.media.AudioRecord.class
            .getMethod("getActiveRecordingConfiguration").invoke(rec);
    }
    private static boolean silenced(android.media.AudioRecordingConfiguration config)throws Exception{
        return config!=null&&Boolean.TRUE.equals(android.media.AudioRecordingConfiguration.class
            .getMethod("isClientSilenced").invoke(config));
    }
    private MicProbe probeFor(android.media.AudioRecord rec,int id,int src){
        synchronized(probes){
            MicProbe p=probes.get(rec);
            if(p==null||p.session!=id||p.source!=src){p=new MicProbe(rec,id,src);probes.put(rec,p);}
            return p;
        }
    }
    private String recordReport(){
        long now=System.nanoTime();
        String text=MicPolicy.fresh(now,acceptedAt)?acceptedStatus:
            MicPolicy.fresh(now,recordAt)?recordStatus:
            recordAt==0&&acceptedAt==0?recordStatus:"AudioRecord terhenti";
        if(MicPolicy.fresh(now,excludedAt)){
            String extra=excludedSource==MicPolicy.REMOTE_SUBMIX?"Audio layar dilewati • REMOTE_SUBMIX (8)":
                "R02 • "+MicPolicy.sourceName(excludedSource)+" dilewati";
            if(acceptedAt==0&&recordAt==0)return extra;
            text+="\n"+extra;
        }
        return text;
    }
    private void installRecord(){
        try{
            recordHooks=XposedBridge.hookAllMethods(android.media.AudioRecord.class,"read",new RecordListener());
            if(recordHooks==null||recordHooks.isEmpty())recordStatus="R01 • AudioRecord tidak terpasang";
        }catch(Throwable ignored){recordStatus="R01 • AudioRecord tidak tersedia";}
    }
    private void removeRecord(){
        if(recordHooks!=null)for(XC_MethodHook.Unhook u:recordHooks)try{u.unhook();}catch(Throwable ignored){}
        recordHooks=Collections.emptySet();
    }
    private final class RecordListener extends XC_MethodHook {
        // A short overload can call the readMode overload. Only mix the outer read.
        private final ThreadLocal<Integer> depth=new ThreadLocal<>();
        protected void beforeHookedMethod(MethodHookParam p){
            Integer d=depth.get();depth.set(d==null?1:d+1);
        }
        protected void afterHookedMethod(MethodHookParam p){
            Integer d=depth.get();
            if(d==null)return;
            if(d>1){depth.set(d-1);return;}
            depth.remove();
            if(dead||!ready||p.hasThrowable()||!(p.getResult() instanceof Integer))return;
            int n=(Integer)p.getResult();
            if(n<=0)return;
            try{
                android.media.AudioRecord rec=(android.media.AudioRecord)p.thisObject;
                int src=rec.getAudioSource();
                long now=System.nanoTime();
                if(src!=MicPolicy.COMMUNICATION&&!MicPolicy.candidate(src)){
                    excludedSource=src;excludedAt=now;return;
                }
                int enc=rec.getAudioFormat(),ch=rec.getChannelCount(),rate=rec.getSampleRate(),id=rec.getAudioSessionId();
                int fmt=enc==android.media.AudioFormat.ENCODING_PCM_16BIT?1:enc==android.media.AudioFormat.ENCODING_PCM_FLOAT?2:0;
                Object buf=p.args[0];
                int unit=buf instanceof byte[]?1:buf instanceof short[]?2:buf instanceof float[]?4:
                    buf instanceof java.nio.ByteBuffer&&((java.nio.ByteBuffer)buf).isDirect()&&!((java.nio.ByteBuffer)buf).isReadOnly()?0:-1;
                if(unit<0||fmt==0||id<=0||ch<1||ch>2||rate<8000||rate>192000||unit>1&&unit!=fmt*2){
                    recordStatus="R03 • Format AudioRecord tidak didukung";recordAt=System.nanoTime();return;
                }
                MicProbe probe=src==MicPolicy.COMMUNICATION?null:probeFor(rec,id,src);
                boolean verified=probe!=null&&probe.verified(now);
                if(!micPolicy.select(src,id,verified,now)){
                    if(probe!=null&&!verified){recordStatus=probe.detail;recordAt=now;}
                    return;
                }
                engine.record(buf,unit,unit==0?0:(Integer)p.args[1],n,id,rate,ch,fmt);
                acceptedStatus=probe==null?"Mic aktif • VOICE_COMMUNICATION (7)":probe.detail;acceptedAt=now;
            }catch(Throwable ignored){recordStatus="R04 • AudioRecord gagal diproses";recordAt=System.nanoTime();}
        }
    }
    private String routeStatus(){
        String route=send("I");
        if(route.equals("AAudio")||route.equals("AudioRecord"))return route+" • "+send("?");
        String extra=recordReport();
        return extra.startsWith("AudioRecord")?send("?")+" • "+extra:extra;
    }
    private String send(String command){
        // Stream data, saves and decode are confined to the loader worker.
        return "DFKR".indexOf(command.charAt(0))>=0?engine.stage(command):engine.send(command);
    }
    private int loadEngine(File dir) throws Exception {
        if(engine==null){
            File jar=new File(dir,"audio.jar");
            if(!jar.isFile()||(!jar.setReadOnly()&&jar.canWrite()))return 16;
            if(!new File(dir,"libshadowhook_nothing.so").isFile())return 17;
            dalvik.system.DexClassLoader loader=new dalvik.system.DexClassLoader(
                jar.getAbsolutePath(),null,dir.getAbsolutePath(),Player.class.getClassLoader());
            String helper=loader.findLibrary("shadowhook_nothing");
            if(helper==null||!new File(helper).getCanonicalFile().equals(new File(dir,"libshadowhook_nothing.so").getCanonicalFile()))return 18;
            Class<?> implementation=loader.loadClass("id.darvinct.bgm.NativeAudio");
            if(implementation.getClassLoader()!=loader)return 19;
            engine=(Audio)implementation.getConstructor().newInstance();
        }
        return engine.boot(new File(dir,"libshadowhook.so").getAbsolutePath(),
            new File(dir,"libbgm-val.so").getAbsolutePath(),store.getAbsolutePath());
    }
    private final Handler main=new Handler(Looper.getMainLooper());
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private final Properties prefs=new Properties();
    private volatile boolean dead,ready,busy,starting;
    private volatile String failure="";
    private File moduleDir;
    private volatile boolean nativeStarted;
    private final Object playback=new Object();
    private volatile boolean cancelled;
    private boolean preparingNext,autoFailed;
    private String queuedKey="",shownKey=null;
    private Button transport;
    private long syncTime;
    private int syncPosition,syncDuration,lastSecond=-1;
    private boolean animateProgress;
    private AlertDialog diagnostics;
    private File store;
    private Activity activity;
    private volatile Application app;
    private Class<?> launcher;
    private Button dock;
    private Dialog panel;
    private TextView title,state,time;
    private SeekBar position;
    private boolean dragging;
    private String loaded="";
    private XC_MethodHook.Unhook resultHook;
    private static final int PICK=0x47B6;
    public static PluginBuilder plugin(){
        PluginBuilder p=new PluginBuilder();
        final Player[] owner=new Player[1];
        p.start(ctx->{
            Player v=owner[0]=new Player();
            v.moduleDir=ctx.getPluginDir();
            v.store=ctx.getStorageDir();
            ctx.withAppContext(c->{
                v.main.post(()->{
                    Context base=c instanceof Application?c:c.getApplicationContext();
                    if(base instanceof Application)v.observe((Application)base);
                });
                return Unit.INSTANCE;
            });
            ctx.withAppActivity(a->{v.main.post(()->v.attach(a));return Unit.INSTANCE;});
            v.main.post(v::startMixer);
            return Unit.INSTANCE;
        });
        p.stop(ctx->{
            Player v=owner[0];
            if(v!=null){v.stop();owner[0]=null;}
            ctx.requireReload();
            return Unit.INSTANCE;
        });
        return p;
    }
    private void startMixer(){
        if(dead||ready||starting)return;
        starting=true;failure="";
        submit(()->init(moduleDir));
    }
    private static String explain(int code){
        switch(code){
            case 2:return "AAudio tidak tersedia.";
            case 3:return "API mic tidak lengkap. Perlu Android 9+.";
            case 4:return "Input AAudio tidak bisa disiapkan. Keluar VC lalu coba lagi.";
            case 11:return "Modul ShadowHook gagal dimuat.";
            case 16:return "audio.jar tidak siap. Perbarui ZIP dan mulai ulang Discord.";
            case 17:return "File pendamping ShadowHook tidak ada. Pasang ZIP lengkap.";
            case 18:return "Android tidak menemukan pustaka pendamping di folder plugin.";
            case 19:return "Versi modul audio tercampur. Tutup penuh Discord.";
            case 20:return "API ShadowHook tidak lengkap. Cek versi ZIP.";
            case 21:return "Mode ShadowHook tidak cocok. Mulai ulang Discord.";
            case 112:return "ShadowHook 12 • Pemuatan pustaka Android gagal. Tutup penuh Discord dan buka lagi.";
            case 13:case 14:return "Modul audio rusak atau tidak kompatibel.";
            default:return code>=100?"ShadowHook gagal dimulai • kode "+(code-100)+". Mulai ulang Discord.":"Mixer tidak bisa dimulai.";
        }
    }
    private void init(File dir){
        try {
            File settings=new File(store,"player.properties");
            if(settings.isFile())try(InputStream in=new FileInputStream(settings)){prefs.load(in);}
            catch(IOException|IllegalArgumentException ignored){prefs.clear();message("Preferensi rusak. Memakai setelan awal.");}
            if(dead)return;
            int rc=loadEngine(dir);
            if(rc!=0){failure="M"+rc+" • "+explain(rc);return;}
            nativeStarted=true;
            send("V"+number("vc",15,100));send("G"+(char)(35+number("hp",25,80)));
            send(flag("loop")?"L1":"L0");send(flag("monitor")?"M1":"M0");
            send("W"+number("fade",2,3));
            installRecord();
            ready=true;
        }catch(Throwable e){
            if(e instanceof java.lang.reflect.InvocationTargetException&&e.getCause()!=null)e=e.getCause();
            failure="M01 • "+e.getClass().getSimpleName()+" • Periksa ZIP ARM64 dan mulai ulang Discord.";
        }finally{
            starting=false;
            main.post(()->{
                if(dead)return;
                if(diagnostics!=null&&diagnostics.isShowing())diagnostics.dismiss();
                if(ready)message("Mixer siap. Masuk VC lalu tekan Putar.");
                else message(failure);
                refreshDock();
            });
        }
    }
    private boolean flag(String key){return "1".equals(prefs.getProperty(key,"0"));}
    private int number(String key,int fallback,int max){
        try{return Math.max(0,Math.min(max,Integer.parseInt(prefs.getProperty(key))));}
        catch(Exception e){return fallback;}
    }
    private void save(){
        File tmp=new File(store,"player.tmp");
        try{
            try(OutputStream out=new FileOutputStream(tmp)){prefs.store(out,null);}
            if(!tmp.renameTo(new File(store,"player.properties")))throw new IOException();
        }catch(Exception e){message("Gagal menyimpan daftar lagu");}
    }
    private synchronized void submit(Runnable r){if(!dead)worker.execute(r);}
    private void persist(){submit(this::save);}
    private synchronized void stop(){
        if(dead)return;
        dead=true;
        if(ready)halt("S");
        main.post(()->{detach();if(app!=null)app.unregisterActivityLifecycleCallbacks(this);});
        main.removeCallbacks(videoTick);
        videoWorker.execute(()->{
            worker.execute(()->{if(cameraRoute!=null)cameraRoute.shutdown();removeRecord();if(nativeStarted){ready=false;engine.finishAudio();nativeStarted=false;}});
            worker.shutdown();
        });
        videoWorker.shutdown();
    }
    private void message(String s){
        main.post(()->{if(!dead&&activity!=null)Toast.makeText(activity,s,Toast.LENGTH_LONG).show();});
    }
    private int dp(int n){return Math.round(n*activity.getResources().getDisplayMetrics().density);}
    private void observe(Application application){
        if(dead||app!=null)return;
        app=application;
        app.registerActivityLifecycleCallbacks(this);
    }
    private static boolean destroyed(Activity a){
        return a==null||a.isFinishing()||a.isDestroyed();
    }
    private void refreshDock(){
        if(dead||destroyed(activity))return;
        if(dock==null||dock.getParent()==null||dock.getRootView()!=activity.getWindow().getDecorView()){
            attach(activity);return;
        }
        String label=ready?"♫ BGM":starting?"BGM …":"BGM !";
        if(!label.contentEquals(dock.getText()))dock.setText(label);
        ViewGroup parent=(ViewGroup)dock.getParent();
        if(parent.indexOfChild(dock)<parent.getChildCount()-1)dock.bringToFront();
        if(parent.getWidth()>0&&parent.getHeight()>0&&dock.getWidth()>0){
            float x=Math.max(0,Math.min(dock.getX(),parent.getWidth()-dock.getWidth()));
            float y=Math.max(0,Math.min(dock.getY(),parent.getHeight()-dock.getHeight()));
            if(x!=dock.getX())dock.setX(x);
            if(y!=dock.getY())dock.setY(y);
        }
    }
    private void attach(Activity a){
        if(dead||destroyed(a))return;
        observe(a.getApplication());
        if(launcher==null)launcher=a.getClass();
        if(activity==a&&dock!=null&&dock.getParent()!=null&&dock.getRootView()==a.getWindow().getDecorView()){
            refreshDock();return;
        }
        if(activity!=a)detach();
        else if(dock!=null&&dock.getParent() instanceof ViewGroup)((ViewGroup)dock.getParent()).removeView(dock);
        activity=a;
        dock=new Button(a);dock.setText("♫ BGM");dock.setTextColor(0xffffffff);
        dock.setTextSize(12);dock.setPadding(0,0,0,0);
        android.graphics.drawable.GradientDrawable shape=new android.graphics.drawable.GradientDrawable();
        shape.setCornerRadius(dp(20));shape.setColor(0xea5865f2);dock.setBackgroundDrawable(shape);
        FrameLayout.LayoutParams params=new FrameLayout.LayoutParams(dp(78),dp(40),Gravity.TOP|Gravity.LEFT);
        params.topMargin=dp(102);params.leftMargin=Math.max(0,a.getResources().getDisplayMetrics().widthPixels-dp(90));
        a.addContentView(dock,params);
        dock.setElevation(dp(12));
        dock.post(()->{if(activity==a&&!dead&&dock!=null&&dock.getParent()!=null&&dock.getRootView()==a.getWindow().getDecorView())refreshDock();});
        dock.setOnClickListener(v->open());
        dock.setOnTouchListener(new View.OnTouchListener(){
            float sx,sy,x,y;boolean moved;
            public boolean onTouch(View v,MotionEvent e){
                if(e.getAction()==0){sx=e.getRawX();sy=e.getRawY();x=v.getX();y=v.getY();moved=false;}
                if(e.getAction()==2){
                    float dx=e.getRawX()-sx,dy=e.getRawY()-sy;
                    if(Math.abs(dx)+Math.abs(dy)>dp(6))moved=true;
                    if(moved){View parent=(View)v.getParent();
                        v.setX(Math.max(0,Math.min(x+dx,parent.getWidth()-v.getWidth())));
                        v.setY(Math.max(0,Math.min(y+dy,parent.getHeight()-v.getHeight())));}
                }
                if(e.getAction()==1&&!moved)v.performClick();
                return true;
            }
        });
        main.removeCallbacks(tick);main.postDelayed(tick,350);
    }
    private void detach(){
        main.removeCallbacks(tick);unpick();
        stopProgress();
        if(cameraPanel!=null){cameraPanel.dismiss();dropCameraPanel();}
        if(panel!=null)panel.dismiss();
        if(diagnostics!=null){diagnostics.dismiss();diagnostics=null;}
        if(dock!=null&&dock.getParent() instanceof ViewGroup)((ViewGroup)dock.getParent()).removeView(dock);
        activity=null;dock=null;panel=null;title=state=time=null;position=null;
    }
    public void onActivityResumed(Activity a){
        String cls=a.getClass().getName();
        if(a.getClass()==launcher||cls.startsWith("com.discord.")||a.getClass().getSimpleName().equals("MainActivity")){
            main.post(()->{if(!dead&&!destroyed(a))attach(a);});
        }
    }
    public void onActivityDestroyed(Activity a){if(activity==a)detach();}
    public void onActivityPaused(Activity a){}
    public void onActivityStarted(Activity a){}
    public void onActivityStopped(Activity a){}
    public void onActivityCreated(Activity a,Bundle b){}
    public void onActivitySaveInstanceState(Activity a,Bundle b){}
    private void unpick(){if(resultHook!=null){resultHook.unhook();resultHook=null;}}
    private void pick(){pick(false);}
    private void pick(boolean video){
        if((video?videoBusy:busy)||resultHook!=null||dead)return;
        try{
            Method method=null;
            for(Class<?> k=activity.getClass();k!=null;k=k.getSuperclass()){
                try{method=k.getDeclaredMethod("onActivityResult",int.class,int.class,Intent.class);break;}
                catch(NoSuchMethodException ignored){}
            }
            resultHook=XposedBridge.hookMethod(method,new XC_MethodHook(){
                protected void afterHookedMethod(MethodHookParam p){
                    if(p.thisObject!=activity||(int)p.args[0]!=PICK)return;
                    unpick();
                    Intent data=(Intent)p.args[2];
                    if(!dead&&(int)p.args[1]==Activity.RESULT_OK&&data!=null&&data.getData()!=null)
                        {if(video)loadVideo(data.getData());else load("",data.getData());}
                }
            });
            activity.startActivityForResult(new Intent("android.intent.action.OPEN_DOCUMENT")
                .addCategory(Intent.CATEGORY_OPENABLE).setType(video?"video/mp4":"audio/*"),PICK);
        }catch(Throwable e){unpick();message("Pemilih file gagal • "+e.getClass().getSimpleName());}
    }
    private static String name(String key){return "song."+key;}
    private List<String> tracks(){
        List<String> keys=new ArrayList<>();
        for(String s:prefs.stringPropertyNames())if(s.matches("song\\.[0-9a-f]{16}"))keys.add(s.substring(5));
        Collections.sort(keys,(a,b)->prefs.getProperty(name(a),"").compareToIgnoreCase(prefs.getProperty(name(b),"")));
        return keys;
    }
    private void queueStatus(boolean cancel){
        if(queuedKey.isEmpty())return;
        String state=send(cancel?"C":"Y");
        if("changed".equals(state)){
            loaded=queuedKey;autoFailed=false;
            prefs.setProperty("last",loaded);persist();
        }
        if(!"queued".equals(state))queuedKey="";
    }
    private void load(String key,Uri uri){load(key,uri,false);}
    private void load(String key,Uri uri,boolean automatic){
        if(dead||busy||!ready)return;
        queueStatus(true);
        final String previous=loaded;
        preparingNext=automatic;
        synchronized(playback){cancelled=false;busy=true;}
        final ContentResolver resolver=uri==null?null:app.getContentResolver();
        submit(()->{
            String chosen=key;
            boolean accepted=false;
            try{
                String label="Track.mp3";
                if(uri!=null){
                    if(!"content".equals(uri.getScheme()))throw new IOException("Pilih MP3 lewat penyimpanan HP");
                    try(Cursor c=resolver.query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)){
                        if(c!=null&&c.moveToFirst()&&!c.isNull(0))label=c.getString(0);
                    }
                    if(!label.toLowerCase(Locale.ROOT).endsWith(".mp3"))throw new IOException("Pilih MP3");
                }
                if(dead)return;
                String begin;
                do{
                    if(dead||cancelled)return;
                    begin=send(automatic?"BA":"B");
                    if(begin.equals("fade"))Thread.sleep(12);
                }while(begin.equals("fade"));
                check(begin);
                if(uri==null)check(send("R"+key));
                else try(InputStream in=resolver.openInputStream(uri)){
                    if(in==null)throw new IOException("File tidak terbaca");
                    byte[] b=new byte[16384];char[] hex="0123456789abcdef".toCharArray();
                    char[] cmd=new char[32769];cmd[0]='D';int n,total=0;
                    while(!dead&&!cancelled&&(n=in.read(b))!=-1){
                        total+=n;if(total>16777216)throw new IOException("Maksimal 16 MiB");
                        for(int i=0;i<n;i++){int x=b[i]&255;cmd[1+i*2]=hex[x>>4];cmd[2+i*2]=hex[x&15];}
                        check(send(new String(cmd,0,1+n*2)));
                    }
                }
                String status;
                do{if(dead||cancelled)return;status=send("F");}while("more".equals(status));
                check(status);
                if(uri!=null){
                    chosen=send("K");
                    if(!chosen.matches("[a-f0-9]{16}"))throw new IOException(chosen);
                    prefs.setProperty(name(chosen),label);
                }
                synchronized(playback){
                    if(dead||cancelled)return;
                    if(automatic){
                        if(!flag("auto")||flag("loop"))return;
                        accepted="queued".equals(send("U"));
                    }else{
                        String result=send("N");
                        if(!result.equals("Siap")&&!result.equals("BGM berjalan"))throw new IOException(result);
                        accepted=true;
                    }
                }
                if(accepted&&!automatic){prefs.setProperty("last",chosen);save();}
            }catch(Exception e){
                message("Gagal • "+e.getMessage());
            }finally{
                final String done=chosen;final boolean ok=accepted;
                main.post(()->{
                    if(dead)return;
                    busy=preparingNext=false;
                    if(automatic){
                        if(ok){queuedKey=done;queueStatus(!flag("auto")||flag("loop"));}
                        else autoFailed=!cancelled;
                    }else{
                        loaded=ok?done:previous;autoFailed=false;
                    }
                    if(activity!=null){main.removeCallbacks(tick);main.post(tick);}
                });
            }
        });
    }
    private static void check(String result)throws IOException{if(!result.equals("ok"))throw new IOException(result);}
    private void skip(int delta){
        List<String> keys=tracks();if(keys.isEmpty()){pick();return;}
        queueStatus(false);
        int i=keys.indexOf(loaded);
        load(keys.get(i<0?0:(i+keys.size()+delta)%keys.size()),null);
    }
    private void library(){
        List<String> keys=tracks();if(keys.isEmpty()){pick();return;}
        String[] titles=new String[keys.size()];
        for(int i=0;i<titles.length;i++)titles[i]=prefs.getProperty(name(keys.get(i)));
        new AlertDialog.Builder(activity).setTitle("Lagu di HP").setItems(titles,(d,i)->{
            if(dead||busy||activity==null)return;
            String key=keys.get(i);
            new AlertDialog.Builder(activity).setTitle(titles[i]).setPositiveButton("Pilih",(a,b)->load(key,null))
             .setNegativeButton("Hapus salinan",(a,b)->{
                if(dead||busy)return;
                queueStatus(true);
                String r=send("X"+key);if(!"ok".equals(r)){message(r);return;}
                if(key.equals(loaded)){unlink();send("Z");loaded="";}
                prefs.remove(name(key));persist();
             }).show();
        }).show();
    }
    private static String clock(int ms){return String.format(Locale.ROOT,"%d:%02d",ms/60000,(ms/1000)%60);}
    private void scheduleNext(int at,int duration,boolean playing){
        if(!playing||busy||autoFailed||!queuedKey.isEmpty()||!flag("auto")||flag("loop")||
            duration<=0||duration-at>10000||at<Math.min(300,duration/5))return;
        List<String> keys=tracks();int i=keys.indexOf(loaded);
        if(i>=0&&i+1<keys.size())load(keys.get(i+1),null,true);
        else autoFailed=true;
    }
    private static void updateText(TextView v,String value){
        if(!value.contentEquals(v.getText()))v.setText(value);
    }
    private void drawTime(int at){
        position.setProgress(at);
        if(lastSecond!=at/1000){
            lastSecond=at/1000;
            time.setText(clock(at)+"  /  "+clock(syncDuration));
        }
    }
    private final Runnable progress=new Runnable(){
        public void run(){
            if(!animateProgress||dragging||dead||position==null||panel==null||!panel.isShowing())return;
            long delta=android.os.SystemClock.uptimeMillis()-syncTime;
            drawTime(Math.min(syncDuration,syncPosition+(int)Math.min(350,delta)));
            if(delta<350)position.postOnAnimation(this);
        }
    };
    private void stopProgress(){
        animateProgress=false;
        if(position!=null)position.removeCallbacks(progress);
    }
    private final Runnable tick=new Runnable(){
        public void run(){
            if(dead||destroyed(activity))return;
            if(dock==null||dock.getParent()==null||dock.getRootView()!=activity.getWindow().getDecorView()){attach(activity);return;}
            refreshDock();
            boolean visible=panel!=null&&panel.isShowing();
            boolean auto=flag("auto")&&!flag("loop");
            if(ready){
                queueStatus(false);
                String t=send("T");
                if("disconnected".equals(t))message("Output HP terputus");
                if(visible||auto){
                    String[] q=send("Q").split(",");
                    if(q.length!=3||q[0].length()!=6||q[1].length()!=6){
                        if(visible)updateText(state,"Status mixer tidak tersedia");
                        main.postDelayed(this,1000);return;
                    }
                    int at=Integer.parseInt(q[0]),duration=Integer.parseInt(q[1]);
                    boolean playing=q[2].equals("3");
                    scheduleNext(at,duration,playing);
                    if(visible){
                        position.setEnabled(duration>0&&(!busy||preparingNext));
                        if(!loaded.equals(shownKey)){
                            shownKey=loaded;
                            title.animate().cancel();title.setAlpha(.3f);
                            title.setText(prefs.getProperty(name(loaded),"Pilih lagu dari HP").replaceFirst("(?i)\\.mp3$",""));
                            title.animate().alpha(1).setDuration(220).start();
                            lastSecond=-1;
                        }
                        if(!dragging){
                            stopProgress();
                            if(duration!=syncDuration)lastSecond=-1;
                            syncDuration=duration;
                            if(position.getMax()!=Math.max(1,duration))position.setMax(Math.max(1,duration));
                            int previous=position.getProgress();
                            if(playing&&previous>at&&previous-at<50)at=previous;
                            syncPosition=at;syncTime=android.os.SystemClock.uptimeMillis();
                            drawTime(at);
                            if(playing){animateProgress=true;position.postOnAnimation(progress);}
                        }
                        updateText(transport,playing?"Jeda":"Putar");
                        updateText(state,busy?(preparingNext?"Menyiapkan lagu berikutnya…":"Menyiapkan MP3…"):
                            !queuedKey.isEmpty()?"Berikutnya  ·  "+prefs.getProperty(name(queuedKey),""):routeStatus());
                    }
                }
            }
            main.postDelayed(this,visible?240:auto?600:1200);
        }
    };
    private static final int INK=0xfff6f5ff, SOFT=0xffb7b8cb, ACCENT=0xffafa6ff;
    private android.graphics.drawable.GradientDrawable shape(int color,int radius){
        android.graphics.drawable.GradientDrawable bg=new android.graphics.drawable.GradientDrawable();
        bg.setColor(color);bg.setCornerRadius(dp(radius));return bg;
    }
    private TextView text(LinearLayout parent,String value){
        TextView v=new TextView(activity);v.setText(value);v.setTextColor(INK);
        v.setTextSize(14);v.setPadding(0,dp(3),0,dp(3));parent.addView(v);return v;
    }
    private LinearLayout row(LinearLayout parent){
        LinearLayout r=new LinearLayout(activity);r.setGravity(Gravity.CENTER_VERTICAL);
        parent.addView(r,new LinearLayout.LayoutParams(-1,-2));return r;
    }
    private Button button(LinearLayout parent,String label,Runnable fn){
        return button(parent,label,false,fn);
    }
    private Button button(LinearLayout parent,String label,boolean duringLoad,Runnable fn){
        Button b=new Button(activity);b.setText(label);b.setTextSize(13);b.setAllCaps(false);
        b.setTextColor(INK);b.setSingleLine();b.setMinWidth(0);b.setMinimumWidth(0);
        b.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        b.setPadding(0,0,0,0);b.setStateListAnimator(null);
        boolean primary=label.equals("Putar")||label.equals("Aktifkan kamera virtual");
        b.setBackground(new android.graphics.drawable.RippleDrawable(
            android.content.res.ColorStateList.valueOf(0x40ffffff),
            shape(primary?0xff6959df:0xff30313f,14),null));
        b.setOnClickListener(v->{
            if(dead||(!duringLoad&&busy))return;
            v.animate().cancel();v.setScaleX(.94f);v.setScaleY(.94f);
            v.animate().scaleX(1).scaleY(1).setDuration(145).start();
            fn.run();
            if(!dead&&activity!=null){main.removeCallbacks(tick);main.post(tick);}
        });
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,dp(46),primary?1.27f:1);
        lp.setMargins(dp(3),dp(4),dp(3),dp(4));parent.addView(b,lp);return b;
    }
    private void tint(SeekBar bar){
        bar.setProgressTintList(android.content.res.ColorStateList.valueOf(ACCENT));
        bar.setProgressBackgroundTintList(android.content.res.ColorStateList.valueOf(0xff464656));
        bar.setThumbTintList(android.content.res.ColorStateList.valueOf(0xffdedaff));
        bar.setMinimumHeight(dp(34));
    }
    private void slider(LinearLayout root,String key,String label,int limit,int initial){
        int value=number(key,initial,limit);
        LinearLayout r=row(root);
        TextView caption=text(r,label);caption.setTextColor(SOFT);
        caption.setLayoutParams(new LinearLayout.LayoutParams(0,-2,1));
        TextView amount=text(r,value+"%");amount.setTextColor(ACCENT);
        SeekBar bar=new SeekBar(activity);tint(bar);bar.setMax(limit);bar.setProgress(value);root.addView(bar);
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onStartTrackingTouch(SeekBar s){}
            public void onStopTrackingTouch(SeekBar s){persist();}
            public void onProgressChanged(SeekBar s,int n,boolean user){
                if(!user||dead)return;
                amount.setText(n+"%");prefs.setProperty(key,""+n);
                send("vc".equals(key)?"V"+n:"G"+(char)(35+n));
            }
        });
    }
    private void toggle(LinearLayout root,String key,String label,String cmd){
        Switch v=new Switch(activity);v.setText(label);v.setTextColor(INK);v.setTextSize(14);
        v.setMinHeight(dp(42));v.setSwitchPadding(dp(12));v.setChecked(flag(key));
        int[][] states={{android.R.attr.state_checked},{}};
        v.setThumbTintList(new android.content.res.ColorStateList(states,new int[]{ACCENT,SOFT}));
        v.setTrackTintList(new android.content.res.ColorStateList(states,new int[]{0xff514a87,0xff454654}));
        root.addView(v,new LinearLayout.LayoutParams(-1,-2));
        v.setOnCheckedChangeListener((box,on)->{
            if(dead)return;
            String n=on?"1":"0";prefs.setProperty(key,n);persist();
            if(!key.equals("monitor")){
                autoFailed=false;
                if(!flag("auto")||flag("loop")){
                    if(preparingNext)cancelled=true;
                    queueStatus(true);
                }
            }
            if(cmd!=null){
                String r=send(cmd+n);if(!"ok".equals(r))message(r);
            }
        });
    }
    private void halt(String cmd){
        synchronized(playback){
            cancelled=true;
            if(ready)send(cmd);
        }
    }
    private void showMic(){
        if(destroyed(activity)||dead)return;
        String route=send("I"),report=recordReport();
        boolean live="AAudio".equals(route)||"AudioRecord".equals(route);
        String status=send("?");
        String details=live?route+" • "+status:route;
        if(!live&&!status.startsWith("A01"))details+="\n"+status;
        if(!"AAudio".equals(route)||MicPolicy.fresh(System.nanoTime(),excludedAt))details+="\n"+report;
        String advice=live?"Jika kamu baru ganti jalur mic, tekan Putar lagi.":
            "Buka VC, unmute dan pastikan izin mikrofon aktif.";
        if(!live&&(report.contains("REMOTE_SUBMIX")||report.contains("R02")))
            advice="Audio non-mic dilewati. Coba hentikan berbagi layar sebentar lalu cek lagi dengan mic aktif.";
        if(!live&&report.contains("R06"))advice="Pastikan panggilan VC masih aktif. Coba pindahkan output ke speaker HP.";
        if(!live&&report.contains("R05"))advice="Coba lepas headset, gunakan mic HP, lalu cek lagi.";
        if(!live&&report.contains("R07"))advice="Aktifkan akses mikrofon di Android dan tutup aplikasi lain yang memakai mic.";
        try{
            android.media.AudioManager am=(android.media.AudioManager)activity.getSystemService(Context.AUDIO_SERVICE);
            details+="\nMode Android "+am.getMode()+" • Mute sistem "+(am.isMicrophoneMute()?"ya":"tidak");
        }catch(Exception ignored){}
        new AlertDialog.Builder(activity).setTitle("Input Voice BGM").setMessage(details+"\n\n"+advice)
            .setPositiveButton("Tutup",null).show();
    }
    private String fadeLabel(int n){return n==0?"Crossfade mati":"Crossfade  ·  "+n+" dtk";}
    private static final class Sheet extends Dialog {
        private View content;
        private boolean closing;
        Sheet(Activity a,View v){
            super(a,android.R.style.Theme_Material_Dialog_NoActionBar);
            content=v;
        }
        @Override public void cancel(){
            if(closing)return;
            closing=true;
            content.animate().cancel();
            content.animate().translationY(content.getHeight()*.12f).alpha(0)
                .setDuration(135).withEndAction(()->{if(isShowing())super.cancel();}).start();
        }
    }
    // The camera is opt-in and loaded only after the video picker returns.
    private final ExecutorService videoWorker=Executors.newSingleThreadExecutor();
    private volatile boolean camLoaded,videoBusy;
    private volatile CameraRoute cameraRoute;
    private boolean videoReady,armed,follow,ownsSong,attempted;
    private long linkDeadline;
    private String videoLabel="",videoError="";
    private Dialog cameraPanel;
    private TextView videoName,videoState,linkState,frameInfo;
    private String lastSizes;
    private Button layoutButton,portraitButton,restoreFit,guideButton,axisButton;
    private Button desktopButton,rotationButton;
    private TextView desktopInfo;
    private volatile boolean desktop;
    private long guideEnd;
    private int lastScreen=-1;
    private void syncScreen(){
        if(!camLoaded||dead||activity==null||videoBusy)return;
        try{
            int rotation=activity.getWindowManager().getDefaultDisplay().getRotation();
            if(rotation>=0&&rotation<=3&&rotation!=lastScreen&&"ok".equals(engine.camera("O"+rotation)))
            {
                lastScreen=rotation;
                if(cameraRoute!=null)cameraRoute.display(rotation);
            }
        }catch(Throwable ignored){}
    }
    private void testDirection(){
        if(!armed||videoBusy||dead)return;
        boolean start=guideEnd<=System.nanoTime();
        String reply=engine.camera(start?"T1":"T0");
        if(!"ok".equals(reply)){message(reply);return;}
        guideEnd=start?System.nanoTime()+5000000000L:0;
        refreshVideo();
    }
    private Button armButton,linkButton,selectVideo,clearVideo;
    private volatile int stretch;
    private int layoutMode(){
        if(desktop)return 0;
        int value=stretch;
        return value!=0?value:number("camera.layout",0,3);
    }
    private String cameraOption(String key){
        if(key.equals("Q"))return "Q"+number("camera.Q",1,1);
        if(key.equals("A"))return desktop?"A0":"A"+number("camera.A",4,4);
        // A new layout key makes whole-frame fitting the upgrade default too.
        if(key.equals("F"))return "F"+layoutMode();
        boolean on=prefs.getProperty("camera."+key,key.equals("L")?"1":"0").equals("1");
        return key+(on?"1":"0");
    }
    private String cameraLabel(String key){
        String value=cameraOption(key);
        boolean on=value.endsWith("1");
        if(key.equals("M"))return on?"Balik kiri ↔ kanan  ·  Aktif":"Balik kiri ↔ kanan  ·  Mati";
        if(key.equals("I"))return on?"Sumbu  ·  Alternatif":"Sumbu  ·  Auto";
        if(key.equals("Q"))return on?"Detail  ·  Auto":"Detail  ·  Mati";
        if(key.equals("A"))return "Rotasi  ·  "+new String[]{"0°","90°","180°","270°","Auto"}[value.charAt(1)-'0'];
        if(key.equals("F"))return new String[]{"Rasio asli","Fill (potong)","Aman desktop","Aman kotak","Tegak 9:16","Tegak 9:20"}[value.charAt(1)-'0'];
        return "Loop"+(on?"  ·  Aktif":"  ·  Mati");
    }
    private Button option(LinearLayout parent,String key){
        final Button[] self=new Button[1];
        self[0]=button(parent,cameraLabel(key),true,()->{
            if(videoBusy){message("Tunggu video siap");return;}
            if(desktop&&(key.equals("F")||key.equals("A")))return;
            int n=(cameraOption(key).charAt(1)-'0'+1)%(key.equals("A")?5:2);
            if(key.equals("F")){
                int mode=layoutMode();
                n=new int[]{2,0,3,1,0,0}[mode];stretch=0;
                prefs.setProperty("camera.layout",Integer.toString(n));
                lastSizes=null;
            }else prefs.setProperty("camera."+key,Integer.toString(n));
            if(camLoaded)engine.camera(cameraOption(key));
            persist();self[0].setText(cameraLabel(key));refreshVideo();
        });
        return self[0];
    }
    private void toggleDesktop(){
        if(dead||videoBusy||!videoReady)return;
        if(armed){message("Matikan kamera Discord dan nonaktifkan kamera virtual dulu.");return;}
        if(!desktop&&!cameraRoute.desktopAvailable()){message("Mode desktop perlu dukungan orientasi Camera2.");return;}
        // Transient overrides. Keep the user's normal layout, rotation and mirror settings.
        desktop=!desktop;
        stretch=0;
        engine.camera(cameraOption("A"));
        engine.camera(cameraOption("F"));
        lastSizes=null;refreshVideo();
    }
    private void showDesktop(){
        updateText(desktopButton,desktop?"Mode desktop  ·  Aktif":"Mode desktop  ·  Mati");
        boolean available=videoReady&&!videoBusy&&!armed;
        desktopButton.setEnabled(available);
        desktopButton.setAlpha(available?1f:.6f);
        String note;
        if(desktop){
            note=!armed?"Rasio asli dan rotasi 0°. Aktifkan kamera virtual saat HP tegak.":
                cameraRoute.desktopRead()?"Orientasi Camera2 dibaca. Cek ukuran gambar di layar teman.":
                "Orientasi belum dibaca. Jika gambar tetap kecil, coba buka kamera dalam posisi mendatar.";
        }else note="Untuk video kecil di tengah layar teman. Pilih MP4 lalu aktifkan mode ini sebelum kamera virtual.";
        updateText(desktopInfo,note);
        rotationButton.setEnabled(!desktop);layoutButton.setEnabled(!desktop);
        updateText(rotationButton,cameraLabel("A"));updateText(layoutButton,cameraLabel("F"));
        portraitButton.setVisibility(desktop?View.GONE:View.VISIBLE);
        stretchInfo.setVisibility(desktop?View.GONE:View.VISIBLE);
    }
    private TextView stretchInfo;
    private void restoreOriginal(){setLayoutMode(0);}
    private void fixStretch(){
        int mode=layoutMode();
        setLayoutMode(mode==4?5:mode==5?number("camera.layout",0,3):4);
    }
    private void setLayoutMode(int mode){
        if(videoBusy||dead||desktop)return;
        stretch=mode>=4?mode:0;
        if(stretch==0)prefs.setProperty("camera.layout",Integer.toString(mode));
        if(camLoaded)engine.camera("F"+mode);
        if(layoutButton!=null)layoutButton.setText(cameraLabel("F"));
        lastSizes=null;persist();refreshVideo();
    }
    private boolean canReplace(){
        if(videoBusy||dead||!ready)return false;
        if(armed||(camLoaded&&"active".equals(engine.camera("G")))){
            message("Matikan kamera Discord lalu nonaktifkan kamera virtual.");return false;
        }
        return true;
    }
    private synchronized void loadVideo(Uri uri){
        if(!canReplace())return;
        videoBusy=true;videoError="";
        videoWorker.execute(()->{
            boolean reset=false;
            String label="Video.mp4",failure="";
            try{
                if(uri==null){
                    check(engine.camera("X"));reset=true;label="";
                }else{
                    if(!"content".equals(uri.getScheme()))throw new IOException("Pilih MP4 dari penyimpanan HP");
                    ContentResolver resolver=app.getContentResolver();
                    try(Cursor c=resolver.query(uri,new String[]{OpenableColumns.DISPLAY_NAME,OpenableColumns.SIZE},null,null,null)){
                        if(c!=null&&c.moveToFirst()){
                            if(!c.isNull(0))label=c.getString(0);
                            if(!c.isNull(1)&&c.getLong(1)>16777216)throw new IOException("MP4 maksimal 16 MiB");
                        }
                    }
                    if(!camLoaded){
                        int rc=engine.cameraBoot(new File(moduleDir,"libvcam-val.so").getAbsolutePath());
                        if(rc!=0)throw new IOException("K"+rc+" • Modul kamera tidak cocok. Jangan nyalakan kamera.");
                        cameraRoute=new CameraRoute(app,engine);
                        cameraRoute.install();
                        camLoaded=true;
                    }
                    try(InputStream in=resolver.openInputStream(uri)){
                        if(in==null)throw new IOException("Video tidak terbaca");
                        if(dead)return;
                        if("active".equals(engine.camera("G")))throw new IOException("Matikan kamera Discord dulu");
                        check(engine.camera("B"));reset=true;
                        for(String key:new String[]{"A","L","M","I","F","Q"})check(engine.camera(cameraOption(key)));
                        byte[] block=new byte[65536];int n,total=0;
                        while(!dead&&(n=in.read(block))!=-1){
                            if(n==0)throw new IOException("Gagal membaca video");
                            if((total+=n)>16777216)throw new IOException("MP4 maksimal 16 MiB");
                            if(engine.appendVideo(block,n)!=0)throw new IOException("Gagal menyalin MP4");
                        }
                    }
                    if(dead)return;
                    check(engine.camera("P"));
                    for(int i=0;!dead;i++){
                        String s=engine.camera("R");
                        if(s.equals("ready"))break;
                        if(!s.equals("loading"))throw new IOException(s);
                        if(i>=330)throw new IOException("Video terlalu lama dimuat. Coba H.264 720p.");
                        Thread.sleep(30);
                    }
                }
            }catch(Throwable e){
                failure=e instanceof IOException&&e.getMessage()!=null?e.getMessage():"Gagal membuka video • "+e.getClass().getSimpleName();
                if(reset){engine.camera("X");label="";}
            }finally{
                final boolean changed=reset;
                final String error=failure,file=label;
                main.post(()->{
                    if(dead)return;
                    videoBusy=false;videoError=error;
                    if(changed){videoLabel=file;videoReady=!file.isEmpty();if(!videoReady)desktop=false;lastSizes=null;}
                    if(!error.isEmpty())message(error);
                    refreshVideo();
                });
            }
        });
        refreshVideo();
    }
    private void armCamera(){
        if(!videoReady||videoBusy||dead)return;
        if(!armed){lastScreen=-1;syncScreen();}
        String reply=cameraRoute.arm(!armed,desktop);
        if(!"ok".equals(reply)){message(reply);return;}
        armed=!armed;videoError="";warnedCamera=false;
        if(!armed){guideEnd=0;unlink();if(stretch!=0)setLayoutMode(number("camera.layout",0,3));}
        refreshVideo();
    }
    private void unlink(){
        follow=false;attempted=false;linkDeadline=0;
        if(ownsSong){ownsSong=false;halt("H");}
    }
    private void toggleLink(){
        if(follow)unlink();
        else if(!armed||loaded.isEmpty()||busy){
            message("Pilih MP3 dan aktifkan kamera virtual dulu.");return;
        }else{follow=true;attempted=false;linkDeadline=0;}
        refreshVideo();
    }
    // Follow only full replacement frames. A manually started song stays manual.
    private void syncSong(String video){
        if(!follow||dead)return;
        if(!"video".equals(video)){
            if(ownsSong){ownsSong=false;halt("H");}
            if("idle".equals(video)){attempted=false;linkDeadline=0;}
            if("error".equals(video)||"off".equals(video))unlink();
            return;
        }
        if(attempted){
            if(ownsSong&&!busy&&send("Q").endsWith(",1"))ownsSong=false;
            return;
        }
        long now=System.nanoTime();
        if(linkDeadline==0)linkDeadline=now+3000000000L;
        if(now>linkDeadline){attempted=true;message("BGM belum mulai. Cek jalur mic lalu tekan Putar.");return;}
        if(busy||loaded.isEmpty())return;
        String q=send("Q");
        if(q.endsWith(",3")){attempted=true;return;}
        if(q.endsWith(",1")){
            String reply=send("P");
            // VC can succeed even when the optional phone monitor fails.
            if("BGM berjalan".equals(reply)||send("Q").endsWith(",3")){
                autoFailed=false;attempted=ownsSong=true;
                if(!"BGM berjalan".equals(reply))message(reply);
            }
        }
    }
    private int[] parseSizes(String raw){
        String[] parts=raw.split(",");
        if(parts.length!=6)return null;
        int[] size=new int[6];
        for(int i=0;i<6;i++){
            if(parts[i].length()!=4)return null;
            for(int j=0;j<4;j++){
                int v=parts[i].charAt(j)-'0';
                if(v<0||v>9)return null;
                size[i]=size[i]*10+v;
            }
        }
        if(size[0]==0||size[1]==0)return null;
        return size;
    }
    private String sizeHint(String raw,int mode){
        int[] d=parseSizes(raw);
        if(d==null||d[2]==0||d[3]==0||d[4]==0||d[5]==0)return "";
        if(mode>=4){
            if(d[2]<=d[3])return "Koreksi dilewati pada bingkai tegak. Untuk klip mendatar yang lonjong, coba Rotasi 0°.";
            if(d[0]>d[1]&&d[5]*2<d[3])return "Koreksi untuk gambar memanjang. Jika video kecil dengan tepi hitam di semua sisi, coba Mode desktop.";
            return mode==4?"Untuk gambar yang memanjang ke bawah di VC. Ketuk lagi jika sisi kiri dan kanan terpotong.":"Tepi kiri dan kanan diamankan untuk layar panjang. Ketuk lagi untuk mematikan koreksi.";
        }
        if(mode==2||mode==3){
            double gain=Math.min((double)d[2]/d[4],(double)d[3]/d[5]);
            if(gain>1.05){
                int w=(int)Math.round(gain*d[4]),h=(int)Math.round(gain*d[5]);
                return "Rasio asli bisa memperbesar isi ke sekitar "+w+"×"+h+" tanpa memotong MP4.";
            }
        }
        if(mode==1)return "Fill memotong tepi. Pilih Rasio asli untuk gambar utuh.";
        if(d[4]*d[5]>d[0]*d[1]*1.2)return "Gambar diperbesar. Coba MP4 asli beresolusi lebih tinggi.";
        if(d[4]*d[5]<d[0]*d[1]*0.5){
            if((d[0]>d[1]&&d[2]<d[3])||(d[0]<d[1]&&d[2]>d[3]))
                return "Orientasi berbeda. Coba samakan arah layar dengan MP4 dan cek apakah Isi membesar.";
            return "Gambar diperkecil agar muat. Ukuran Isi menunjukkan detail lokal sebelum dikirim.";
        }
        return "";
    }
    private String frameDescription(String raw){
        int[] size=parseSizes(raw);
        if(size==null)return "";
        String label="MP4 "+size[0]+"×"+size[1];
        if(size[2]>0)label+="  ·  Kamera "+size[2]+"×"+size[3]+"  ·  Isi "+size[4]+"×"+size[5];
        return label;
    }
    private void showSizes(){
        String sizes=videoReady&&!videoBusy?engine.camera("Z"):"";
        if(sizes.equals(lastSizes))return;
        lastSizes=sizes;
        String hint=new String[]{
            "Seluruh gambar terlihat. Sisa ruang diberi tepi hitam.",
            "Memenuhi kamera dengan memotong sebagian tepi.",
            "Menjaga gambar utuh di tengah kotak desktop 16:9.",
            "Menjaga gambar utuh di tengah kotak 1:1.",
            "Koreksi untuk video mendatar yang diregangkan tegak. Periksa dari sisi teman.",
            "Koreksi layar panjang dengan ruang ekstra di kedua sisi."
        }[layoutMode()];
        int mode=layoutMode();
        updateText(portraitButton,mode==4?"Koreksi lonjong  ·  9:16":mode==5?"Koreksi lonjong  ·  9:20":"Koreksi lonjong  ·  Mati");
        String advice=sizeHint(sizes,mode);
        if(!advice.isEmpty())hint=advice;
        restoreFit.setVisibility(mode!=0?View.VISIBLE:View.GONE);
        String dims=frameDescription(sizes);
        updateText(frameInfo,dims.isEmpty()?hint:hint+"\n"+dims);
    }
    private void refreshVideo(){
        main.removeCallbacks(videoTick);
        if(!dead&&(armed||cameraPanel!=null))main.post(videoTick);
    }
    private boolean warnedCamera;
    private final Runnable videoTick=new Runnable(){
        public void run(){
            if(dead||!ready)return;
            if(armed)syncScreen();
            String error=armed?cameraRoute.error():"";
            String s=!error.isEmpty()?"error":armed?engine.camera("V"):"off";
            boolean warn=armed&&("error".equals(s)||(!"video".equals(s)&&cameraRoute.noOutput()));
            if(warn&&!warnedCamera)message("MP4 belum terverifikasi. Jika on cam, matikan kamera Discord sekarang.");
            warnedCamera=warn;
            syncSong(s);
            if(!s.equals("video")&&guideEnd!=0){
                guideEnd=0;
                if(armed)engine.camera("T0");
            }
            if(cameraPanel!=null){
                showDesktop();
                showSizes();
                axisButton.setVisibility(flag("camera.M")?View.VISIBLE:View.GONE);
                guideButton.setEnabled(s.equals("video"));
                guideButton.setAlpha(guideButton.isEnabled()?1f:.5f);
                updateText(guideButton,guideEnd>System.nanoTime()?"Hentikan tes":"Tes arah 5 dtk");
                updateText(videoName,videoLabel.isEmpty()?"Belum ada video":videoLabel);
                String info=videoBusy?"Menyiapkan video…":!videoError.isEmpty()?videoError:
                    !error.isEmpty()?error:!videoReady?"MP4 hingga 16 MiB  ·  H.264 720p disarankan":
                    !armed?"Video siap. Aktifkan sebelum on cam.":
                    warn?cameraRoute.detail():
                    "idle".equals(s)?"Menunggu kamera Discord. Jika sudah on cam, matikan dan cek jalur.":
                    "waiting".equals(s)?"Menunggu frame lengkap…":cameraRoute.detail();
                updateText(videoState,info);
                videoState.setTextColor(s.equals("video")?0xff98eab8:warn||!videoError.isEmpty()?0xffffa391:SOFT);
                armButton.setEnabled(videoReady&&!videoBusy);armButton.setAlpha(armButton.isEnabled()?1f:.5f);
                selectVideo.setEnabled(!armed&&!videoBusy);clearVideo.setEnabled(!armed&&videoReady&&!videoBusy);
                selectVideo.setAlpha(selectVideo.isEnabled()?1f:.5f);clearVideo.setAlpha(clearVideo.isEnabled()?1f:.5f);
                updateText(armButton,armed?"Nonaktifkan kamera virtual":"Aktifkan kamera virtual");
                updateText(linkButton,follow?"BGM otomatis  ·  Aktif":"BGM otomatis  ·  Mati");
                updateText(linkState,!follow?"Mulai MP3 saat video terdeteksi. Lagu manual tetap mandiri.":
                    ownsSong?"BGM mengikuti kamera. Matikan kamera untuk menjeda.":
                    attempted?"Kontrol manual sampai kamera dinyalakan lagi.":"Menunggu video dan mic aktif…");
            }
            if(armed||cameraPanel!=null)main.postDelayed(this,armed?280:650);
        }
    };
    private void openCamera(){
        if(dead||!ready||destroyed(activity)||cameraPanel!=null)return;
        if(Build.VERSION.SDK_INT<30){message("Kamera virtual perlu Android 11 atau lebih baru.");return;}
        ScrollView scroll=new ScrollView(activity);scroll.setBackground(shape(0xff1b1c26,24));
        final Dialog dialog=new Sheet(activity,scroll);cameraPanel=dialog;
        scroll.setClipToOutline(true);scroll.setVerticalScrollBarEnabled(false);
        LinearLayout root=new LinearLayout(activity);root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(18),dp(12),dp(18),dp(18));scroll.addView(root);
        LinearLayout header=row(root);
        TextView brand=text(header,"VIRTUAL CAMERA  /  0.3.7");brand.setTextColor(ACCENT);brand.setTextSize(12);
        brand.setLayoutParams(new LinearLayout.LayoutParams(0,-2,1));
        TextView close=text(header,"Kembali");close.setTextColor(SOFT);close.setGravity(Gravity.CENTER);
        close.setMinHeight(dp(42));close.setMinWidth(dp(62));close.setOnClickListener(v->dialog.cancel());
        videoName=text(root,"");videoName.setTextSize(19);videoName.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        videoName.setMaxLines(2);videoName.setEllipsize(android.text.TextUtils.TruncateAt.END);
        videoState=text(root,"");videoState.setTextSize(13);videoState.setMinLines(2);
        LinearLayout r=row(root);
        selectVideo=button(r,"Pilih MP4",true,()->{if(canReplace())pick(true);});
        clearVideo=button(r,"Lepas video",true,()->loadVideo(null));
        TextView note=text(root,"Kamera asli bisa terlihat. Uji di VC privat dengan lensa tertutup. Matikan kamera Discord sebelum melepas video.");
        note.setTextColor(0xffffbd96);note.setTextSize(13);
        desktopButton=button(row(root),"Mode desktop  ·  Mati",true,this::toggleDesktop);
        desktopInfo=text(root,"");desktopInfo.setTextSize(12);desktopInfo.setTextColor(SOFT);
        armButton=button(row(root),"Aktifkan kamera virtual",true,this::armCamera);
        option(row(root),"M");
        r=row(root);
        guideButton=button(r,"Tes arah 5 dtk",true,this::testDirection);
        axisButton=option(r,"I");
        TextView guide=text(root,"Tes menampilkan titik di VC. Teman harus melihat 1 di kiri dan 2 di kanan. Jika yang terbalik atas dan bawah, ganti sumbu.");
        guide.setTextColor(SOFT);guide.setTextSize(12);
        portraitButton=button(row(root),"Koreksi lonjong  ·  Mati",true,this::fixStretch);
        stretchInfo=text(root,"Koreksi juga mengubah kiriman VC. Biarkan mati jika gambar teman sudah normal.");
        stretchInfo.setTextSize(12);stretchInfo.setTextColor(SOFT);
        r=row(root);layoutButton=option(r,"F");rotationButton=option(r,"A");
        r=row(root);option(r,"L");option(r,"Q");
        r=row(root);
        restoreFit=button(r,"Pakai rasio asli",true,this::restoreOriginal);
        frameInfo=text(root,"");frameInfo.setTextColor(ACCENT);frameInfo.setTextSize(12);lastSizes=null;
        linkButton=button(row(root),"BGM otomatis  ·  Mati",true,this::toggleLink);
        linkState=text(root,"");linkState.setTextSize(13);linkState.setTextColor(SOFT);
        button(row(root),"Cek jalur kamera",true,()->message(videoBusy?"Tunggu video siap":camLoaded?cameraRoute.detail():"Pilih MP4 dulu"));
        dialog.setOnDismissListener(d->{if(cameraPanel==dialog){dropCameraPanel();refreshVideo();}});
        showSheet(dialog,scroll);
        refreshVideo();
    }
    private void dropCameraPanel(){
        cameraPanel=null;videoName=videoState=linkState=frameInfo=null;lastSizes=null;
        desktopButton=rotationButton=null;desktopInfo=stretchInfo=null;
        guideButton=axisButton=layoutButton=portraitButton=restoreFit=armButton=linkButton=selectVideo=clearVideo=null;
    }
    private void showSheet(Dialog dialog,ScrollView scroll){
        dialog.setContentView(scroll);dialog.setCanceledOnTouchOutside(true);
        Window window=dialog.getWindow();
        window.setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(0));
        window.setGravity(Gravity.BOTTOM);window.setDimAmount(.48f);window.setWindowAnimations(0);
        dialog.show();
        android.util.DisplayMetrics dm=activity.getResources().getDisplayMetrics();
        window.setLayout(Math.min(dm.widthPixels-dp(16),dp(440)),ViewGroup.LayoutParams.WRAP_CONTENT);
        scroll.setTranslationY(dp(36));scroll.setAlpha(0);
        scroll.animate().translationY(0).alpha(1).setDuration(205)
            .setInterpolator(new android.view.animation.DecelerateInterpolator()).start();
    }
    private void open(){
        if(dead||destroyed(activity))return;
        if(!ready){
            if(diagnostics!=null&&diagnostics.isShowing())return;
            AlertDialog.Builder dialog=new AlertDialog.Builder(activity).setTitle("Voice BGM • 0.3.7")
                .setMessage(starting?"Menyiapkan mixer…":failure)
                .setNegativeButton("Tutup",null);
            if(!starting)dialog.setPositiveButton("Coba lagi",(d,i)->startMixer());
            diagnostics=dialog.show();return;
        }
        if(panel!=null&&panel.isShowing())return;
        ScrollView scroll=new ScrollView(activity);scroll.setBackground(shape(0xff1b1c26,24));
        final Dialog dialog=new Sheet(activity,scroll);
        panel=dialog;
        scroll.setClipToOutline(true);scroll.setVerticalScrollBarEnabled(false);
        LinearLayout root=new LinearLayout(activity);root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(18),dp(12),dp(18),dp(18));scroll.addView(root);
        LinearLayout header=row(root);
        TextView brand=text(header,"VOICE BGM  /  0.3.7");brand.setTextSize(12);brand.setLetterSpacing(.09f);
        brand.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);brand.setTextColor(ACCENT);
        brand.setLayoutParams(new LinearLayout.LayoutParams(0,-2,1));
        TextView close=text(header,"Tutup");close.setTextColor(SOFT);close.setGravity(Gravity.CENTER);
        close.setMinHeight(dp(42));close.setMinWidth(dp(54));
        close.setOnClickListener(v->dialog.cancel());
        title=text(root,"");title.setTextSize(20);title.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        title.setLines(2);title.setEllipsize(android.text.TextUtils.TruncateAt.END);shownKey=null;
        state=text(root,"Cek input…");state.setTextColor(SOFT);state.setTextSize(13);
        state.setLines(2);state.setEllipsize(android.text.TextUtils.TruncateAt.END);
        time=text(root,"0:00  /  0:00");time.setGravity(Gravity.END);time.setTextSize(12);time.setTextColor(ACCENT);
        position=new SeekBar(activity);tint(position);root.addView(position);dragging=false;lastSecond=-1;
        position.setContentDescription("Posisi lagu");
        position.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onStartTrackingTouch(SeekBar s){dragging=true;stopProgress();}
            public void onProgressChanged(SeekBar s,int n,boolean user){
                if(user){time.setText(clock(n)+"  /  "+clock(s.getMax()));lastSecond=-1;}
            }
            public void onStopTrackingTouch(SeekBar s){
                dragging=false;
                if(!dead&&(!busy||preparingNext)){
                    send("J"+s.getProgress());autoFailed=false;main.removeCallbacks(tick);main.post(tick);
                }
            }
        });
        LinearLayout r=row(root);button(r,"Prev",()->skip(-1));
        transport=button(r,"Putar",true,()->{
            if("Jeda".contentEquals(transport.getText())){
                ownsSong=false;if(follow)attempted=true;halt("H");return;
            }
            if(busy)return;
            ownsSong=false;if(follow)attempted=true;
            if(loaded.isEmpty()){library();return;}
            autoFailed=false;String reply=send("P");if("waiting".equals(reply))message(routeStatus());
        });
        button(r,"Next",()->skip(1));button(r,"Stop",true,()->{follow=ownsSong=false;halt("S");});
        r=row(root);button(r,"+ MP3",this::pick);button(r,"Daftar lagu",this::library);button(r,"Kamera",true,this::openCamera);
        r=row(root);final Button[] fade=new Button[1];
        fade[0]=button(r,fadeLabel(number("fade",2,3)),true,()->{
            int n=(number("fade",2,3)+1)%4;
            send("W"+n);prefs.setProperty("fade",Integer.toString(n));persist();
            fade[0].setText(fadeLabel(n));
        });
        button(r,"Cek jalur mic",true,this::showMic);
        slider(root,"vc","Volume ke VC",100,15);
        toggle(root,"monitor","Dengar di HP","M");
        slider(root,"hp","Volume HP",80,25);
        toggle(root,"auto","Lanjut otomatis",null);
        toggle(root,"loop","Ulangi lagu ini","L");
        TextView note=text(root,"Ulangi lagu ini mendapat prioritas. Tutup panel untuk tetap memutar BGM.");
        note.setTextColor(SOFT);note.setTextSize(12);
        dialog.setOnDismissListener(d->{if(panel==dialog){stopProgress();dragging=false;panel=null;}});
        showSheet(dialog,scroll);
        main.removeCallbacks(tick);main.post(tick);
        String last=prefs.getProperty("last","");
        if(loaded.isEmpty()&&!busy&&tracks().contains(last))load(last,null);
    }
}
