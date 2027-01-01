package id.darvinct.bgm;

// This class lives only in audio.jar. Its class loader searches the plugin's
// extracted directory so ShadowHook can open its helper by SONAME during init.
public final class NativeAudio implements Player.Audio {
    public NativeAudio(){System.loadLibrary("vbgm");}
    public synchronized native int boot(String hooks,String audio,String directory);
    public native void record(Object data,int unit,int offset,int count,int session,int rate,int channels,int format);
    public synchronized native String send(String command);
    public native String stage(String command);
    public native int cameraBoot(String path);
    public native String camera(String command);
    public native int renderFrame(int w,int h,int sensor,java.nio.ByteBuffer y,int yr,java.nio.ByteBuffer u,int ur,int up,java.nio.ByteBuffer v,int vr,int vp);
    public native int appendVideo(byte[] data,int n);
    public synchronized native void finishAudio();
}
