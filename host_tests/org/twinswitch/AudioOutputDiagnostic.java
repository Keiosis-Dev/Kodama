package org.twinswitch;
import java.util.Arrays;
public final class AudioOutputDiagnostic {
 private static native boolean guestAudioRoundTrip(short[] input,short[] output,int frames);
 public static void main(String[] args){System.load(args[0]);short[] in={-32768,32767,-1,0,42,-42},out=new short[6];
 if(!guestAudioRoundTrip(in,out,3)||!Arrays.equals(in,out)||guestAudioRoundTrip(in,out,4)||guestAudioRoundTrip(null,out,3)||guestAudioRoundTrip(in,out,0))throw new AssertionError();
 System.out.println("PASS audio output JNI");}
}
