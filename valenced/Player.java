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
    private static synchronized native int boot(String hooks,String audio,String directory);
    private static synchronized native String send(String s);
    private static synchronized native void finishAudio();
    private final Handler main=new Handler(Looper.getMainLooper());
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private final Properties prefs=new Properties();
    private volatile boolean dead,ready,busy;
    private File store;
    private Activity activity;
    private Application app;
    private Class<?> launcher;
    private Button dock;
    private AlertDialog panel;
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
            File dir=ctx.getPluginDir();
            v.store=ctx.getStorageDir();
            ctx.withAppActivity(a->{v.main.post(()->v.attach(a));return Unit.INSTANCE;});
            v.worker.execute(()->v.init(dir));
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
    private void init(File dir){
        try {
            File settings=new File(store,"player.properties");
            if(settings.isFile())try(InputStream in=new FileInputStream(settings)){prefs.load(in);}
            if(dead)return;
            File so=new File(dir,"libvbgm.so");
            so.setReadOnly();
            System.load(so.getAbsolutePath());
            int rc=boot(new File(dir,"libshadowhook.so").getPath(),new File(dir,"libbgm-v06.so").getPath(),store.getPath());
            if(rc!=0){message("Mixer gagal • kode "+rc);return;}
            send("V"+number("vc",15,100));send("G"+(char)(35+number("hp",25,80)));
            send(flag("loop")?"L1":"L0");send(flag("monitor")?"M1":"M0");
            ready=true;
        }catch(Throwable e){message("Gagal memuat mixer ARM64 • "+e.getClass().getSimpleName());}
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
    private void persist(){if(!dead)worker.execute(this::save);}
    private void stop(){
        dead=true;
        main.post(()->{detach();if(app!=null)app.unregisterActivityLifecycleCallbacks(this);});
        worker.execute(()->{if(ready){ready=false;finishAudio();}});
        worker.shutdown();
    }
    private void message(String s){
        main.post(()->{if(!dead&&activity!=null)Toast.makeText(activity,s,Toast.LENGTH_LONG).show();});
    }
    private int dp(int n){return Math.round(n*activity.getResources().getDisplayMetrics().density);}
    private void attach(Activity a){
        if(dead||a.isFinishing()||activity==a)return;
        detach();activity=a;
        if(app==null){app=a.getApplication();launcher=a.getClass();app.registerActivityLifecycleCallbacks(this);}
        dock=new Button(a);dock.setText("♫ BGM");dock.setTextColor(0xffffffff);
        dock.setTextSize(12);dock.setPadding(0,0,0,0);
        android.graphics.drawable.GradientDrawable shape=new android.graphics.drawable.GradientDrawable();
        shape.setCornerRadius(dp(20));shape.setColor(0xea5865f2);dock.setBackgroundDrawable(shape);
        FrameLayout.LayoutParams params=new FrameLayout.LayoutParams(dp(78),dp(40),Gravity.TOP|Gravity.LEFT);
        params.topMargin=dp(102);params.leftMargin=Math.max(0,a.getResources().getDisplayMetrics().widthPixels-dp(90));
        a.addContentView(dock,params);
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
        main.removeCallbacks(tick);main.post(tick);
    }
    private void detach(){
        main.removeCallbacks(tick);unpick();
        if(panel!=null)panel.dismiss();
        if(dock!=null&&dock.getParent() instanceof ViewGroup)((ViewGroup)dock.getParent()).removeView(dock);
        activity=null;dock=null;panel=null;title=state=time=null;position=null;
    }
    public void onActivityResumed(Activity a){if(a.getClass()==launcher)attach(a);}
    public void onActivityDestroyed(Activity a){if(activity==a)detach();}
    public void onActivityPaused(Activity a){}
    public void onActivityStarted(Activity a){}
    public void onActivityStopped(Activity a){}
    public void onActivityCreated(Activity a,Bundle b){}
    public void onActivitySaveInstanceState(Activity a,Bundle b){}
    private void unpick(){if(resultHook!=null){resultHook.unhook();resultHook=null;}}
    private void pick(){
        if(busy||resultHook!=null||dead)return;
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
                        load("",data.getData());
                }
            });
            activity.startActivityForResult(new Intent("android.intent.action.OPEN_DOCUMENT")
                .addCategory(Intent.CATEGORY_OPENABLE).setType("audio/*"),PICK);
        }catch(Throwable e){unpick();message("Pemilih file gagal • "+e.getClass().getSimpleName());}
    }
    private static String name(String key){return "song."+key;}
    private List<String> tracks(){
        List<String> keys=new ArrayList<>();
        for(String s:prefs.stringPropertyNames())if(s.matches("song\\.[0-9a-f]{16}"))keys.add(s.substring(5));
        Collections.sort(keys,(a,b)->prefs.getProperty(name(a),"").compareToIgnoreCase(prefs.getProperty(name(b),"")));
        return keys;
    }
    private void load(String key,Uri uri){
        if(dead||busy||!ready)return;
        busy=true;
        final ContentResolver resolver=app.getContentResolver();
        worker.execute(()->{
            String chosen=key;
            boolean reset=false;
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
                send("B");reset=true;
                if(uri==null)check(send("R"+key));
                else try(InputStream in=resolver.openInputStream(uri)){
                    if(in==null)throw new IOException("File tidak terbaca");
                    byte[] b=new byte[16384];char[] hex="0123456789abcdef".toCharArray();
                    char[] cmd=new char[32769];cmd[0]='D';int n,total=0;
                    while(!dead&&(n=in.read(b))!=-1){
                        total+=n;if(total>16777216)throw new IOException("Maksimal 16 MiB");
                        for(int i=0;i<n;i++){int x=b[i]&255;cmd[1+i*2]=hex[x>>4];cmd[2+i*2]=hex[x&15];}
                        check(send(new String(cmd,0,1+n*2)));
                    }
                }
                String status;
                do{if(dead)return;status=send("F");}while("more".equals(status));
                check(status);
                if(uri!=null){
                    chosen=send("K");
                    if(!chosen.matches("[a-f0-9]{16}"))throw new IOException(chosen);
                    prefs.setProperty(name(chosen),label);
                }
                prefs.setProperty("last",chosen);save();
                String result=dead?"":send("N");
                if(!result.equals("Siap"))message(result);
            }catch(Exception e){if(reset){send("B");chosen="";}else chosen=loaded;message("Gagal • "+e.getMessage());}
            finally{
                String done=chosen;
                main.post(()->{loaded=done;busy=false;});
            }
        });
    }
    private static void check(String result)throws IOException{if(!result.equals("ok"))throw new IOException(result);}
    private void skip(int delta){
        List<String> keys=tracks();if(keys.isEmpty()){pick();return;}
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
                String r=send("X"+key);if(!"ok".equals(r)){message(r);return;}
                if(key.equals(loaded)){send("B");loaded="";}
                prefs.remove(name(key));persist();
             }).show();
        }).show();
    }
    private static String clock(int ms){return String.format(Locale.ROOT,"%d:%02d",ms/60000,(ms/1000)%60);}
    private final Runnable tick=new Runnable(){
        public void run(){
            if(dead||activity==null)return;
            boolean visible=panel!=null&&panel.isShowing();
            if(ready&&!busy){
                String t=send("T");
                if("disconnected".equals(t))message("Output HP terputus");
                if(visible){
                    String[] q=send("Q").split(",");
                    int at=Integer.parseInt(q[0]),duration=Integer.parseInt(q[1]);
                    if(!dragging){
                        position.setMax(Math.max(1,duration));position.setProgress(at);
                        time.setText(clock(at)+" / "+clock(duration));
                    }
                    state.setText(send("?"));
                    title.setText(prefs.getProperty(name(loaded),"Pilih MP3 • maks. 16 MiB / 8 menit"));
                }
            }else if(visible)state.setText(busy?"Menyiapkan MP3…":"Mixer belum siap");
            main.postDelayed(this,visible?350:1200);
        }
    };
    private TextView text(LinearLayout parent,String s){
        TextView v=new TextView(activity);v.setText(s);v.setTextColor(0xffeeeeff);
        v.setTextSize(15);v.setPadding(0,dp(5),0,dp(5));parent.addView(v);return v;
    }
    private LinearLayout row(LinearLayout parent){LinearLayout r=new LinearLayout(activity);parent.addView(r);return r;}
    private void button(LinearLayout parent,String label,Runnable fn){
        Button b=new Button(activity);b.setText(label);b.setTextSize(13);b.setAllCaps(false);
        b.setPadding(0,0,0,0);b.setOnClickListener(v->{if(!dead&&!busy)fn.run();});
        parent.addView(b,new LinearLayout.LayoutParams(0,dp(50),1));
    }
    private void slider(LinearLayout root,String key,String label,int limit,int initial){
        int value=number(key,initial,limit);
        TextView caption=text(root,label+"  "+value+"%");
        SeekBar bar=new SeekBar(activity);bar.setMax(limit);bar.setProgress(value);root.addView(bar);
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onStartTrackingTouch(SeekBar s){}
            public void onStopTrackingTouch(SeekBar s){persist();}
            public void onProgressChanged(SeekBar s,int n,boolean user){
                if(!user||dead)return;
                caption.setText(label+"  "+n+"%");prefs.setProperty(key,""+n);
                send("vc".equals(key)?"V"+n:"G"+(char)(35+n));
            }
        });
    }
    private void toggle(LinearLayout root,String key,String label,String cmd){
        CheckBox v=new CheckBox(activity);v.setText(label);v.setTextColor(0xffffffff);
        v.setChecked(flag(key));root.addView(v);
        v.setOnCheckedChangeListener((box,on)->{
            if(dead)return;
            String n=on?"1":"0";prefs.setProperty(key,n);persist();
            String r=send(cmd+n);if(!"ok".equals(r))message(r);
        });
    }
    private void open(){
        if(!ready){message("Mixer belum siap. Coba restart Discord.");return;}
        if(panel!=null&&panel.isShowing())return;
        ScrollView scroll=new ScrollView(activity);LinearLayout root=new LinearLayout(activity);
        root.setOrientation(LinearLayout.VERTICAL);root.setBackgroundColor(0xff22232b);
        root.setPadding(dp(16),dp(14),dp(16),dp(12));scroll.addView(root);
        title=text(root,"Voice BGM");title.setTextSize(18);state=text(root,"Cek input…");state.setTextColor(0xffb6bcff);
        LinearLayout r=row(root);button(r,"+ MP3",this::pick);button(r,"Daftar lagu",this::library);
        time=text(root,"0:00");position=new SeekBar(activity);root.addView(position);dragging=false;
        position.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onStartTrackingTouch(SeekBar s){dragging=true;}
            public void onProgressChanged(SeekBar s,int n,boolean user){if(user)time.setText(clock(n)+" / "+clock(s.getMax()));}
            public void onStopTrackingTouch(SeekBar s){dragging=false;if(!dead&&!busy)send("J"+s.getProgress());}
        });
        r=row(root);button(r,"Prev",()->skip(-1));button(r,"Putar",()->{
            if(loaded.isEmpty()){library();return;}
            String reply=send("P");message("waiting".equals(reply)?send("?"):reply);
        });button(r,"Jeda",()->send("H"));button(r,"Stop",()->send("S"));button(r,"Next",()->skip(1));
        slider(root,"vc","Volume ke VC",100,15);
        toggle(root,"loop","Ulangi lagu","L");toggle(root,"monitor","Dengar di HP • pakai headset","M");
        slider(root,"hp","Volume HP",80,25);
        text(root,"Tekan Stop sebelum pindah panggilan. Menutup panel tetap memutar lagu.").setTextSize(12);
        panel=new AlertDialog.Builder(activity).setView(scroll).setPositiveButton("Tutup",null).show();
        main.removeCallbacks(tick);main.post(tick);
        String last=prefs.getProperty("last","");
        if(loaded.isEmpty()&&!busy&&tracks().contains(last))load(last,null);
    }
}
