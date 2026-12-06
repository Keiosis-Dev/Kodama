package org.twinswitch;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.os.SystemClock;
import java.util.Arrays;
import java.util.concurrent.atomic.AtomicBoolean;
/** Explicit foreground diagnostic, no saved or transmitted audio. */
final class MicDiagnostic {
 private final AtomicBoolean cancelled=new AtomicBoolean();
 private static final int RATE=48000;
 private static native boolean guestMicRoundTrip(short[] data,int count);
 void cancel(){cancelled.set(true);}
 String run(){
  AudioRecord record=null;short[] chunk=new short[480],out=new short[480];PcmInputBuffer queue=new PcmInputBuffer(RATE/4);long frames=0,energy=0;int peak=0;boolean guestVerified=false;
  try{
   if(cancelled.get())return "Microphone test cancelled.";
   int min=AudioRecord.getMinBufferSize(RATE,AudioFormat.CHANNEL_IN_MONO,AudioFormat.ENCODING_PCM_16BIT);
   if(min<=0)return "48 kHz mono PCM16 capture unavailable.";
   record=new AudioRecord(MediaRecorder.AudioSource.MIC,RATE,AudioFormat.CHANNEL_IN_MONO,AudioFormat.ENCODING_PCM_16BIT,Math.max(min,4*chunk.length*2));
   if(record.getState()!=AudioRecord.STATE_INITIALIZED)return "Microphone could not initialize.";
   if(cancelled.get())return "Microphone test cancelled.";
   record.startRecording();if(record.getRecordingState()!=AudioRecord.RECORDSTATE_RECORDING)return "Microphone did not start.";
   long deadline=SystemClock.elapsedRealtime()+3000;
   while(!cancelled.get()&&SystemClock.elapsedRealtime()<deadline){
    int n=record.read(chunk,0,chunk.length,AudioRecord.READ_NON_BLOCKING);
    if(n<0)return "Microphone read failed ("+n+").";
    if(n==0){SystemClock.sleep(10);continue;}
    queue.write(chunk,0,n);int received=queue.read(out,0,n);
    if(!guestVerified&&received>0&&!cancelled.get()){if(!guestMicRoundTrip(out,received))return "Guest PCM transfer diagnostic failed.";guestVerified=true;}
    for(int i=0;i<received;i++){int s=out[i];peak=Math.max(peak,Math.abs(s));energy+=(long)s*s;}
    frames+=received;if(frames>=RATE*3L)break;
   }
   if(cancelled.get())return "Microphone test cancelled.";
   if(frames==0)return "No microphone samples received.";
   return "Microphone diagnostic: "+frames+" samples, 48 kHz mono PCM16. Peak "+peak+", RMS "+Math.round(Math.sqrt((double)energy/frames))+(peak==0?" (silence; check privacy setting).":".")+" No audio saved. Private guest PCM transfer verified; game microphone ABI pending.";
  }catch(RuntimeException|LinkageError e){return "Microphone unavailable: "+e.getClass().getSimpleName();}
  finally{if(record!=null){try{if(record.getRecordingState()==AudioRecord.RECORDSTATE_RECORDING)record.stop();}catch(RuntimeException ignored){}try{record.release();}catch(RuntimeException ignored){}}Arrays.fill(chunk,(short)0);Arrays.fill(out,(short)0);queue.clear();}
 }
}
