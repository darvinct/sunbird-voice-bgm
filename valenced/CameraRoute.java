package id.darvinct.bgm;

import android.content.Context;
import android.graphics.*;
import android.hardware.camera2.*;
import android.hardware.camera2.params.*;
import android.media.Image;
import android.media.ImageReader;
import android.media.ImageWriter;
import android.os.Handler;
import android.os.HandlerThread;
import android.view.Surface;
import de.robv.android.xposed.*;
import java.nio.ByteBuffer;
import java.util.*;

// Discord process only. Never inspect the contents of the physical camera buffer.
// Each supported camera session has exactly one application output.
final class CameraRoute {
    private final Player.Audio engine;
    private final Context context;
    private final List<XC_MethodHook.Unhook> hooks=new ArrayList<>();
    private final Map<Surface,Integer> formats=Collections.synchronizedMap(new WeakHashMap<>());
    private volatile boolean enabled,installed,closed;
    private volatile String issue="";
    private volatile Feed current;
    private CameraDevice owner;
    // Only the in-process Camera2 consumer should see the virtual sensor.
    // Preserve the physical angle used for the existing mirror-axis control.
    private final ThreadLocal<Boolean> readingSensor=new ThreadLocal<>();
    private volatile boolean desktop,orientationRead;
    private boolean orientationHook;
    private volatile int displayTurns;
    void display(int turns){
        if(turns>=0&&turns<4)displayTurns=turns;
    }
    boolean desktopAvailable(){return installed&&orientationHook&&!closed;}
    boolean desktopRead(){return orientationRead;}
    private void installOrientation(){
        orientationHook=hook(CameraCharacteristics.class,"get",new XC_MethodHook(){
            protected void afterHookedMethod(MethodHookParam p){
                if(!enabled||!desktop||closed||p.hasThrowable()||p.args.length!=1||
                   !(p.getResult() instanceof Integer)||readingSensor.get()!=null)return;
                try{
                    if(!CameraCharacteristics.SENSOR_ORIENTATION.equals(p.args[0]))return;
                    CameraCharacteristics cc=(CameraCharacteristics)p.thisObject;
                    Integer facing=cc.get(CameraCharacteristics.LENS_FACING);
                    if(facing==null||(facing!=CameraCharacteristics.LENS_FACING_FRONT&&
                            facing!=CameraCharacteristics.LENS_FACING_BACK))return;
                    int turns=displayTurns;
                    int sensor=facing==CameraCharacteristics.LENS_FACING_FRONT?turns:(4-turns)%4;
                    if(!enabled||!desktop||closed)return;
                    p.setResult(sensor*90);
                    orientationRead=true;
                }catch(Throwable ignored){}
            }
        });
    }
    private CameraManager manager;
    private volatile CameraManager.AvailabilityCallback availability;
    private volatile long unavailableAt;
    private void watchCamera(boolean on){
        if(manager!=null&&availability!=null){
            try{manager.unregisterAvailabilityCallback(availability);}catch(Throwable ignored){}
        }
        availability=null;unavailableAt=0;
        if(!on)return;
        try{
            manager=(CameraManager)context.getSystemService(Context.CAMERA_SERVICE);
            if(manager==null)return;
            availability=new CameraManager.AvailabilityCallback(){
                private final Set<String> inUse=new HashSet<>();
                public void onCameraUnavailable(String id){
                    if(this!=availability||!enabled)return;
                    if(inUse.isEmpty())unavailableAt=System.nanoTime();
                    inUse.add(id);
                }
                public void onCameraAvailable(String id){
                    if(this!=availability)return;
                    inUse.remove(id);if(inUse.isEmpty())unavailableAt=0;
                }
            };
            manager.registerAvailabilityCallback(availability,new Handler(android.os.Looper.getMainLooper()));
        }catch(Throwable ignored){availability=null;}
    }
    boolean noOutput(){
        long since=unavailableAt;
        return enabled&&since!=0&&System.nanoTime()-since>2200000000L;
    }
    private volatile long cameraOpenAt;

    CameraRoute(Context context,Player.Audio audio){this.context=context;engine=audio;}

    private boolean hook(Class<?> type,String name,XC_MethodHook callback){
        try{
            Set<XC_MethodHook.Unhook> items=XposedBridge.hookAllMethods(type,name,callback);
            if(items!=null&&!items.isEmpty()){hooks.addAll(items);return true;}
        }catch(Throwable ignored){}
        return false;
    }
    private void reject(XC_MethodHook.MethodHookParam p,String detail){
        issue=detail;
        p.setThrowable(new IllegalStateException(detail));
    }
    synchronized void install(){
        boolean open=hook(CameraManager.class,"openCamera",new XC_MethodHook(){
            protected void beforeHookedMethod(MethodHookParam p){
                if(!enabled)return;
                cameraOpenAt=System.nanoTime();
                if(!installed)reject(p,"C09 • Camera2 tidak siap. Kamera ditolak.");
            }
        });
        XC_MethodHook legacy=new XC_MethodHook(){
            protected void beforeHookedMethod(MethodHookParam p){
                if(enabled)reject(p,"C10 • Kamera lama tidak didukung. Kamera ditolak.");
            }
        };
        hook(android.hardware.Camera.class,"open",legacy);
        hook(android.hardware.Camera.class,"startPreview",legacy);
        hook(ImageReader.class,"getSurface",new XC_MethodHook(){
            protected void afterHookedMethod(MethodHookParam p){
                if(closed||p.hasThrowable()||!(p.getResult() instanceof Surface))return;
                ImageReader reader=(ImageReader)p.thisObject;
                formats.put((Surface)p.getResult(),reader.getImageFormat());
            }
        });
        try{
            Class<?> device=Class.forName("android.hardware.camera2.impl.CameraDeviceImpl");
            XC_MethodHook session=new XC_MethodHook(){
                protected void beforeHookedMethod(MethodHookParam p){
                    if(!enabled)return;
                    try{redirect(p);}
                    catch(Throwable e){reject(p,"C11 • Output Camera2 tidak didukung. Sesi ditolak.");}
                }
            };
            boolean sessions=hook(device,"createCaptureSession",session);
            boolean outputs=hook(device,"createCaptureSessionByOutputConfigurations",session);
            XC_MethodHook unsupported=new XC_MethodHook(){
                protected void beforeHookedMethod(MethodHookParam p){
                    if(enabled)reject(p,"C11 • Mode Camera2 tidak didukung. Sesi ditolak.");
                }
            };
            for(String name:new String[]{"createConstrainedHighSpeedCaptureSession","createReprocessableCaptureSession",
                    "createReprocessableCaptureSessionByConfigurations","createExtensionSession"})hook(device,name,unsupported);
            boolean close=hook(device,"close",new XC_MethodHook(){
                protected void afterHookedMethod(MethodHookParam p){releaseDevice(p.thisObject);}
            });
            boolean target=hook(CaptureRequest.Builder.class,"addTarget",new XC_MethodHook(){
                protected void beforeHookedMethod(MethodHookParam p){
                    if(!enabled)return;
                    try{p.args[0]=mapTarget((Surface)p.args[0]);}
                    catch(Throwable e){reject(p,"C11 • Target Camera2 tidak didukung. Sesi ditolak.");}
                }
            });
            hook(CaptureRequest.Builder.class,"removeTarget",new XC_MethodHook(){
                protected void beforeHookedMethod(MethodHookParam p){
                    Feed f=current;
                    if(enabled&&f!=null&&p.args[0]==f.output)p.args[0]=f.sink;
                }
            });
            installed=open&&sessions&&outputs&&target&&close;
            if(installed)installOrientation();
        }catch(Throwable ignored){installed=false;}
    }
    private synchronized Surface mapTarget(Surface s){
        if(!enabled||closed||!installed||s==null||!s.isValid())throw new IllegalStateException();
        if(current==null){
            Integer format=formats.get(s);
            if(format!=null&&format!=ImageFormat.YUV_420_888)throw new IllegalArgumentException();
            current=new Feed(s,format!=null);
        }
        if(s!=current.output&&s!=current.sink)throw new IllegalArgumentException();
        return current.sink;
    }
    private synchronized void redirect(XC_MethodHook.MethodHookParam p){
        CameraDevice device=(CameraDevice)p.thisObject;
        if(owner!=null&&owner!=device)throw new IllegalStateException();
        owner=device;
        Object arg=p.args[0];
        SessionConfiguration config=arg instanceof SessionConfiguration?(SessionConfiguration)arg:null;
        List<?> list=config==null?(List<?>)arg:config.getOutputConfigurations();
        if(list.size()!=1||config!=null&&(config.getSessionType()!=SessionConfiguration.SESSION_REGULAR||
            config.getInputConfiguration()!=null))throw new IllegalArgumentException();
        Object first=list.get(0);
        boolean wrapped=first instanceof OutputConfiguration;
        if(wrapped&&((OutputConfiguration)first).getSurfaces().size()!=1)throw new IllegalArgumentException();
        Surface s=wrapped?((OutputConfiguration)first).getSurface():(Surface)first;
        Surface sink=mapTarget(s);
        if(s!=sink){
            if(config!=null){
                SessionConfiguration copy=new SessionConfiguration(SessionConfiguration.SESSION_REGULAR,
                    Collections.singletonList(new OutputConfiguration(sink)),config.getExecutor(),config.getStateCallback());
                if(config.getSessionParameters()!=null)copy.setSessionParameters(config.getSessionParameters());
                p.args[0]=copy;
            }else p.args[0]=Collections.singletonList(wrapped?new OutputConfiguration(sink):sink);
        }
        try{
            readingSensor.set(true);
            CameraManager cm=(CameraManager)context.getSystemService(Context.CAMERA_SERVICE);
            Integer angle=cm.getCameraCharacteristics(device.getId()).get(CameraCharacteristics.SENSOR_ORIENTATION);
            if(angle!=null&&angle>=0&&angle%90==0)current.sensor=angle/90%4;
        }catch(Throwable ignored){}finally{readingSensor.remove();}
    }
    private synchronized void releaseDevice(Object device){
        if(owner!=null&&owner!=device)return;
        owner=null;cameraOpenAt=0;releaseFeed();
    }
    private void releaseFeed(){
        Feed f=current;current=null;
        if(f!=null){f.release();engine.camera("J0");}
    }
    synchronized String arm(boolean on,boolean wide){
        if(on&&wide&&!desktopAvailable())return "Mode desktop tidak tersedia. Matikan mode ini dulu.";
        if(closed)return "Kamera tidak tersedia";
        if(!on&&owner!=null&&current!=null&&current.active())return "Matikan kamera Discord dulu";
        String reply=engine.camera(on?"E1":"E0");
        if("ok".equals(reply)){
            orientationRead=false;desktop=on&&wide;enabled=on;issue="";cameraOpenAt=0;watchCamera(on);
            if(!on){owner=null;releaseFeed();}
        }
        return reply;
    }
    String error(){
        if(!enabled)return "";
        if(!issue.isEmpty())return issue;
        Feed f=current;
        if(f!=null&&f.failed)return "C12 • MP4 gagal ditulis ke Camera2. Matikan kamera.";
        if(cameraOpenAt!=0&&f==null&&System.nanoTime()-cameraOpenAt>2500000000L)
            return "C13 • Camera2 dibuka tanpa sesi yang cocok. Matikan kamera.";
        return "";
    }
    String detail(){
        String e=error();
        if(!e.isEmpty())return e;
        String state=engine.camera("?");
        if(!state.startsWith("C01"))return state;
        if(noOutput()&&current==null)return "C15 • Kamera tak tersedia di Android, MP4 belum terdeteksi. Matikan jika on cam.";
        if(current!=null)return "C14 • Camera2 dialihkan, belum ada MP4. Matikan jika sudah on cam.";
        return state+(installed?" • Camera2 siap":" • Camera2 tidak tersedia");
    }
    synchronized void shutdown(){
        closed=true;enabled=false;watchCamera(false);owner=null;releaseFeed();
        for(XC_MethodHook.Unhook h:hooks)try{h.unhook();}catch(Throwable ignored){}
        hooks.clear();formats.clear();
    }

    private final class Feed implements ImageReader.OnImageAvailableListener {
        final Surface output,sink;
        final ImageReader timer;
        final boolean yuv;
        final HandlerThread thread=new HandlerThread("BGM Camera2");
        final Handler handler;
        ImageWriter writer;
        Bitmap bitmap;
        ByteBuffer pixels;
        volatile int sensor=-1;
        volatile boolean failed;
        volatile long last;
        Feed(Surface output,boolean yuv){
            this.output=output;this.yuv=yuv;
            timer=ImageReader.newInstance(640,480,ImageFormat.YUV_420_888,3);
            try{
                sink=timer.getSurface();
                thread.start();handler=new Handler(thread.getLooper());
                timer.setOnImageAvailableListener(this,handler);
            }catch(Throwable e){timer.close();if(thread.isAlive())thread.quitSafely();throw e;}
        }
        boolean active(){return last!=0&&System.nanoTime()-last<1200000000L;}
        public void onImageAvailable(ImageReader reader){
            try{
                Image tick=reader.acquireLatestImage();
                if(tick==null)return;
                tick.close();
                if(current!=this||closed||!enabled)return;
                last=System.nanoTime();
                if(failed)return;
                if(!output.isValid())throw new IllegalStateException();
                if(yuv)writeYuv();else writeTexture();
                synchronized(CameraRoute.this){
                    if(current==this&&enabled&&!closed)engine.camera("J1");
                }
            }catch(Throwable e){failed=true;}
        }
        private void writeYuv(){
            if(writer==null)writer=ImageWriter.newInstance(output,2);
            Image image=writer.dequeueInputImage();
            try{
                Image.Plane[] p=image.getPlanes();
                if(image.getFormat()!=ImageFormat.YUV_420_888||p.length!=3||p[0].getPixelStride()!=1)
                    throw new IllegalArgumentException();
                ByteBuffer y=p[0].getBuffer().slice(),u=p[1].getBuffer().slice(),v=p[2].getBuffer().slice();
                if(y.isReadOnly()||u.isReadOnly()||v.isReadOnly()||
                   engine.renderFrame(image.getWidth(),image.getHeight(),sensor,y,p[0].getRowStride(),
                    u,p[1].getRowStride(),p[1].getPixelStride(),v,p[2].getRowStride(),p[2].getPixelStride())!=0)
                    throw new IllegalStateException();
                image.setTimestamp(System.nanoTime());writer.queueInputImage(image);image=null;
            }finally{if(image!=null)image.close();}
        }
        private void writeTexture(){
            Canvas canvas=output.lockCanvas(null);
            try{
                canvas.drawColor(Color.BLACK);
                int w=canvas.getWidth(),h=canvas.getHeight();
                if(w<2||h<2||w>1920||h>1920||w*h>2073600||(w&1)!=0||(h&1)!=0)throw new IllegalArgumentException();
                if(bitmap==null||bitmap.getWidth()!=w||bitmap.getHeight()!=h){
                    bitmap=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
                    pixels=ByteBuffer.allocateDirect(w*h*4);
                }
                pixels.clear();
                if(engine.renderFrame(w,h,sensor,pixels,0,null,0,0,null,0,0)!=0)throw new IllegalStateException();
                bitmap.copyPixelsFromBuffer(pixels);canvas.drawBitmap(bitmap,0,0,null);
            }finally{output.unlockCanvasAndPost(canvas);}
        }
        void release(){
            handler.post(()->{
                try{timer.close();}catch(Throwable ignored){}
                try{if(writer!=null)writer.close();}catch(Throwable ignored){}
                thread.quitSafely();
            });
        }
    }
}
