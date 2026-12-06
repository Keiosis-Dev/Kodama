package org.twinswitch;
import java.util.Arrays;
public class test_pcm {
 static void check(boolean ok){if(!ok)throw new AssertionError();}
 public static void main(String[] args)throws Exception{
  PcmInputBuffer q=new PcmInputBuffer(4);short[] out={9,9,9,9,9,9};
  q.write(new short[]{1,2,3},0,3);check(q.read(out,1,2)==2&&Arrays.equals(out,new short[]{9,1,2,9,9,9}));
  q.write(new short[]{4,5,6,7,8},0,5);check(q.available()==4&&q.dropped()==2);check(q.read(out,0,6)==4&&Arrays.equals(out,new short[]{5,6,7,8,0,0}));
  q.write(new short[]{-32768,32767},0,2);q.clear();check(q.available()==0&&q.dropped()==0&&q.read(out,0,6)==0&&Arrays.equals(out,new short[6]));
  try{q.write(out,Integer.MAX_VALUE,2);throw new AssertionError();}catch(IndexOutOfBoundsException expected){}
  try{q.read(out,0,-1);throw new AssertionError();}catch(IndexOutOfBoundsException expected){}
  PcmInputBuffer threaded=new PcmInputBuffer(10000);Thread writer=new Thread(()->{for(int i=0;i<10000;i++)threaded.write(new short[]{(short)i},0,1);});writer.start();int received=0;short[] one=new short[1];while(received<10000){if(threaded.read(one,0,1)==1){check(one[0]==received);received++;}else if(!writer.isAlive()&&threaded.available()==0)break;else Thread.yield();}writer.join();check(received==10000&&threaded.dropped()==0);
  System.out.println("PASS PCM queue: order, wrap, overrun, underrun, clear, bounds, concurrency");
 }
}
