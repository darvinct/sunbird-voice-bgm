package id.darvinct.bgm;

// This class lives only in audio.jar. Its class loader searches the plugin's
// extracted directory so ShadowHook can open its helper by SONAME during init.
public final class NativeAudio implements Player.Audio {
    public NativeAudio(){System.loadLibrary("vbgm");}
    public synchronized native int boot(String hooks,String audio,String directory);
    public synchronized native String send(String command);
    public synchronized native void finishAudio();
}
