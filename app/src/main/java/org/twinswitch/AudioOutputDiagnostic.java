package org.twinswitch;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.os.SystemClock;
import java.util.Arrays;
import java.util.concurrent.atomic.AtomicBoolean;
/** User-initiated, quiet stereo test tone through private guest IPC and Android routing. */
final class AudioOutputDiagnostic {
 private final AtomicBoolean cancelled=new AtomicBoolean();
 private static native boolean guestAudioRoundTrip(short[] input,short[] output,int frames);
 void cancel(){cancelled.set(true);}
 String run(){
  AudioTrack track=null;short[] in=new short[960],out=new short[960];
  final int rate=48000,total=rate/2;
  try{
   if(cancelled.get())return "Audio test cancelled.";
   int min=AudioTrack.getMinBufferSize(rate,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT);
   if(min<=0)return "48 kHz stereo PCM unavailable.";
   track=new AudioTrack.Builder().setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build()).setAudioFormat(new AudioFormat.Builder().setSampleRate(rate).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build()).setTransferMode(AudioTrack.MODE_STREAM).setBufferSizeInBytes(Math.max(min,3840)).build();
   if(track.getState()!=AudioTrack.STATE_INITIALIZED)return "Audio output could not initialize.";
   if(cancelled.get())return "Audio test cancelled.";
   track.play();long deadline=SystemClock.elapsedRealtime()+3000;
   for(int pos=0;pos<total&&!cancelled.get();pos+=480){
    for(int i=0;i<480;i++){int n=pos+i;double fade=Math.min(1.0,Math.min(n,total-1-n)/480.0);in[2*i]=(short)(1500*fade*Math.sin(2*Math.PI*440*n/rate));in[2*i+1]=(short)(1500*fade*Math.sin(2*Math.PI*660*n/rate));}
    if(!guestAudioRoundTrip(in,out,480)||!Arrays.equals(in,out))return "Private guest stereo transfer failed.";
    for(int written=0;written<out.length&&!cancelled.get();){
     if(SystemClock.elapsedRealtime()>=deadline)return "Audio output timed out.";
     int n=track.write(out,written,out.length-written,AudioTrack.WRITE_NON_BLOCKING);
     if(n<0)return "Audio write failed ("+n+").";
     if(n==0)SystemClock.sleep(5);else written+=n;
    }
   }
   while(!cancelled.get()&&track.getPlaybackHeadPosition()<total&&SystemClock.elapsedRealtime()<deadline)SystemClock.sleep(10);
   if(cancelled.get())return "Audio test cancelled.";
   return track.getPlaybackHeadPosition()>=total?"Private guest stereo PCM transfer and playback head verified. Confirm you heard the tone; game audio ABI pending.":"Audio submitted; playback completion not verified.";
  }catch(RuntimeException|LinkageError e){return "Audio unavailable: "+e.getClass().getSimpleName();}
  finally{if(track!=null){try{track.pause();track.flush();}catch(RuntimeException ignored){}try{track.release();}catch(RuntimeException ignored){}}}
 }
}
