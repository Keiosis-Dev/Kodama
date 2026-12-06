package org.twinswitch;
/** Host JNI smoke test; does not capture microphone input. */
public final class MicDiagnostic {
 private static native boolean guestMicRoundTrip(short[] data,int count);
 public static void main(String[] args){
  System.load(args[0]);short[] samples={Short.MIN_VALUE,-1,0,1,Short.MAX_VALUE};
  if(!guestMicRoundTrip(samples,5)||!guestMicRoundTrip(samples,1)||guestMicRoundTrip(samples,6)||guestMicRoundTrip(null,1)||guestMicRoundTrip(samples,0)||guestMicRoundTrip(samples,-1))throw new AssertionError("JNI PCM bridge");
  System.out.println("PASS JNI PCM bridge (synthetic samples)");
 }
}
