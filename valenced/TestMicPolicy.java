package id.darvinct.bgm;
final class TestMicPolicy {
    public static void main(String[] args){
        long t=1_000_000_000L;
        for(int i=-1;i<32;i++){
            boolean mic=i==0||i==1||i==6||i==9||i==10;
            assert MicPolicy.candidate(i)==mic;
            assert new MicPolicy().select(i,12,true,t)==(mic||i==7);
            assert new MicPolicy().select(i,12,false,t)==(i==7);
            assert !new MicPolicy().select(i,0,true,t);
            assert (MicPolicy.deviceName(i)!=null)==(i==3||i==7||i==11||i==12||i==15||i==22||i==26);
        }
        MicPolicy p=new MicPolicy();
        assert p.select(1,11,true,t);
        assert !p.select(8,12,true,t+1);
        assert !p.select(0,12,true,t+2);
        assert p.select(7,13,false,t+3);
        assert !p.select(1,11,true,t+4);
        assert !p.select(0,14,false,t+MicPolicy.FRESH+4);
        assert p.select(6,14,true,t+MicPolicy.FRESH+5);
        assert !p.select(6,14,false,t+MicPolicy.FRESH+6);
        System.out.println("PASS source and device allowlists, simultaneous share, priority, expiry and session change");
    }
}
