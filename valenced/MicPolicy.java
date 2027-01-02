package id.darvinct.bgm;

// Values from Android MediaRecorder.AudioSource and AudioDeviceInfo. Pure
// Java so the selection rules can be exercised without an Android runtime.
final class MicPolicy {
    static final int COMMUNICATION=7, REMOTE_SUBMIX=8;
    static final long FRESH=650_000_000L;
    private long preferredAt, selectedAt;
    private int selected;

    static boolean candidate(int source){
        return source==0||source==1||source==6||source==9||source==10;
    }
    static String sourceName(int source){
        switch(source){
            case 0:return "DEFAULT (0)";
            case 1:return "MIC (1)";
            case 6:return "VOICE_RECOGNITION (6)";
            case 7:return "VOICE_COMMUNICATION (7)";
            case 8:return "REMOTE_SUBMIX (8)";
            case 9:return "UNPROCESSED (9)";
            case 10:return "VOICE_PERFORMANCE (10)";
            default:return "sumber "+source;
        }
    }
    static String deviceName(int type){
        switch(type){
            case 3:return "headset kabel";
            case 7:return "Bluetooth SCO";
            case 11:case 12:case 22:return "USB";
            case 15:return "mic internal";
            case 26:return "headset BLE";
            default:return null;
        }
    }
    static boolean fresh(long now,long then){
        return then!=0&&now-then<FRESH;
    }
    // Keep one Java session. AAudio precedence is enforced by mixer.c.
    synchronized boolean select(int source,int session,boolean verified,long now){
        if(session<=0)return false;
        if(source==COMMUNICATION){
            preferredAt=now;
        }else if(!candidate(source)||!verified||fresh(now,preferredAt)||
                (session!=selected&&fresh(now,selectedAt)))return false;
        selected=session;selectedAt=now;
        return true;
    }
}
