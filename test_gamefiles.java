package org.twinswitch;
public class test_gamefiles {
    public static void main(String[] args) {
        for(String n:new String[]{"Test.XCI","a.nsp","a.NsZ","a.xcz","a.nro","a.NSO"}) if(!GameFilePolicy.supported(n)) throw new AssertionError(n);
        for(String n:new String[]{null,"",".nsp","game.nsp.exe","game.zip","game","game.nsp "}) if(GameFilePolicy.supported(n)) throw new AssertionError(n);
        System.out.println("PASS game file extension policy");
    }
}
